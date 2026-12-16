#include "offsets-load/offsets_load.h"
#include "sng_obf.hpp"
#include <Windows.h>
#include <winhttp.h>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <unordered_map>
#include <cstring>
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

/* ---------- kittyhook adapter (offsets.oshe.win) ---------------------------
 * Secondary live source. Fetched when awaky's feed is unreachable (the default
 * state for open-source builds). Format is nested:
 *   { "Offsets": { "BattleModel": { "BattleEntitiesModel": "0x90", ... }, ... } }
 * We flatten through a mapping table into g_off directly. Overlays cached
 * values from the shipped offsets-cache.json so stale keys get refreshed
 * every patch as long as kittyhook keeps dumping the game.                  */

struct kh_map { const char* cls; const char* field; const char* snake; };

static const kh_map KH_MAP[] = {
    { "BattleModel",          "BattleEntitiesModel",      "battle_entities" },
    { "BattleModel",          "BattleCameraModel",        "battle_camera"   },
    { "BattleModel",          "BattleInputModel",         "battle_input"    },
    { "BattleModel",          "BattleCharacterSlotsModel","battle_slots"    },
    { "BattleCameraModel",    "Position",                 "cam_pos"         },
    { "BattleCameraModel",    "Forward",                  "cam_fwd"         },
    { "BattleCameraModel",    "Right",                    "cam_right"       },
    { "BattleCameraModel",    "Up",                       "cam_up"          },
    { "BattleCharacterModel", "PrivateModel",             "char_private"    },
    { "BattleCharacterModel", "Id",                       "char_id"         },
    { "BattleCharacterModel", "Data",                     "char_data"       },
    { "BattleCharacterModel", "Config",                   "char_cfg"        },
    { "BattleCharacterModel", "ShotArgsModel",            "char_shot_args"  },
    { "BattleCharacterModel", "ShotInterpolationModel",   "char_shot_interp"},
    { "BattleCharacterModel", "Role",                     "common_role"     },
    { "WorldEntitiesModel",   "Containers",               "w_containers"    },
    { "WorldEntitiesModel",   "VehicleTrunks",            "w_vehicles"      },
    { "WorldEntitiesModel",   "Cars",                     "w_cars"          },
    { "WorldEntitiesModel",   "StaticLootObjects",        "w_static_loot"   },
    { "WorldEntitiesModel",   "RandomLootObjects",        "w_random_loot"   },
    { "WorldEntitiesModel",   "Cargos",                   "w_cargos"        },
    { "WorldEntitiesModel",   "SafeDoors",                "w_safes"         },
    { "WorldEntitiesModel",   "ContainerInventories",     "w_container_inv" },
    { "WorldEntitiesModel",   "Grenades",                 "w_grenades"      },
    { "WorldEntitiesModel",   "CashLootNodes",            "w_cash"          },
    { "WorldEntitiesModel",   "LootNodes",                "w_loots"         },
    { "WorldEntitiesModel",   "VehicleLoots",             "w_vloots"        },
    { "WorldEntitiesModel",   "VehicleTrunkInventories",  "w_vtrunks"       },
    { "WorldEntitiesModel",   "VehicleLootInventories",   "w_vloot_inv"     },
    { "WorldEntitiesModel",   "LootInventories",          "w_loot_inv"      },
    { "WorldEntitiesModel",   "CargoExchangeWorkbenches", "w_laundry"       },
};

/* Plain HTTPS GET; same vibes as http_offsets() but takes host/path params. */
static std::string http_get_plain(const wchar_t* host, const wchar_t* path)
{
    std::string body;
    HINTERNET ses = WinHttpOpen(L"sng", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!ses) return body;
    WinHttpSetTimeouts(ses, 4000, 4000, 4000, 4000);
    HINTERNET con = WinHttpConnect(ses, host, INTERNET_DEFAULT_HTTPS_PORT, 0);
    HINTERNET req = con ? WinHttpOpenRequest(con, L"GET", path, nullptr,
                                             WINHTTP_NO_REFERER,
                                             WINHTTP_DEFAULT_ACCEPT_TYPES,
                                             WINHTTP_FLAG_SECURE) : nullptr;
    if (req && WinHttpSendRequest(req, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                                   WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
        WinHttpReceiveResponse(req, nullptr)) {
        for (;;) {
            DWORD n = 0;
            if (!WinHttpQueryDataAvailable(req, &n) || !n) break;
            std::string chunk(n, '\0');
            DWORD got = 0;
            if (!WinHttpReadData(req, chunk.data(), n, &got) || !got) break;
            chunk.resize(got);
            body += chunk;
        }
    }
    if (req) WinHttpCloseHandle(req);
    if (con) WinHttpCloseHandle(con);
    WinHttpCloseHandle(ses);
    return body;
}

/* Find the FIRST value inside `cls`'s object matching `field`. Handles
 * quoted hex ("0x90"), unquoted decimal (144), or unquoted hex.
 *
 * Caveat: kittyhook's JSON uses the same names in two roles - BattleModel
 * has a FIELD "BattleCameraModel" (a pointer offset) and the top level has
 * a CLASS "BattleCameraModel" (an object of its own sub-fields). To avoid
 * matching the field by mistake, we start the search inside the top-level
 * "Offsets" container, and within that we match only class keys whose
 * character immediately after the key quote is a colon followed by '{'. */
static bool kh_lookup(const std::string& body, const char* cls, const char* field,
                       unsigned long long* out)
{
    auto off_p = body.find("\"Offsets\"");
    if (off_p == std::string::npos) return false;
    auto off_ob = body.find('{', off_p);
    if (off_ob == std::string::npos) return false;

    std::string cls_key = std::string("\"") + cls + "\"";
    size_t search_from = off_ob;
    size_t ob = std::string::npos;
    for (;;) {
        auto cp = body.find(cls_key, search_from);
        if (cp == std::string::npos) return false;
        /* Walk past the closing quote and whitespace; require ':' then '{'. */
        size_t j = cp + cls_key.size();
        while (j < body.size() && (body[j] == ' '||body[j]=='\t'||body[j]=='\r'||body[j]=='\n')) j++;
        if (j < body.size() && body[j] == ':') {
            j++;
            while (j < body.size() && (body[j] == ' '||body[j]=='\t'||body[j]=='\r'||body[j]=='\n')) j++;
            if (j < body.size() && body[j] == '{') { ob = j; break; }
        }
        search_from = cp + cls_key.size();
    }
    auto cb = ob + 1; int depth = 1;
    while (cb < body.size() && depth > 0) {
        if (body[cb] == '{') depth++;
        else if (body[cb] == '}') depth--;
        if (depth > 0) cb++;
    }
    if (depth != 0) return false;
    std::string fld_key = std::string("\"") + field + "\"";
    auto fp = body.find(fld_key, ob);
    if (fp == std::string::npos || fp > cb) return false;
    auto colon = body.find(':', fp);
    if (colon == std::string::npos) return false;
    auto i = colon + 1;
    while (i < body.size() && (body[i]==' '||body[i]=='\t'||body[i]=='\r'||body[i]=='\n'||body[i]=='"')) i++;
    unsigned long long v = 0;
    if (i + 1 < body.size() && body[i] == '0' && (body[i+1] == 'x' || body[i+1] == 'X')) {
        i += 2;
        while (i < body.size()) {
            char c = body[i]; unsigned d;
            if (c >= '0' && c <= '9') d = c - '0';
            else if (c >= 'a' && c <= 'f') d = 10 + (c - 'a');
            else if (c >= 'A' && c <= 'F') d = 10 + (c - 'A');
            else break;
            v = v * 16 + d; i++;
        }
    } else {
        while (i < body.size() && body[i] >= '0' && body[i] <= '9') {
            v = v * 10 + (body[i] - '0'); i++;
        }
    }
    *out = v;
    return true;
}

/* Walk KH_MAP, write any matches into g_off. Returns success count. */
static int kh_apply(const std::string& body)
{
    int n = 0;
    for (const auto& m : KH_MAP) {
        unsigned long long v = 0;
        if (!kh_lookup(body, m.cls, m.field, &v)) continue;
        auto it = g_off.find(m.snake);
        if (it == g_off.end()) continue;
        *it->second = (std::uintptr_t)v;
        n++;
    }
    return n;
}

static bool pull(bool /*say*/)
{
    /* 1. Try awaky's feed first. If the GitHub Pages site ever comes back,
     *    it wins because it ships flat snake_case keys matching 1:1.       */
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

    /* 2. Load the shipped cache FIRST so every snake_case key has a sane
     *    starting value, then overlay kittyhook on top for anything they
     *    cover. Cache wins for keys kittyhook doesn't ship.                 */
    std::string cached;
    std::string cache_at;
    bool cache_ok = read_file(g_file, cached) &&
                    field(cached, SNG_OBF("dumped_at"), cache_at) &&
                    apply(cached);
    if (cache_ok) g_at = cache_at;

    /* 3. Pull kittyhook, flatten into g_off. Overrides stale cache values
     *    for the ~30 hot-path keys in KH_MAP. Silent on fetch failure.    */
    std::string kh = http_get_plain(L"offsets.oshe.win", L"/games/robrun/offsets.json");
    int kh_n = kh.empty() ? 0 : kh_apply(kh);

    /* Breadcrumb so we can see whether the live source worked. Written
     * directly to %LOCALAPPDATA%\RobRun\run\status.log (boot_crumb is
     * static in main.cpp and not exported). */
    {
        wchar_t appdata[MAX_PATH]; appdata[0] = 0;
        DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", appdata, MAX_PATH);
        if (n > 0 && n < MAX_PATH) {
            std::wstring p = appdata; p += L"\\RobRun\\run\\status.log";
            HANDLE h = CreateFileW(p.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ|FILE_SHARE_WRITE,
                                   nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (h != INVALID_HANDLE_VALUE) {
                SYSTEMTIME t; GetLocalTime(&t);
                char line[160];
                int ln = _snprintf_s(line, sizeof line, _TRUNCATE,
                    "[%02d:%02d:%02d.%03d] offsets: cache=%d kittyhook=%d keys=%d\r\n",
                    t.wHour, t.wMinute, t.wSecond, t.wMilliseconds,
                    cache_ok ? 1 : 0, kh.empty() ? 0 : 1, kh_n);
                if (ln > 0) { DWORD w = 0; WriteFile(h, line, (DWORD)ln, &w, nullptr); }
                CloseHandle(h);
            }
        }
    }

    return cache_ok || kh_n > 0 || !g_at.empty();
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
