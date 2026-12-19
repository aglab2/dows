/* Minimal WinHTTP on top of libcurl.
 * Supports only what Luna-Project64 and RAIntegration use: synchronous
 * GET/POST, status code and content length queries, whole-body reads.
 * Anything else aborts through UNSUPPORTED(). */
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <stdarg.h>

#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include <curl/curl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "winhttp.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(winhttp);

extern "C" BOOL WINAPI DllMain(HINSTANCE, DWORD, LPVOID) { return TRUE; }

#define UNSUPPORTED(...) \
    do { \
        fprintf(stderr, "winhttp: unsupported in %s: ", __func__); \
        fprintf(stderr, __VA_ARGS__); \
        fputc('\n', stderr); \
        abort(); \
    } while (0)

namespace {

std::string to_utf8(const WCHAR *w, size_t n = (size_t)-1)
{
    if (!w) return {};
    std::wstring src;
    if (n == (size_t)-1) src = (const wchar_t *)w;
    else src.assign((const wchar_t *)w, n);
    const wchar_t *p = src.c_str();
    mbstate_t st = {};
    size_t len = wcsrtombs(nullptr, &p, 0, &st);
    if (len == (size_t)-1) return {};
    std::string out(len, '\0');
    p = src.c_str();
    st = {};
    wcsrtombs(out.data(), &p, len + 1, &st);
    return out;
}

struct Handle
{
    enum Type { SESSION, CONNECT, REQUEST } type;
    explicit Handle(Type t) : type(t) {}
    virtual ~Handle() = default;
};

struct Session : Handle
{
    std::string agent;
    Session() : Handle(SESSION) {}
};

struct Connect : Handle
{
    std::shared_ptr<Session> session;
    std::string host;
    INTERNET_PORT port = 0;
    Connect() : Handle(CONNECT) {}
};

struct Request : Handle
{
    std::shared_ptr<Connect> connect;
    std::string verb = "GET";
    std::string object = "/";
    bool secure = false;

    bool sent = false;
    DWORD status = 0;
    bool have_content_length = false;
    DWORD content_length = 0;
    std::vector<char> body;
    size_t body_pos = 0;

    Request() : Handle(REQUEST) {}
};

std::mutex g_lock;
std::map<Handle *, std::shared_ptr<Handle>> g_handles;

HINTERNET register_handle(std::shared_ptr<Handle> h)
{
    std::lock_guard<std::mutex> l(g_lock);
    Handle *raw = h.get();
    g_handles[raw] = std::move(h);
    return (HINTERNET)raw;
}

template <class T> std::shared_ptr<T> lookup_as(HINTERNET hi, Handle::Type type)
{
    std::shared_ptr<Handle> h;
    {
        std::lock_guard<std::mutex> l(g_lock);
        auto it = g_handles.find((Handle *)hi);
        if (it != g_handles.end()) h = it->second;
    }
    if (!h)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return nullptr;
    }
    if (h->type != type)
    {
        SetLastError(ERROR_WINHTTP_INCORRECT_HANDLE_TYPE);
        return nullptr;
    }
    return std::static_pointer_cast<T>(h);
}

void ensure_curl()
{
    static std::once_flag once;
    std::call_once(once, [] { curl_global_init(CURL_GLOBAL_DEFAULT); });
}

void add_header_block(std::vector<std::string> &dst, const std::string &block)
{
    size_t pos = 0;
    while (pos < block.size())
    {
        size_t end = block.find_first_of("\r\n", pos);
        if (end == std::string::npos) end = block.size();
        if (end > pos) dst.push_back(block.substr(pos, end - pos));
        pos = end + 1;
    }
}

size_t write_cb(char *ptr, size_t size, size_t nmemb, void *ud)
{
    auto *r = (Request *)ud;
    r->body.insert(r->body.end(), ptr, ptr + size * nmemb);
    return size * nmemb;
}

DWORD map_curl_error(CURLcode rc)
{
    switch (rc)
    {
    case CURLE_COULDNT_RESOLVE_HOST:
    case CURLE_COULDNT_RESOLVE_PROXY:
        return ERROR_WINHTTP_NAME_NOT_RESOLVED;
    case CURLE_COULDNT_CONNECT:
        return ERROR_WINHTTP_CANNOT_CONNECT;
    case CURLE_OPERATION_TIMEDOUT:
        return ERROR_WINHTTP_TIMEOUT;
    case CURLE_UNSUPPORTED_PROTOCOL:
    case CURLE_URL_MALFORMAT:
        return ERROR_WINHTTP_INVALID_URL;
    case CURLE_SSL_CONNECT_ERROR:
    case CURLE_PEER_FAILED_VERIFICATION:
    case CURLE_SSL_CERTPROBLEM:
    case CURLE_SSL_CACERT_BADFILE:
    case CURLE_SSL_ISSUER_ERROR:
        return ERROR_WINHTTP_SECURE_FAILURE;
    default:
        return ERROR_WINHTTP_CONNECTION_ERROR;
    }
}

bool perform(Request &r, const std::string &extra_headers, const void *data, DWORD data_len)
{
    ensure_curl();

    std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> curl(curl_easy_init(), curl_easy_cleanup);
    if (!curl) return false;
    const Connect &c = *r.connect;

    INTERNET_PORT port = c.port ? c.port : (r.secure ? INTERNET_DEFAULT_HTTPS_PORT : INTERNET_DEFAULT_HTTP_PORT);
    std::string url = std::string(r.secure ? "https://" : "http://") + c.host + ":" + std::to_string(port) + r.object;

    CURL *h = curl.get();
    curl_easy_setopt(h, CURLOPT_URL, url.c_str());
    curl_easy_setopt(h, CURLOPT_USERAGENT, c.session->agent.c_str());
    curl_easy_setopt(h, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(h, CURLOPT_MAXREDIRS, 10L);
    curl_easy_setopt(h, CURLOPT_NOSIGNAL, 1L);

    if (r.verb != "GET" && r.verb != "POST") UNSUPPORTED("verb %s", r.verb.c_str());
    if (r.verb == "POST") curl_easy_setopt(h, CURLOPT_POST, 1L);
    if (data_len)
    {
        curl_easy_setopt(h, CURLOPT_POSTFIELDSIZE_LARGE, (curl_off_t)data_len);
        curl_easy_setopt(h, CURLOPT_COPYPOSTFIELDS, (const char *)data);
    }

    std::vector<std::string> all;
    add_header_block(all, extra_headers);
    std::unique_ptr<curl_slist, decltype(&curl_slist_free_all)> list(nullptr, curl_slist_free_all);
    for (const auto &line : all)
    {
        curl_slist *n = curl_slist_append(list.get(), line.c_str());
        if (!n) return false;
        list.release();
        list.reset(n);
    }
    curl_easy_setopt(h, CURLOPT_HTTPHEADER, list.get());

    r.body.clear();
    r.body_pos = 0;
    curl_easy_setopt(h, CURLOPT_WRITEFUNCTION, write_cb);
    curl_easy_setopt(h, CURLOPT_WRITEDATA, &r);

    CURLcode rc = curl_easy_perform(h);
    if (rc != CURLE_OK)
    {
        WARN("curl error %d: %s\n", (int)rc, curl_easy_strerror(rc));
        SetLastError(map_curl_error(rc));
        return false;
    }

    long code = 0;
    curl_easy_getinfo(h, CURLINFO_RESPONSE_CODE, &code);
    r.status = (DWORD)code;

    curl_off_t len = -1;
    curl_easy_getinfo(h, CURLINFO_CONTENT_LENGTH_DOWNLOAD_T, &len);
    r.have_content_length = len >= 0;
    r.content_length = r.have_content_length ? (DWORD)len : 0;

    r.sent = true;
    return true;
}

} // namespace

extern "C" {

HINTERNET WINAPI WinHttpOpen(LPCWSTR agent, DWORD access, LPCWSTR proxy, LPCWSTR bypass, DWORD flags)
{
    TRACE("%s %lu\n", debugstr_w(agent), (unsigned long)access);
    if (access != WINHTTP_ACCESS_TYPE_DEFAULT_PROXY) UNSUPPORTED("access type %lu", (unsigned long)access);
    if (proxy || bypass) UNSUPPORTED("proxy name/bypass");
    if (flags) UNSUPPORTED("flags 0x%lx", (unsigned long)flags);
    auto s = std::make_shared<Session>();
    s->agent = to_utf8(agent);
    return register_handle(s);
}

HINTERNET WINAPI WinHttpConnect(HINTERNET hsession, LPCWSTR server, INTERNET_PORT port, DWORD reserved)
{
    auto s = lookup_as<Session>(hsession, Handle::SESSION);
    if (!s) return nullptr;
    if (!server || !*server)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return nullptr;
    }
    auto c = std::make_shared<Connect>();
    c->session = s;
    c->host = to_utf8(server);
    c->port = port;
    return register_handle(c);
}

HINTERNET WINAPI WinHttpOpenRequest(HINTERNET hconnect, LPCWSTR verb, LPCWSTR object, LPCWSTR version,
                                    LPCWSTR referrer, LPCWSTR *accept, DWORD flags)
{
    if (version) UNSUPPORTED("version");
    if (referrer) UNSUPPORTED("referrer");
    if (accept) UNSUPPORTED("accept types");
    if (flags & ~(DWORD)WINHTTP_FLAG_SECURE) UNSUPPORTED("flags 0x%lx", (unsigned long)flags);

    auto c = lookup_as<Connect>(hconnect, Handle::CONNECT);
    if (!c) return nullptr;
    auto r = std::make_shared<Request>();
    r->connect = c;
    if (verb && *verb) r->verb = to_utf8(verb);
    if (object && *object)
    {
        r->object = to_utf8(object);
        if (r->object[0] != '/') r->object.insert(0, "/");
    }
    r->secure = flags & WINHTTP_FLAG_SECURE;
    return register_handle(r);
}

BOOL WINAPI WinHttpCloseHandle(HINTERNET hinternet)
{
    std::lock_guard<std::mutex> l(g_lock);
    if (!g_handles.erase((Handle *)hinternet))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI WinHttpSendRequest(HINTERNET hrequest, LPCWSTR headers, DWORD headers_len, LPVOID optional,
                               DWORD optional_len, DWORD total_len, DWORD_PTR context)
{
    auto r = lookup_as<Request>(hrequest, Handle::REQUEST);
    if (!r) return FALSE;
    if (total_len != optional_len) UNSUPPORTED("total_len %lu != optional_len %lu (WinHttpWriteData)",
                                               (unsigned long)total_len, (unsigned long)optional_len);
    std::string extra;
    /* length 0 or -1 with non-null headers means null-terminated (as in Wine) */
    if (headers) extra = to_utf8(headers, (headers_len == 0 || headers_len == ~0u) ? (size_t)-1 : headers_len);
    return perform(*r, extra, optional, optional ? optional_len : 0);
}

BOOL WINAPI WinHttpReceiveResponse(HINTERNET hrequest, LPVOID reserved)
{
    auto r = lookup_as<Request>(hrequest, Handle::REQUEST);
    if (!r) return FALSE;
    if (!r->sent)
    {
        SetLastError(ERROR_WINHTTP_INCORRECT_HANDLE_STATE);
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI WinHttpQueryHeaders(HINTERNET hrequest, DWORD level, LPCWSTR name, LPVOID buffer, LPDWORD buflen,
                                LPDWORD index)
{
    auto r = lookup_as<Request>(hrequest, Handle::REQUEST);
    if (!r) return FALSE;
    if (!r->sent)
    {
        SetLastError(ERROR_WINHTTP_INCORRECT_HANDLE_STATE);
        return FALSE;
    }
    if (!buflen || !buffer)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if (!(level & WINHTTP_QUERY_FLAG_NUMBER)) UNSUPPORTED("non-numeric query 0x%lx", (unsigned long)level);

    DWORD value;
    switch (level & ~(DWORD)WINHTTP_QUERY_FLAG_NUMBER)
    {
    case WINHTTP_QUERY_STATUS_CODE: value = r->status; break;
    case WINHTTP_QUERY_CONTENT_LENGTH:
        if (!r->have_content_length)
        {
            SetLastError(ERROR_WINHTTP_HEADER_NOT_FOUND);
            return FALSE;
        }
        value = r->content_length;
        break;
    default: UNSUPPORTED("query 0x%lx", (unsigned long)level);
    }

    if (*buflen < sizeof(DWORD))
    {
        *buflen = sizeof(DWORD);
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }
    *(DWORD *)buffer = value;
    *buflen = sizeof(DWORD);
    return TRUE;
}

BOOL WINAPI WinHttpQueryDataAvailable(HINTERNET hrequest, LPDWORD available)
{
    auto r = lookup_as<Request>(hrequest, Handle::REQUEST);
    if (!r) return FALSE;
    if (!r->sent)
    {
        SetLastError(ERROR_WINHTTP_INCORRECT_HANDLE_STATE);
        return FALSE;
    }
    if (available) *available = (DWORD)(r->body.size() - r->body_pos);
    return TRUE;
}

BOOL WINAPI WinHttpReadData(HINTERNET hrequest, LPVOID buffer, DWORD to_read, LPDWORD read)
{
    auto r = lookup_as<Request>(hrequest, Handle::REQUEST);
    if (!r) return FALSE;
    if (!r->sent)
    {
        SetLastError(ERROR_WINHTTP_INCORRECT_HANDLE_STATE);
        return FALSE;
    }
    size_t n = std::min<size_t>(to_read, r->body.size() - r->body_pos);
    if (n) memcpy(buffer, r->body.data() + r->body_pos, n);
    r->body_pos += n;
    if (read) *read = (DWORD)n;
    return TRUE;
}

BOOL WINAPI WinHttpSetOption(HINTERNET handle, DWORD option, LPVOID buffer, DWORD len)
{
    UNSUPPORTED("option %lu", (unsigned long)option);
}

} /* extern "C" */
