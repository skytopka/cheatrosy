// Overlay-side /v1/heartbeat pinger. Mirror of loader's heartbeat but for the
// injected process so the server knows the overlay is still running even if
// the loader window has been closed.
//
// shortcut: duplicates HWID/HTTPS code the loader already has. Fine — the two
//          binaries are built and shipped independently; shared lib adds build
//          complexity for no runtime win.

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "sng_session.hpp"
#include <winsock2.h>
#include <windows.h>
#include <ws2ipdef.h>
#include <iphlpapi.h>
#include <winhttp.h>
#include <wincrypt.h>
#include <tlhelp32.h>
#include <shlwapi.h>
#include <intrin.h>
#pragma comment(lib, "shlwapi.lib")
#include <cstdio>
#include <string>
#include <vector>
#include <thread>
#include <atomic>

/* Session-revoke banner, published by heartbeat and drawn by esp.cpp
 * (sng_draw_revoke_banner). Zeroed means no banner. */
extern "C" {
    char g_sng_revoke_reason[128] = {0};
    volatile long g_sng_revoke_until_tick = 0;
}
volatile int g_sng_fov_live = -1;   /* -1 disabled, 0 pending, 1 active */

#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "crypt32.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "iphlpapi.lib")

extern std::string g_sng_user;
extern std::string g_sng_key;

namespace {

constexpr wchar_t kHost[]      = L"35-189-212-16.sslip.io";
constexpr wchar_t kHeartPath[] = L"/v1/heartbeat";
constexpr const char* kPin     = "EC708E4FEFF7EA6BF37C488D4FB715EC83293E706ECA3067BB382D3FCF08361E";

// --- HWID collection (mirrors loader auth.cpp) ---
std::string sha256_hex(const std::string& in) {
    HCRYPTPROV p=0; HCRYPTHASH h=0;
    if (!CryptAcquireContextW(&p, nullptr, nullptr, PROV_RSA_AES, CRYPT_VERIFYCONTEXT)) return {};
    if (!CryptCreateHash(p, CALG_SHA_256, 0, 0, &h)) { CryptReleaseContext(p,0); return {}; }
    CryptHashData(h, (const BYTE*)in.data(), (DWORD)in.size(), 0);
    BYTE d[32]; DWORD dsz=32; CryptGetHashParam(h, HP_HASHVAL, d, &dsz, 0);
    CryptDestroyHash(h); CryptReleaseContext(p,0);
    static const char* hex="0123456789abcdef";
    std::string o; o.reserve(64);
    for (DWORD i=0;i<dsz;++i) { o.push_back(hex[d[i]>>4]); o.push_back(hex[d[i]&0xF]); }
    return o;
}
std::string smbios_uuid() {
    DWORD sz = GetSystemFirmwareTable('RSMB', 0, nullptr, 0);
    if (!sz) return {};
    std::vector<BYTE> buf(sz);
    if (GetSystemFirmwareTable('RSMB', 0, buf.data(), sz) != sz) return {};
    const BYTE* p = buf.data()+8; const BYTE* end = buf.data()+sz;
    while (p+4 < end) {
        BYTE type=p[0], len=p[1];
        if (type==1 && len>=0x18) {
            const BYTE* u=p+0x8; char hex[33]{};
            for (int i=0;i<16;++i) snprintf(hex+i*2,3,"%02x",u[i]);
            return hex;
        }
        p+=len;
        while (p+1<end && !(p[0]==0 && p[1]==0)) ++p;
        p+=2;
    }
    return {};
}
std::string first_mac() {
    ULONG sz=0;
    GetAdaptersAddresses(AF_UNSPEC, GAA_FLAG_SKIP_MULTICAST|GAA_FLAG_SKIP_DNS_SERVER, nullptr, nullptr, &sz);
    if (!sz) return {};
    std::vector<BYTE> buf(sz);
    auto* a = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buf.data());
    if (GetAdaptersAddresses(AF_UNSPEC, GAA_FLAG_SKIP_MULTICAST|GAA_FLAG_SKIP_DNS_SERVER, nullptr, a, &sz) != NO_ERROR) return {};
    for (auto* cur=a; cur; cur=cur->Next) {
        if (cur->IfType == IF_TYPE_SOFTWARE_LOOPBACK) continue;
        if (cur->PhysicalAddressLength < 6) continue;
        char hex[13]{};
        for (int i=0;i<6;++i) snprintf(hex+i*2,3,"%02x",cur->PhysicalAddress[i]);
        return hex;
    }
    return {};
}
std::string volume_serial() {
    DWORD s=0;
    GetVolumeInformationW(L"C:\\", nullptr, 0, &s, nullptr, nullptr, nullptr, 0);
    char b[9]{}; snprintf(b, sizeof b, "%08lx", (unsigned long)s);
    return b;
}
std::string collect_hwid() {
    std::string composite = smbios_uuid()+"|"+first_mac()+"|"+volume_serial();
    std::string h = sha256_hex(composite);
    return h.empty() ? std::string(64,'0') : h;
}

std::string json_escape(const std::string& s) {
    std::string o; o.reserve(s.size()+2);
    for (char c : s) {
        switch (c) {
            case '"':  o += "\\\""; break;
            case '\\': o += "\\\\"; break;
            case '\n': o += "\\n"; break;
            case '\r': o += "\\r"; break;
            case '\t': o += "\\t"; break;
            default:
                if ((unsigned char)c < 0x20) { char b[8]; snprintf(b,sizeof b,"\\u%04x",c); o+=b; }
                else o.push_back(c);
        }
    }
    return o;
}

long json_pick_num(const std::string& body, const char* key) {
    std::string pat = std::string("\"")+key+"\":";
    size_t at = body.find(pat);
    if (at == std::string::npos) return -1;
    at += pat.size();
    while (at < body.size() && (body[at]==' '||body[at]=='\t')) ++at;
    char* e = nullptr;
    long v = strtol(body.c_str()+at, &e, 10);
    return e == body.c_str()+at ? -1 : v;
}
std::string json_pick_str(const std::string& body, const char* key) {
    std::string pat = std::string("\"")+key+"\":\"";
    size_t at = body.find(pat);
    if (at == std::string::npos) return {};
    at += pat.size();
    size_t end = body.find('"', at);
    if (end == std::string::npos) return {};
    return body.substr(at, end-at);
}

bool pin_check(HINTERNET req) {
    PCCERT_CONTEXT ctx = nullptr;
    DWORD sz = sizeof ctx;
    if (!WinHttpQueryOption(req, WINHTTP_OPTION_SERVER_CERT_CONTEXT, &ctx, &sz) || !ctx) return false;
    unsigned char fp[32]; DWORD fpSz = sizeof fp;
    BOOL hashed = CryptHashCertificate(0, CALG_SHA_256, 0, ctx->pbCertEncoded, ctx->cbCertEncoded, fp, &fpSz);
    CertFreeCertificateContext(ctx);
    if (!hashed) return false;
    static const char* H = "0123456789ABCDEF";
    char hex[65]{}; for (int i=0;i<32;++i) { hex[i*2]=H[fp[i]>>4]; hex[i*2+1]=H[fp[i]&0xF]; }
    return _stricmp(hex, kPin) == 0;
}

struct HB { bool ok; std::string reason; };
HB heartbeat_once(const std::string& user, const std::string& key) {
    HB r{ false, "" };
    std::string body =
        "{\"user\":\""  + json_escape(user) +
        "\",\"pass\":\"" + json_escape(key) +
        "\",\"hwid\":\"" + collect_hwid() + "\"}";

    HINTERNET s = WinHttpOpen(L"sngOverlay/1.0", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                              WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!s) { r.reason="no session"; return r; }
    WinHttpSetTimeouts(s, 3000, 3000, 3000, 5000);
    HINTERNET c = WinHttpConnect(s, kHost, INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!c) { WinHttpCloseHandle(s); r.reason="connect"; return r; }
    HINTERNET q = WinHttpOpenRequest(c, L"POST", kHeartPath, nullptr,
                                     WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                     WINHTTP_FLAG_SECURE);
    if (!q) { WinHttpCloseHandle(c); WinHttpCloseHandle(s); r.reason="req"; return r; }
    const wchar_t h[] = L"Content-Type: application/json\r\n";
    BOOL ok = WinHttpSendRequest(q, h, -1L, (LPVOID)body.data(), (DWORD)body.size(), (DWORD)body.size(), 0);
    if (!ok) { r.reason="send"; goto done; }
    if (!WinHttpReceiveResponse(q, nullptr)) { r.reason="receive"; goto done; }
    if (!pin_check(q)) { r.reason="cert pin mismatch"; goto done; }
    {
        std::string reply;
        DWORD avail=0;
        while (WinHttpQueryDataAvailable(q, &avail) && avail) {
            std::string chunk(avail,'\0'); DWORD read=0;
            if (!WinHttpReadData(q, chunk.data(), avail, &read)) break;
            reply.append(chunk.data(), read);
        }
        long okflag = json_pick_num(reply, "ok");
        if (okflag != 1) {
            r.reason = json_pick_str(reply, "reason");
            if (r.reason.empty()) r.reason = "declined";
            goto done;
        }
        r.ok = true;
    }
done:
    WinHttpCloseHandle(q); WinHttpCloseHandle(c); WinHttpCloseHandle(s);
    return r;
}

std::atomic<bool> s_started{ false };

// Simple analyzer-presence scan. Shares the same blacklist pattern the loader
// guard uses. Kept in overlay so detection also fires when loader has exited.
bool scan_analyzers(std::string& hit) {
    static const wchar_t* kBad[] = {
        L"windbg.exe", L"windbgx.exe",
        L"x64dbg.exe", L"x32dbg.exe", L"x64_dbg.exe",
        L"ida.exe", L"ida64.exe", L"idag.exe", L"idag64.exe", L"idaw.exe", L"idaw64.exe",
        L"ghidra.exe", L"ghidrarun.bat",
        L"cheatengine-x86_64.exe", L"cheatengine-i386.exe",
        L"processhacker.exe", L"systeminformer.exe",
        L"binaryninja.exe",
        L"httpdebuggerui.exe", L"httptoolkit.exe",
        L"fiddler.exe", L"fiddler everywhere.exe",
        L"wireshark.exe", L"tshark.exe",
        L"scylla_x64.exe", L"scylla_x86.exe",
        /* .NET / IL2CPP analyzers */
        L"dnspy.exe", L"dnspyex.exe", L"dnspy-x86.exe",
        L"ilspy.exe", L"dotpeek64.exe", L"dotpeek.exe",
        L"il2cppdumper.exe", L"il2cppinspector.exe",
        /* PE + packer analysis */
        L"pe-bear.exe", L"pebear.exe", L"die.exe", L"diec.exe", L"peid.exe",
        /* Network interception */
        L"mitmproxy.exe", L"mitmweb.exe", L"burpsuite.exe",
        L"charles.exe", L"proxifier.exe", L"tcpview.exe", L"tcpview64.exe",
        /* Memory / cheat frameworks */
        L"reclass.exe", L"reclass64.exe", L"reclass.net.exe", L"reclassex.exe",
        L"ollydbg.exe", L"immunity debugger.exe",
    };
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W pe{ sizeof(pe) };
    bool found = false;
    if (Process32FirstW(snap, &pe)) {
        do {
            for (const wchar_t* n : kBad) {
                if (_wcsicmp(pe.szExeFile, n) == 0) {
                    found = true;
                    char u8[128]{};
                    WideCharToMultiByte(CP_UTF8, 0, pe.szExeFile, -1, u8, sizeof u8, nullptr, nullptr);
                    hit = u8;
                    break;
                }
            }
        } while (!found && Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    if (found) return true;

    /* Secondary signal: window-title match. Catches a renamed exe
     * (ida_hidden.exe) that didn't bother renaming its IDA window. */
    struct Ctx { std::string* hit_out; bool found; } ctx{ &hit, false };
    EnumWindows([](HWND h, LPARAM lp) -> BOOL {
        auto* c = reinterpret_cast<Ctx*>(lp);
        wchar_t title[256]{};
        if (GetWindowTextW(h, title, 256) <= 0) return TRUE;
        /* Needles are substring, case-insensitive. */
        static const wchar_t* kTitleBad[] = {
            L"x64dbg", L"x32dbg",
            L"IDA Pro", L"IDA -",
            L"Ghidra:", L"CodeBrowser:",
            L"Cheat Engine",
            L"ReClass", L"Process Hacker", L"System Informer",
            L"dnSpy", L"ILSpy", L"dotPeek",
            L"Binary Ninja",
            L"Fiddler", L"Wireshark",
            L"HTTP Debugger", L"HTTP Toolkit",
            L"mitmproxy", L"Burp Suite", L"Charles Proxy",
        };
        for (const wchar_t* needle : kTitleBad) {
            if (StrStrIW(title, needle)) {
                char u8[256]{};
                WideCharToMultiByte(CP_UTF8, 0, title, -1, u8, sizeof u8, nullptr, nullptr);
                *c->hit_out = std::string("window:") + u8;
                c->found = true;
                return FALSE;
            }
        }
        return TRUE;
    }, reinterpret_cast<LPARAM>(&ctx));
    return ctx.found;
}

// Server report. shortcut: duplicates /v1/report plumbing; sharing lib would
//          mean a second project in build_dev.bat for a 40-line function.
void post_report(const std::string& user, const std::string& key, const std::string& reason) {
    std::string body =
        "{\"hwid\":\"" + collect_hwid() +
        "\",\"reason\":\"" + json_escape(reason) + "\"}";
    HINTERNET s = WinHttpOpen(L"sngOverlay/1.0", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                              WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!s) return;
    WinHttpSetTimeouts(s, 2000, 2000, 2000, 3000);
    HINTERNET c = WinHttpConnect(s, kHost, INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!c) { WinHttpCloseHandle(s); return; }
    HINTERNET q = WinHttpOpenRequest(c, L"POST", L"/v1/report", nullptr,
                                     WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    if (!q) { WinHttpCloseHandle(c); WinHttpCloseHandle(s); return; }
    const wchar_t h[] = L"Content-Type: application/json\r\n";
    WinHttpSendRequest(q, h, -1L, (LPVOID)body.data(), (DWORD)body.size(), (DWORD)body.size(), 0);
    WinHttpReceiveResponse(q, nullptr);
    WinHttpCloseHandle(q); WinHttpCloseHandle(c); WinHttpCloseHandle(s);
    (void)user; (void)key;
}

} // namespace

namespace sng_session {

void start() {
    if (s_started.exchange(true)) return;
    if (g_sng_user.empty() || g_sng_key.empty()) {
        // Launched standalone (dev mode) — no creds. Skip heartbeat silently.
        return;
    }
    std::thread([] {
        std::string user = g_sng_user, key = g_sng_key;
        int fails = 0;
        std::string last_analyzer_hit;
        /* Owner allowlist: these usernames are exempt from analyzer scans so
         * the author can keep IDA open while working on the overlay. Comma-
         * separated, case-insensitive. Edit here when a new owner is added. */
        auto is_owner = [&user]() -> bool {
            static const char* const kOwners[] = { "sniegius", "killywilly" };
            for (const char* o : kOwners) {
                if (user.size() == std::strlen(o)) {
                    bool eq = true;
                    for (size_t i = 0; i < user.size(); ++i) {
                        char a = user[i], b = o[i];
                        if (a >= 'A' && a <= 'Z') a = (char)(a + 32);
                        if (b >= 'A' && b <= 'Z') b = (char)(b + 32);
                        if (a != b) { eq = false; break; }
                    }
                    if (eq) return true;
                }
            }
            return false;
        };
        bool owner = is_owner();
        for (;;) {
            Sleep(30000);
            std::string hit;
            if (!owner && scan_analyzers(hit) && hit != last_analyzer_hit) {
                post_report(user, key, "overlay: " + hit);
                last_analyzer_hit = hit;
            }
            auto r = heartbeat_once(user, key);
            if (r.ok) { fails = 0; continue; }
            const bool hard = r.reason=="revoked" || r.reason=="expired"
                           || r.reason=="hwid mismatch" || r.reason=="username mismatch";
            if (hard) {
                /* In-overlay red banner instead of MessageBoxW: less jarring,
                 * same info. Give the user 3s to read before ExitProcess so
                 * the watchdog doesn't respawn us. */
                std::strncpy(g_sng_revoke_reason, r.reason.c_str(),
                             sizeof g_sng_revoke_reason - 1);
                g_sng_revoke_reason[sizeof g_sng_revoke_reason - 1] = 0;
                InterlockedExchange((volatile LONG*)&g_sng_revoke_until_tick,
                                    (LONG)(GetTickCount() + 3000u));
                Sleep(3000);
                ExitProcess(2);
            }
            if (++fails >= 3) fails = 0; // tolerate flaky net; try again next cycle
        }
    }).detach();
}

} // namespace sng_session
