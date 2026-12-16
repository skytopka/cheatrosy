#include "offsets_load.h"
#include "sng_obf.hpp"
#include <Windows.h>
#include <winhttp.h>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <unordered_map>
#pragma comment(lib, "winhttp.lib")

#define OFF_DEF(n) std::uintptr_t off::n;
OFF_BIND(OFF_DEF)
#undef OFF_DEF

static std::unordered_map<std::string, std::uintptr_t*> g_off;
static std::string g_file;
static std::string g_at;

static bool field(const std::string& body, const char* key, std::string& out)
{
    auto p = body.find(std::string("\"") + key + "\"");
    if (p == std::string::npos)
        return false;
    auto q = body.find('"', body.find(':', p) + 1);
    if (q == std::string::npos)
        return false;
    auto e = body.find('"', q + 1);
    if (e == std::string::npos)
        return false;
    out = body.substr(q + 1, e - q - 1);
    return true;
}

static bool active(const std::string& body)
{
    auto p = body.find("\"active\"");
    if (p == std::string::npos)
        return false;
    auto t = body.find("true", p);
    return t != std::string::npos && t < p + 24;
}

static bool apply(const std::string& body)
{
    auto p = body.find("\"offsets\"");
    if (p == std::string::npos)
        return false;
    auto i = body.find('{', p);
    if (i == std::string::npos)
        return false;
    i++;
    int n = 0;
    while (i < body.size() && body[i] != '}') {
        while (i < body.size() && body[i] != '"' && body[i] != '}')
            i++;
        if (i >= body.size() || body[i] != '"')
            break;
        auto a = ++i;
        while (i < body.size() && body[i] != '"')
            i++;
        std::string name = body.substr(a, i - a);
        auto c = body.find(':', i);
        if (c == std::string::npos)
            break;
        i = c + 1;
        while (i < body.size() && (body[i] == ' ' || body[i] == '\t' || body[i] == '\r' || body[i] == '\n'))
            i++;
        unsigned long long v = 0;
        if (i < body.size() && body[i] == '-')
            i++;
        bool any = false;
        while (i < body.size() && body[i] >= '0' && body[i] <= '9') {
            v = v * 10ull + (unsigned)(body[i] - '0');
            i++;
            any = true;
        }
        auto it = g_off.find(name);
        if (any && it != g_off.end()) {
            *it->second = (std::uintptr_t)v;
            n++;
        }
    }
    return n > 0;
}

static bool read_file(const std::string& p, std::string& out)
{
    std::ifstream in(p, std::ios::binary);
    if (!in)
        return false;
    out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    return !out.empty();
}

static std::string http_offsets()
{
    std::string body;
    HINTERNET ses = WinHttpOpen(SNG_OBFW(L"sng"), WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!ses)
        return body;
    WinHttpSetTimeouts(ses, 4000, 4000, 4000, 4000);
    HINTERNET con = WinHttpConnect(ses, SNG_OBFW(L"awaky1337.github.io"), INTERNET_DEFAULT_HTTPS_PORT, 0);
    HINTERNET req = con ? WinHttpOpenRequest(con, L"GET", SNG_OBFW(L"/rob-run-offsets/api/offsets.json"), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE) : nullptr;
    if (req && WinHttpSendRequest(req, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) && WinHttpReceiveResponse(req, nullptr)) {
        for (;;) {
            DWORD n = 0;
            if (!WinHttpQueryDataAvailable(req, &n) || !n)
                break;
            std::string chunk(n, '\0');
            DWORD got = 0;
            if (!WinHttpReadData(req, chunk.data(), n, &got) || !got)
                break;
            chunk.resize(got);
            body += chunk;
        }
    }
    if (req)
        WinHttpCloseHandle(req);
    if (con)
        WinHttpCloseHandle(con);
    WinHttpCloseHandle(ses);
    return body;
}

static bool pull(bool /*say*/)
{
    std::string body = http_offsets();
    std::string got_at;
    if (active(body) && field(body, SNG_OBF("dumped_at"), got_at) && apply(body)) {
        if (got_at != g_at) {
            std::ofstream out(g_file, std::ios::binary);
            out << body;
            g_at = got_at;
        }
        return true;
    }
    std::string cached;
    std::string cache_at;
    if (read_file(g_file, cached) && field(cached, SNG_OBF("dumped_at"), cache_at) && cache_at != g_at && apply(cached)) {
        g_at = cache_at;
        return true;
    }
    return !g_at.empty();
}

static DWORD WINAPI poll(void*)
{
    for (;;) {
        Sleep(20000);
        pull(false);
    }
}

bool offsets_load()
{
    off::w_laundry = 0x158;
#define OFF_ROW(n) g_off.emplace(#n, &off::n);
    OFF_BIND(OFF_ROW)
#undef OFF_ROW
    char path[MAX_PATH];
    GetModuleFileNameA(nullptr, path, MAX_PATH);
    g_file = path;
    auto slash = g_file.find_last_of("\\/");
    g_file = (slash == std::string::npos ? std::string() : g_file.substr(0, slash + 1)) + SNG_OBF("offsets-cache.json");
    bool ok = pull(false);
    HANDLE th = CreateThread(nullptr, 0, poll, nullptr, 0, nullptr);
    if (th)
        CloseHandle(th);
    return ok;
}
