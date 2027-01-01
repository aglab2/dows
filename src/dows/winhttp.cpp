#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <stdarg.h>

#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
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
    long ssl_version = CURL_SSLVERSION_DEFAULT;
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

    std::unique_ptr<curl_slist, decltype(&curl_slist_free_all)> headers{nullptr, curl_slist_free_all};
    std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> curl{nullptr, curl_easy_cleanup};
    std::unique_ptr<CURLM, decltype(&curl_multi_cleanup)> multi{nullptr, curl_multi_cleanup};
    bool done = false;
    DWORD error = ERROR_SUCCESS;

    Request() : Handle(REQUEST) {}
    ~Request() { reset(); }

    size_t available() const { return body.size() - body_pos; }

    void reset()
    {
        if (multi && curl) curl_multi_remove_handle(multi.get(), curl.get());
        multi.reset();
        curl.reset();
        headers.reset();
        body.clear();
        body_pos = 0;
        sent = false;
        done = false;
        error = ERROR_SUCCESS;
    }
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

long map_secure_protocols(DWORD mask)
{
    static const struct { DWORD flag; long min, max; } versions[] =
    {
        { WINHTTP_FLAG_SECURE_PROTOCOL_TLS1,   CURL_SSLVERSION_TLSv1_0, CURL_SSLVERSION_MAX_TLSv1_0 },
        { WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_1, CURL_SSLVERSION_TLSv1_1, CURL_SSLVERSION_MAX_TLSv1_1 },
        { WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2, CURL_SSLVERSION_TLSv1_2, CURL_SSLVERSION_MAX_TLSv1_2 },
        { WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3, CURL_SSLVERSION_TLSv1_3, CURL_SSLVERSION_MAX_TLSv1_3 },
    };

    DWORD left = mask;
    long min = 0, max = 0;
    bool ended = false;
    for (const auto &v : versions)
    {
        if (!(mask & v.flag))
        {
            ended = min != 0;
            continue;
        }
        if (ended) UNSUPPORTED("secure protocols 0x%lx with a gap", (unsigned long)mask);
        if (!min) min = v.min;
        max = v.max;
        left &= ~v.flag;
    }
    if (!min || left) UNSUPPORTED("secure protocols 0x%lx", (unsigned long)mask);
    return min | max;
}

struct ComponentWriter
{
    DWORD error = ERROR_SUCCESS;
    bool overflow = false;

    void set(LPWSTR &str, DWORD &len, std::wstring_view value)
    {
        if (error) return;
        if (!len)
        {
            if (str) error = ERROR_INVALID_PARAMETER;
            return;
        }
        if (!str) str = const_cast<LPWSTR>(value.data());
        else if (value.size() >= len)
        {
            len = (DWORD)value.size() + 1;
            overflow = true;
            return;
        }
        else
        {
            value.copy(str, value.size());
            str[value.size()] = 0;
        }
        len = (DWORD)value.size();
    }
};

bool parse_port(std::wstring_view str, INTERNET_PORT &port)
{
    DWORD value = 0;
    for (wchar_t ch : str)
    {
        if (ch < '0' || ch > '9') return false;
        value = value * 10 + (ch - '0');
        if (value > 65535) return false;
    }
    port = (INTERNET_PORT)value;
    return true;
}

bool wait_for_data(Request &r)
{
    while (!r.available() && !r.done)
    {
        int running = 0;
        CURLMcode rc = curl_multi_perform(r.multi.get(), &running);
        if (rc == CURLM_OK && running && !r.available()) rc = curl_multi_poll(r.multi.get(), nullptr, 0, 1000, nullptr);
        if (rc != CURLM_OK)
        {
            WARN("curl multi error %d: %s\n", (int)rc, curl_multi_strerror(rc));
            r.done = true;
            r.error = ERROR_WINHTTP_INTERNAL_ERROR;
            break;
        }

        int left = 0;
        while (CURLMsg *msg = curl_multi_info_read(r.multi.get(), &left))
        {
            if (msg->msg != CURLMSG_DONE) continue;
            r.done = true;
            if (msg->data.result == CURLE_OK) continue;
            WARN("curl error %d: %s\n", (int)msg->data.result, curl_easy_strerror(msg->data.result));
            r.error = map_curl_error(msg->data.result);
        }
    }

    if (r.available() || !r.error) return true;
    SetLastError(r.error);
    return false;
}

bool start(Request &r, const std::string &extra_headers, const void *data, DWORD data_len)
{
    ensure_curl();

    r.reset();
    r.curl.reset(curl_easy_init());
    r.multi.reset(curl_multi_init());
    if (!r.curl || !r.multi)
    {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return false;
    }
    const Connect &c = *r.connect;

    INTERNET_PORT port = c.port ? c.port : (r.secure ? INTERNET_DEFAULT_HTTPS_PORT : INTERNET_DEFAULT_HTTP_PORT);
    std::string url = std::string(r.secure ? "https://" : "http://") + c.host + ":" + std::to_string(port) + r.object;

    CURL *h = r.curl.get();
    curl_easy_setopt(h, CURLOPT_URL, url.c_str());
    curl_easy_setopt(h, CURLOPT_USERAGENT, c.session->agent.c_str());
    curl_easy_setopt(h, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(h, CURLOPT_MAXREDIRS, 10L);
    curl_easy_setopt(h, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(h, CURLOPT_SSLVERSION, c.session->ssl_version);
    curl_easy_setopt(h, CURLOPT_REDIR_PROTOCOLS_STR, r.secure ? "https" : "http,https");
    curl_easy_setopt(h, CURLOPT_CONNECTTIMEOUT, 60L);
    curl_easy_setopt(h, CURLOPT_LOW_SPEED_LIMIT, 1L);
    curl_easy_setopt(h, CURLOPT_LOW_SPEED_TIME, 30L);

    if (r.verb != "GET" && r.verb != "POST") UNSUPPORTED("verb %s", r.verb.c_str());
    if (r.verb == "POST") curl_easy_setopt(h, CURLOPT_POST, 1L);
    if (data_len)
    {
        curl_easy_setopt(h, CURLOPT_POSTFIELDSIZE_LARGE, (curl_off_t)data_len);
        curl_easy_setopt(h, CURLOPT_COPYPOSTFIELDS, (const char *)data);
    }

    std::vector<std::string> all;
    add_header_block(all, extra_headers);
    for (const auto &line : all)
    {
        curl_slist *n = curl_slist_append(r.headers.get(), line.c_str());
        if (!n)
        {
            SetLastError(ERROR_NOT_ENOUGH_MEMORY);
            return false;
        }
        r.headers.release();
        r.headers.reset(n);
    }
    curl_easy_setopt(h, CURLOPT_HTTPHEADER, r.headers.get());

    curl_easy_setopt(h, CURLOPT_WRITEFUNCTION, write_cb);
    curl_easy_setopt(h, CURLOPT_WRITEDATA, &r);

    if (curl_multi_add_handle(r.multi.get(), h) != CURLM_OK)
    {
        SetLastError(ERROR_WINHTTP_INTERNAL_ERROR);
        return false;
    }
    if (!wait_for_data(r)) return false;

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
    return start(*r, extra, optional, optional ? optional_len : 0);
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
    if (!wait_for_data(*r)) return FALSE;
    if (available) *available = (DWORD)r->available();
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
    if (to_read && !wait_for_data(*r)) return FALSE;
    size_t n = std::min<size_t>(to_read, r->available());
    if (n) memcpy(buffer, r->body.data() + r->body_pos, n);
    r->body_pos += n;
    if (!r->available())
    {
        r->body.clear();
        r->body_pos = 0;
    }
    if (read) *read = (DWORD)n;
    return TRUE;
}

BOOL WINAPI WinHttpSetOption(HINTERNET handle, DWORD option, LPVOID buffer, DWORD len)
{
    if (option != WINHTTP_OPTION_SECURE_PROTOCOLS) UNSUPPORTED("option %lu", (unsigned long)option);

    auto s = lookup_as<Session>(handle, Handle::SESSION);
    if (!s) return FALSE;
    if (!buffer || len != sizeof(DWORD))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    s->ssl_version = map_secure_protocols(*(const DWORD *)buffer);
    return TRUE;
}

BOOL WINAPI WinHttpCrackUrl(LPCWSTR url, DWORD len, DWORD flags, LPURL_COMPONENTS uc)
{
    TRACE("%s %lu 0x%lx %p\n", debugstr_w(url), (unsigned long)len, (unsigned long)flags, uc);
    if (!url || !uc || uc->dwStructSize != sizeof(*uc))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if (flags) UNSUPPORTED("flags 0x%lx", (unsigned long)flags);

    auto fail = [](DWORD error)
    {
        SetLastError(error);
        return FALSE;
    };

    const std::wstring_view all = len ? std::wstring_view(url, len) : std::wstring_view(url);
    const size_t colon = all.find(L':');
    if (colon == all.npos) return fail(ERROR_WINHTTP_UNRECOGNIZED_SCHEME);

    const std::wstring_view scheme = all.substr(0, colon);
    INTERNET_SCHEME scheme_number;
    INTERNET_PORT port;
    if (scheme.size() == 4 && !wcsncasecmp(scheme.data(), L"http", 4))
    {
        scheme_number = INTERNET_SCHEME_HTTP;
        port = INTERNET_DEFAULT_HTTP_PORT;
    }
    else if (scheme.size() == 5 && !wcsncasecmp(scheme.data(), L"https", 5))
    {
        scheme_number = INTERNET_SCHEME_HTTPS;
        port = INTERNET_DEFAULT_HTTPS_PORT;
    }
    else return fail(ERROR_WINHTTP_UNRECOGNIZED_SCHEME);

    std::wstring_view rest = all.substr(colon + 1);
    if (rest.size() < 3 || rest.substr(0, 2) != L"//") return fail(ERROR_WINHTTP_INVALID_URL);
    rest.remove_prefix(2);

    const size_t slash = std::min(rest.find(L'/'), rest.size());
    std::wstring_view host = rest.substr(0, slash);
    std::wstring_view path = rest.substr(slash);

    std::wstring_view user, password;
    if (size_t at = host.find(L'@'); at != host.npos)
    {
        user = host.substr(0, at);
        host.remove_prefix(at + 1);
        if (size_t sep = user.find(L':'); sep != user.npos)
        {
            password = user.substr(sep + 1);
            user = user.substr(0, sep);
        }
    }
    if (size_t sep = host.find(L':'); sep != host.npos)
    {
        const std::wstring_view digits = host.substr(sep + 1);
        if (!digits.empty() && !parse_port(digits, port)) return fail(ERROR_WINHTTP_INVALID_URL);
        host = host.substr(0, sep);
    }

    /* the query stays in the path when the caller does not ask for it separately */
    std::wstring_view extra = path.substr(path.size());
    if (size_t query = path.find(L'?'); query != path.npos && uc->dwExtraInfoLength)
    {
        extra = path.substr(query);
        path = path.substr(0, query);
    }

    ComponentWriter writer;
    writer.set(uc->lpszScheme, uc->dwSchemeLength, scheme);
    writer.set(uc->lpszUserName, uc->dwUserNameLength, user);
    writer.set(uc->lpszPassword, uc->dwPasswordLength, password);
    writer.set(uc->lpszHostName, uc->dwHostNameLength, host);
    writer.set(uc->lpszUrlPath, uc->dwUrlPathLength, path);
    writer.set(uc->lpszExtraInfo, uc->dwExtraInfoLength, extra);
    if (writer.error) return fail(writer.error);
    if (writer.overflow) return fail(ERROR_INSUFFICIENT_BUFFER);

    uc->nScheme = scheme_number;
    uc->nPort = port;
    return TRUE;
}

} /* extern "C" */
