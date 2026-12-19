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
#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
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

std::wstring from_utf8(const std::string &s)
{
    const char *p = s.c_str();
    mbstate_t st = {};
    size_t len = mbsrtowcs(nullptr, &p, 0, &st);
    if (len == (size_t)-1) return {};
    std::wstring out(len, L'\0');
    p = s.c_str();
    st = {};
    mbsrtowcs(out.data(), &p, len + 1, &st);
    return out;
}

/* ---- handles ---------------------------------------------------------- */

struct Handle
{
    enum Type { SESSION, CONNECT, REQUEST } type;
    explicit Handle(Type t) : type(t) {}
    virtual ~Handle() = default;
};

struct Session : Handle
{
    std::string agent;
    DWORD access = 0;
    std::string proxy;
    int connect_timeout_ms = 60000;
    int send_timeout_ms = 30000;
    int receive_timeout_ms = 30000;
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
    DWORD security_flags = 0;
    std::vector<std::string> headers; /* request headers, "Name: value" */

    bool sent = false;
    std::string status_line;               /* "HTTP/1.1 200 OK" */
    std::vector<std::string> resp_headers; /* "Name: value" */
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

std::shared_ptr<Handle> lookup(HINTERNET hi)
{
    std::lock_guard<std::mutex> l(g_lock);
    auto it = g_handles.find((Handle *)hi);
    return it == g_handles.end() ? nullptr : it->second;
}

template <class T> std::shared_ptr<T> lookup_as(HINTERNET hi, Handle::Type type)
{
    auto h = lookup(hi);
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

/* ---- helpers ---------------------------------------------------------- */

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

std::string header_name(const std::string &line)
{
    size_t c = line.find(':');
    return c == std::string::npos ? line : line.substr(0, c);
}

/* case-insensitive lookup, returns value with surrounding blanks trimmed */
const std::string *find_header(const std::vector<std::string> &hdrs, const std::string &name, std::string &value)
{
    for (const auto &h : hdrs)
    {
        size_t c = h.find(':');
        if (c == std::string::npos) continue;
        if (c != name.size() || strncasecmp(h.c_str(), name.c_str(), c)) continue;
        size_t b = h.find_first_not_of(" \t", c + 1);
        size_t e = h.find_last_not_of(" \t");
        value = b == std::string::npos ? std::string() : h.substr(b, e - b + 1);
        return &h;
    }
    return nullptr;
}

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wc99-designator"
#pragma clang diagnostic ignored "-Wc++20-designator"
static const char *const query_names[WINHTTP_QUERY_EXPECT + 1] = {
    [WINHTTP_QUERY_MIME_VERSION] = "MIME-Version",
    [WINHTTP_QUERY_CONTENT_TYPE] = "Content-Type",
    [WINHTTP_QUERY_CONTENT_TRANSFER_ENCODING] = "Content-Transfer-Encoding",
    [WINHTTP_QUERY_CONTENT_ID] = "Content-ID",
    [WINHTTP_QUERY_CONTENT_DESCRIPTION] = "Content-Description",
    [WINHTTP_QUERY_CONTENT_LENGTH] = "Content-Length",
    [WINHTTP_QUERY_CONTENT_LANGUAGE] = "Content-Language",
    [WINHTTP_QUERY_ALLOW] = "Allow",
    [WINHTTP_QUERY_PUBLIC] = "Public",
    [WINHTTP_QUERY_DATE] = "Date",
    [WINHTTP_QUERY_EXPIRES] = "Expires",
    [WINHTTP_QUERY_LAST_MODIFIED] = "Last-Modified",
    [WINHTTP_QUERY_MESSAGE_ID] = "Message-ID",
    [WINHTTP_QUERY_URI] = "URI",
    [WINHTTP_QUERY_DERIVED_FROM] = "Derived-From",
    [WINHTTP_QUERY_COST] = "Cost",
    [WINHTTP_QUERY_LINK] = "Link",
    [WINHTTP_QUERY_PRAGMA] = "Pragma",
    [WINHTTP_QUERY_CONNECTION] = "Connection",
    [WINHTTP_QUERY_ACCEPT] = "Accept",
    [WINHTTP_QUERY_ACCEPT_CHARSET] = "Accept-Charset",
    [WINHTTP_QUERY_ACCEPT_ENCODING] = "Accept-Encoding",
    [WINHTTP_QUERY_ACCEPT_LANGUAGE] = "Accept-Language",
    [WINHTTP_QUERY_AUTHORIZATION] = "Authorization",
    [WINHTTP_QUERY_CONTENT_ENCODING] = "Content-Encoding",
    [WINHTTP_QUERY_FORWARDED] = "Forwarded",
    [WINHTTP_QUERY_FROM] = "From",
    [WINHTTP_QUERY_IF_MODIFIED_SINCE] = "If-Modified-Since",
    [WINHTTP_QUERY_LOCATION] = "Location",
    [WINHTTP_QUERY_ORIG_URI] = "Orig-URI",
    [WINHTTP_QUERY_REFERER] = "Referer",
    [WINHTTP_QUERY_RETRY_AFTER] = "Retry-After",
    [WINHTTP_QUERY_SERVER] = "Server",
    [WINHTTP_QUERY_TITLE] = "Title",
    [WINHTTP_QUERY_USER_AGENT] = "User-Agent",
    [WINHTTP_QUERY_WWW_AUTHENTICATE] = "WWW-Authenticate",
    [WINHTTP_QUERY_PROXY_AUTHENTICATE] = "Proxy-Authenticate",
    [WINHTTP_QUERY_ACCEPT_RANGES] = "Accept-Ranges",
    [WINHTTP_QUERY_SET_COOKIE] = "Set-Cookie",
    [WINHTTP_QUERY_COOKIE] = "Cookie",
    [WINHTTP_QUERY_REFRESH] = "Refresh",
    [WINHTTP_QUERY_CONTENT_DISPOSITION] = "Content-Disposition",
    [WINHTTP_QUERY_AGE] = "Age",
    [WINHTTP_QUERY_CACHE_CONTROL] = "Cache-Control",
    [WINHTTP_QUERY_CONTENT_BASE] = "Content-Base",
    [WINHTTP_QUERY_CONTENT_LOCATION] = "Content-Location",
    [WINHTTP_QUERY_CONTENT_MD5] = "Content-MD5",
    [WINHTTP_QUERY_CONTENT_RANGE] = "Content-Range",
    [WINHTTP_QUERY_ETAG] = "ETag",
    [WINHTTP_QUERY_HOST] = "Host",
    [WINHTTP_QUERY_IF_MATCH] = "If-Match",
    [WINHTTP_QUERY_IF_NONE_MATCH] = "If-None-Match",
    [WINHTTP_QUERY_IF_RANGE] = "If-Range",
    [WINHTTP_QUERY_IF_UNMODIFIED_SINCE] = "If-Unmodified-Since",
    [WINHTTP_QUERY_MAX_FORWARDS] = "Max-Forwards",
    [WINHTTP_QUERY_PROXY_AUTHORIZATION] = "Proxy-Authorization",
    [WINHTTP_QUERY_RANGE] = "Range",
    [WINHTTP_QUERY_TRANSFER_ENCODING] = "Transfer-Encoding",
    [WINHTTP_QUERY_UPGRADE] = "Upgrade",
    [WINHTTP_QUERY_VARY] = "Vary",
    [WINHTTP_QUERY_VIA] = "Via",
    [WINHTTP_QUERY_WARNING] = "Warning",
    [WINHTTP_QUERY_EXPECT] = "Expect",
};
#pragma clang diagnostic pop

struct TransferState
{
    Request *req;
};

size_t write_cb(char *ptr, size_t size, size_t nmemb, void *ud)
{
    auto *r = (Request *)ud;
    r->body.insert(r->body.end(), ptr, ptr + size * nmemb);
    return size * nmemb;
}

size_t header_cb(char *ptr, size_t size, size_t nmemb, void *ud)
{
    auto *r = (Request *)ud;
    size_t n = size * nmemb;
    std::string line(ptr, n);
    while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) line.pop_back();
    if (line.compare(0, 5, "HTTP/") == 0)
    {
        /* new response (redirect or final): drop what we collected so far */
        r->status_line = line;
        r->resp_headers.clear();
    }
    else if (!line.empty())
        r->resp_headers.push_back(line);
    return n;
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
    Session &s = *r.connect->session;
    const Connect &c = *r.connect;

    INTERNET_PORT port = c.port ? c.port : (r.secure ? INTERNET_DEFAULT_HTTPS_PORT : INTERNET_DEFAULT_HTTP_PORT);
    std::string url = std::string(r.secure ? "https://" : "http://") + c.host + ":" + std::to_string(port) + r.object;

    CURL *h = curl.get();
    curl_easy_setopt(h, CURLOPT_URL, url.c_str());
    curl_easy_setopt(h, CURLOPT_USERAGENT, s.agent.c_str());
    curl_easy_setopt(h, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(h, CURLOPT_MAXREDIRS, 10L);
    curl_easy_setopt(h, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(h, CURLOPT_CONNECTTIMEOUT_MS, (long)s.connect_timeout_ms);
    if (s.receive_timeout_ms > 0)
    {
        curl_easy_setopt(h, CURLOPT_LOW_SPEED_LIMIT, 1L);
        curl_easy_setopt(h, CURLOPT_LOW_SPEED_TIME, (long)std::max(1, s.receive_timeout_ms / 1000));
    }
    if (s.access == WINHTTP_ACCESS_TYPE_NO_PROXY) curl_easy_setopt(h, CURLOPT_PROXY, "");
    else if (s.access == WINHTTP_ACCESS_TYPE_NAMED_PROXY && !s.proxy.empty())
        curl_easy_setopt(h, CURLOPT_PROXY, s.proxy.c_str());

    if (r.security_flags & SECURITY_FLAG_IGNORE_UNKNOWN_CA) curl_easy_setopt(h, CURLOPT_SSL_VERIFYPEER, 0L);
    if (r.security_flags & SECURITY_FLAG_IGNORE_CERT_CN_INVALID) curl_easy_setopt(h, CURLOPT_SSL_VERIFYHOST, 0L);
    if (r.security_flags & SECURITY_FLAG_IGNORE_CERT_DATE_INVALID) curl_easy_setopt(h, CURLOPT_SSL_VERIFYPEER, 0L);

    if (r.verb == "HEAD") curl_easy_setopt(h, CURLOPT_NOBODY, 1L);
    else if (r.verb != "GET" || data_len) curl_easy_setopt(h, CURLOPT_CUSTOMREQUEST, r.verb.c_str());
    if (data_len)
    {
        curl_easy_setopt(h, CURLOPT_POSTFIELDSIZE_LARGE, (curl_off_t)data_len);
        curl_easy_setopt(h, CURLOPT_COPYPOSTFIELDS, (const char *)data);
    }

    std::vector<std::string> all = r.headers;
    add_header_block(all, extra_headers);
    all.push_back("Expect:");
    std::unique_ptr<curl_slist, decltype(&curl_slist_free_all)> list(nullptr, curl_slist_free_all);
    for (const auto &line : all)
    {
        curl_slist *n = curl_slist_append(list.get(), line.c_str());
        if (!n) return false;
        list.release();
        list.reset(n);
    }
    curl_easy_setopt(h, CURLOPT_HTTPHEADER, list.get());

    r.status_line.clear();
    r.resp_headers.clear();
    r.body.clear();
    r.body_pos = 0;
    curl_easy_setopt(h, CURLOPT_WRITEFUNCTION, write_cb);
    curl_easy_setopt(h, CURLOPT_WRITEDATA, &r);
    curl_easy_setopt(h, CURLOPT_HEADERFUNCTION, header_cb);
    curl_easy_setopt(h, CURLOPT_HEADERDATA, &r);

    CURLcode rc = curl_easy_perform(h);
    if (rc != CURLE_OK)
    {
        WARN("curl error %d: %s\n", (int)rc, curl_easy_strerror(rc));
        SetLastError(map_curl_error(rc));
        return false;
    }
    r.sent = true;
    return true;
}

BOOL return_string(const std::string &utf8, LPVOID buffer, LPDWORD len)
{
    std::wstring w = from_utf8(utf8);
    DWORD need = (DWORD)(w.size() + 1) * sizeof(WCHAR);
    if (!buffer || *len < need)
    {
        *len = need;
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }
    memcpy(buffer, w.c_str(), need);
    *len = need - sizeof(WCHAR);
    return TRUE;
}

} // namespace

extern "C" {

HINTERNET WINAPI WinHttpOpen(LPCWSTR agent, DWORD access, LPCWSTR proxy, LPCWSTR bypass, DWORD flags)
{
    TRACE("%s %lu\n", debugstr_w(agent), (unsigned long)access);
    if (flags & WINHTTP_FLAG_ASYNC) UNSUPPORTED("WINHTTP_FLAG_ASYNC");
    auto s = std::make_shared<Session>();
    s->agent = to_utf8(agent);
    s->access = access;
    if (access == WINHTTP_ACCESS_TYPE_NAMED_PROXY) s->proxy = to_utf8(proxy);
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
    if (referrer && *referrer) r->headers.push_back("Referer: " + to_utf8(referrer));
    if (accept)
    {
        std::string list;
        for (; *accept; accept++) list += (list.empty() ? "" : ", ") + to_utf8(*accept);
        if (!list.empty()) r->headers.push_back("Accept: " + list);
    }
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

BOOL WINAPI WinHttpAddRequestHeaders(HINTERNET hrequest, LPCWSTR headers, DWORD len, DWORD modifiers)
{
    auto r = lookup_as<Request>(hrequest, Handle::REQUEST);
    if (!r) return FALSE;
    if (!headers || !len)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    add_header_block(r->headers, to_utf8(headers, len == ~0u ? (size_t)-1 : len));
    return TRUE;
}

BOOL WINAPI WinHttpSendRequest(HINTERNET hrequest, LPCWSTR headers, DWORD headers_len, LPVOID optional,
                               DWORD optional_len, DWORD total_len, DWORD_PTR context)
{
    auto r = lookup_as<Request>(hrequest, Handle::REQUEST);
    if (!r) return FALSE;
    if (total_len > optional_len) UNSUPPORTED("total_len %lu > optional_len %lu (WinHttpWriteData)",
                                              (unsigned long)total_len, (unsigned long)optional_len);
    std::string extra;
    if (headers && headers_len) extra = to_utf8(headers, headers_len == ~0u ? (size_t)-1 : headers_len);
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
    if (!buflen)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if (!r->sent || r->status_line.empty())
    {
        SetLastError(ERROR_WINHTTP_INCORRECT_HANDLE_STATE);
        return FALSE;
    }

    DWORD id = level & 0xffff;
    bool number = level & WINHTTP_QUERY_FLAG_NUMBER;
    if (level & (WINHTTP_QUERY_FLAG_REQUEST_HEADERS | WINHTTP_QUERY_FLAG_SYSTEMTIME))
        UNSUPPORTED("query flags 0x%lx", (unsigned long)(level & 0xffff0000));

    /* status line: "HTTP/1.1 200 OK" */
    std::string version, text;
    DWORD code = 0;
    {
        size_t sp = r->status_line.find(' ');
        version = r->status_line.substr(0, sp);
        if (sp != std::string::npos)
        {
            code = (DWORD)strtoul(r->status_line.c_str() + sp + 1, nullptr, 10);
            size_t sp2 = r->status_line.find(' ', sp + 1);
            if (sp2 != std::string::npos) text = r->status_line.substr(sp2 + 1);
        }
    }

    std::string value;
    switch (id)
    {
    case WINHTTP_QUERY_STATUS_CODE:
        if (!number) value = std::to_string(code);
        else
        {
            if (!buffer || *buflen < sizeof(DWORD))
            {
                *buflen = sizeof(DWORD);
                SetLastError(ERROR_INSUFFICIENT_BUFFER);
                return FALSE;
            }
            *(DWORD *)buffer = code;
            *buflen = sizeof(DWORD);
            return TRUE;
        }
        break;
    case WINHTTP_QUERY_STATUS_TEXT: value = text; break;
    case WINHTTP_QUERY_VERSION: value = version; break;
    case WINHTTP_QUERY_REQUEST_METHOD: value = r->verb; break;
    case WINHTTP_QUERY_RAW_HEADERS:
    case WINHTTP_QUERY_RAW_HEADERS_CRLF:
    {
        const char *sep = id == WINHTTP_QUERY_RAW_HEADERS ? "\0" : "\r\n";
        size_t seplen = id == WINHTTP_QUERY_RAW_HEADERS ? 1 : 2;
        std::string raw = r->status_line;
        raw.append(sep, seplen);
        for (const auto &h : r->resp_headers) { raw += h; raw.append(sep, seplen); }
        if (id == WINHTTP_QUERY_RAW_HEADERS_CRLF) raw.append("\r\n");
        else raw.push_back('\0');
        std::wstring w = from_utf8(raw);
        DWORD need = (DWORD)(w.size() + 1) * sizeof(WCHAR);
        if (!buffer || *buflen < need)
        {
            *buflen = need;
            SetLastError(ERROR_INSUFFICIENT_BUFFER);
            return FALSE;
        }
        memcpy(buffer, w.c_str(), need);
        *buflen = need - sizeof(WCHAR);
        return TRUE;
    }
    default:
    {
        std::string hname;
        if (id == WINHTTP_QUERY_CUSTOM)
        {
            if (!name)
            {
                SetLastError(ERROR_INVALID_PARAMETER);
                return FALSE;
            }
            hname = to_utf8(name);
        }
        else if (id < sizeof(query_names) / sizeof(query_names[0]) && query_names[id]) hname = query_names[id];
        else
        {
            SetLastError(ERROR_INVALID_PARAMETER);
            return FALSE;
        }
        /* honour the index of repeated headers */
        DWORD want = index ? *index : 0, seen = 0;
        bool found = false;
        for (const auto &h : r->resp_headers)
        {
            std::string v;
            std::vector<std::string> one{h};
            if (!find_header(one, hname, v)) continue;
            if (seen++ == want) { value = v; found = true; break; }
        }
        if (!found)
        {
            SetLastError(ERROR_WINHTTP_HEADER_NOT_FOUND);
            return FALSE;
        }
        if (index) *index = want + 1;
        break;
    }
    }

    if (number)
    {
        if (!buffer || *buflen < sizeof(DWORD))
        {
            *buflen = sizeof(DWORD);
            SetLastError(ERROR_INSUFFICIENT_BUFFER);
            return FALSE;
        }
        *(DWORD *)buffer = (DWORD)strtoul(value.c_str(), nullptr, 10);
        *buflen = sizeof(DWORD);
        return TRUE;
    }
    return return_string(value, buffer, buflen);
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
    auto h = lookup(handle);
    if (!h)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (option == WINHTTP_OPTION_SECURITY_FLAGS && h->type == Handle::REQUEST)
    {
        if (!buffer || len < sizeof(DWORD))
        {
            SetLastError(ERROR_INSUFFICIENT_BUFFER);
            return FALSE;
        }
        ((Request *)h.get())->security_flags = *(DWORD *)buffer;
        return TRUE;
    }
    UNSUPPORTED("option %lu on handle type %d", (unsigned long)option, (int)h->type);
}

BOOL WINAPI WinHttpSetTimeouts(HINTERNET handle, int resolve, int connect, int send, int receive)
{
    auto s = lookup_as<Session>(handle, Handle::SESSION);
    if (!s) return FALSE;
    if (connect) s->connect_timeout_ms = connect;
    if (send) s->send_timeout_ms = send;
    if (receive) s->receive_timeout_ms = receive;
    return TRUE;
}

BOOL WINAPI WinHttpCheckPlatform(void)
{
    return TRUE;
}

} /* extern "C" */
