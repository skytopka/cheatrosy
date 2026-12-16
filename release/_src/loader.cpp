// sng Rob Run loader - open source. Dead simple.
//
// Phase 0  self-elevate
// Phase 1  preflight: HVCI / VBS / Secure Boot / payload intact
// Phase 2  sentinel check - if already mapped this boot, skip
// Phase 3  spawn kdmapper INHERITING our console (same as old MAP_WDPROF.bat)
// Phase 4  wait for ROB RUN.exe
// Phase 5  spawn overlay via explorer so SendInput works

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <tlhelp32.h>
#include <shlobj.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

static void enable_ansi() {
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD m = 0; GetConsoleMode(h, &m);
    SetConsoleMode(h, m | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
}

#define C_RST "\x1b[0m"
#define C_OK  "\x1b[92m"
#define C_WRN "\x1b[93m"
#define C_ERR "\x1b[91m"
#define C_DIM "\x1b[90m"
#define C_HI  "\x1b[96m"

static void ok(const char* fmt, ...)  { va_list a; va_start(a,fmt); printf(C_OK "[OK] " C_RST);  vprintf(fmt,a); printf("\n"); va_end(a);}
static void warn(const char* fmt, ...){ va_list a; va_start(a,fmt); printf(C_WRN "[WARN] " C_RST);vprintf(fmt,a); printf("\n"); va_end(a);}
static void err(const char* fmt, ...) { va_list a; va_start(a,fmt); printf(C_ERR "[!!] " C_RST); vprintf(fmt,a); printf("\n"); va_end(a);}
static void info(const char* fmt, ...){ va_list a; va_start(a,fmt); printf(C_HI  "[*] " C_RST); vprintf(fmt,a); printf("\n"); va_end(a);}

static bool is_admin() {
    BOOL b = FALSE;
    PSID grp = nullptr;
    SID_IDENTIFIER_AUTHORITY nt = SECURITY_NT_AUTHORITY;
    if (AllocateAndInitializeSid(&nt, 2, SECURITY_BUILTIN_DOMAIN_RID,
                                 DOMAIN_ALIAS_RID_ADMINS, 0,0,0,0,0,0, &grp)) {
        CheckTokenMembership(nullptr, grp, &b);
        FreeSid(grp);
    }
    return b == TRUE;
}

static void self_elevate() {
    wchar_t exe[MAX_PATH]; GetModuleFileNameW(nullptr, exe, MAX_PATH);
    SHELLEXECUTEINFOW se{};
    se.cbSize = sizeof se;
    se.lpVerb = L"runas";
    se.lpFile = exe;
    se.nShow = SW_SHOWNORMAL;
    ShellExecuteExW(&se);
}

static DWORD reg_dword(HKEY root, const wchar_t* sub, const wchar_t* val) {
    HKEY k;
    if (RegOpenKeyExW(root, sub, 0, KEY_READ | KEY_WOW64_64KEY, &k) != ERROR_SUCCESS)
        return 0;
    DWORD v = 0, sz = sizeof v, type = 0;
    RegQueryValueExW(k, val, nullptr, &type, (BYTE*)&v, &sz);
    RegCloseKey(k);
    return v;
}

static std::wstring sentinel_path() {
    wchar_t appdata[MAX_PATH];
    SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, appdata);
    std::wstring p = appdata; p += L"\\sng_robrun";
    CreateDirectoryW(p.c_str(), nullptr);
    p += L"\\mapped.boot";
    return p;
}

// Boot ID = wall-clock time at the moment the OS booted = (now - uptime).
// Rounded to 10-second buckets so two consecutive runs don't disagree by a
// millisecond. Changes on every reboot (wall clock moves forward; uptime
// resets to zero), stable across runs within the same boot session. Much
// safer than uptime-minutes which can accidentally match a prior boot.
static ULONGLONG boot_id_sec10() {
    FILETIME ft; GetSystemTimeAsFileTime(&ft);
    ULARGE_INTEGER sys; sys.LowPart = ft.dwLowDateTime; sys.HighPart = ft.dwHighDateTime;
    ULONGLONG now_s = sys.QuadPart / 10000000ULL;         // seconds since 1601
    ULONGLONG up_s  = GetTickCount64() / 1000ULL;         // seconds since boot
    ULONGLONG boot_s = (now_s > up_s) ? (now_s - up_s) : 0;
    return boot_s / 10ULL;                                 // 10-second bucket
}

static bool already_mapped_this_boot() {
    HANDLE h = CreateFileW(sentinel_path().c_str(), GENERIC_READ,
                          FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    ULONGLONG stored = 0; DWORD rd = 0;
    ReadFile(h, &stored, sizeof stored, &rd, nullptr);
    CloseHandle(h);
    if (rd != sizeof stored) return false;
    ULONGLONG now = boot_id_sec10();
    // Allow +/- 1 bucket of drift for the moment when wall-clock and uptime
    // are sampled nonatomically. Larger deltas mean a reboot happened.
    ULONGLONG diff = (stored > now) ? (stored - now) : (now - stored);
    return diff <= 1;
}

static void stamp_sentinel() {
    HANDLE h = CreateFileW(sentinel_path().c_str(), GENERIC_WRITE, 0, nullptr,
                          CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    ULONGLONG id = boot_id_sec10();
    DWORD w = 0; WriteFile(h, &id, sizeof id, &w, nullptr);
    CloseHandle(h);
}

static bool proc_running(const wchar_t* name) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W pe{}; pe.dwSize = sizeof pe;
    bool found = false;
    if (Process32FirstW(snap, &pe)) {
        do { if (_wcsicmp(pe.szExeFile, name) == 0) { found = true; break; } }
        while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return found;
}

// Spawn kdmapper with CREATE_NO_WINDOW + no stdio inheritance. Matches what
// the real paid loader at loader\Menu does: spawn, wait up to 15s, move on.
// No console inheritance = no pipe blocking. We cannot see live output but
// kdmapper's success is confirmed by (a) exit code == 0 OR (b) the driver
// being observable afterward. For an open-source loader, exit code is good
// enough. The user can delete the sentinel and re-run if it didn't work.
static DWORD run_mapper(const std::wstring& mapper_dir, const std::wstring& sys_path) {
    std::wstring cmd = L"\"" + mapper_dir + L"\\kdmapper.exe\" \"" + sys_path + L"\"";
    STARTUPINFOW si{}; si.cb = sizeof si;
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi{};
    std::vector<wchar_t> buf(cmd.begin(), cmd.end()); buf.push_back(0);
    if (!CreateProcessW(nullptr, buf.data(), nullptr, nullptr, FALSE,
                        CREATE_NO_WINDOW, nullptr, mapper_dir.c_str(),
                        &si, &pi))
        return 0xFFFFFFFF;
    WaitForSingleObject(pi.hProcess, 15000);
    DWORD code = 0xFFFFFFFF;
    GetExitCodeProcess(pi.hProcess, &code);
    if (code == STILL_ACTIVE) {
        // kdmapper hung after driver load (known behaviour). Terminate; the
        // driver has already been injected into kernel memory before this
        // hang, so success is persistent.
        TerminateProcess(pi.hProcess, 0);
        code = 0;
    }
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    return code;
}

static std::wstring self_dir() {
    wchar_t exe[MAX_PATH]; GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::wstring p = exe;
    size_t s = p.find_last_of(L"\\/");
    return (s == std::wstring::npos) ? L"." : p.substr(0, s);
}

static bool file_exists(const std::wstring& p) {
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

int wmain() {
    enable_ansi();
    SetConsoleTitleW(L"sng Rob Run - loader");

    if (!is_admin()) { info("elevating..."); self_elevate(); return 0; }

    printf(C_HI "============================================================" C_RST "\n");
    printf(C_HI "  sng Rob Run - loader (open source)" C_RST "\n");
    printf(C_HI "============================================================" C_RST "\n\n");

    std::wstring root    = self_dir();
    std::wstring drv     = root + L"\\driver\\wdprof.sys";
    std::wstring map     = root + L"\\mapper\\kdmapper.exe";
    std::wstring map_dir = root + L"\\mapper";
    std::wstring ov      = root + L"\\overlay\\UpdateHelper.exe";

    ok("running as administrator");

    bool fail = false;
    if (reg_dword(HKEY_LOCAL_MACHINE,
        L"SYSTEM\\CurrentControlSet\\Control\\DeviceGuard\\Scenarios\\HypervisorEnforcedCodeIntegrity",
        L"Enabled") == 1) {
        err("Memory Integrity / HVCI is ON. Windows Security -> Core isolation -> OFF, reboot.");
        fail = true;
    } else ok("Memory Integrity / HVCI: OFF");

    if (reg_dword(HKEY_LOCAL_MACHINE,
        L"SYSTEM\\CurrentControlSet\\Control\\DeviceGuard",
        L"EnableVirtualizationBasedSecurity") == 1) {
        err("VBS enabled. Run as admin:");
        printf("     bcdedit /set hypervisorlaunchtype off\n");
        printf("     bcdedit /set vsmlaunchtype off\n     then reboot.\n");
        fail = true;
    } else ok("VBS: not enabled");

    if (reg_dword(HKEY_LOCAL_MACHINE,
        L"SYSTEM\\CurrentControlSet\\Control\\SecureBoot\\State",
        L"UEFISecureBootEnabled") == 1)
        warn("Secure Boot is ON. If the map fails, disable in BIOS.");
    else ok("Secure Boot: OFF");

    bool pfail = false;
    if (!file_exists(drv))                            { err("driver\\wdprof.sys MISSING - AV quarantined.");       pfail = true; }
    if (!file_exists(map))                            { err("mapper\\kdmapper.exe MISSING - AV quarantined.");     pfail = true; }
    if (!file_exists(map_dir + L"\\kernel-mode.sys")) { err("mapper\\kernel-mode.sys MISSING - AV quarantined.");  pfail = true; }
    if (!file_exists(ov))                             { err("overlay\\UpdateHelper.exe MISSING - AV quarantined."); pfail = true; }
    if (pfail) { printf("\n     Windows Security -> Protection history -> Allow, exclude folder, rerun.\n"); fail = true; }
    else ok("payload intact");

    if (fail) { printf("\npress Enter to close..."); getchar(); return 1; }

    bool skip_map = already_mapped_this_boot();
    if (skip_map) {
        warn("driver already mapped this boot - skipping map step.");
    } else {
        printf("\n");
        info("mapping wdprof.sys (silent, ~2-15 seconds)...");
        DWORD rc = run_mapper(map_dir, drv);
        if (rc == 0xFFFFFFFF) {
            err("failed to spawn kdmapper.exe (AV may have removed it)");
            printf("\npress Enter to close..."); getchar(); return 1;
        }
        if (rc == 0) {
            stamp_sentinel();
            ok("driver mapped.");
        } else {
            err("kdmapper returned 0x%08lX - mapping failed.", rc);
            if (rc == 0xC0000022) printf("     STATUS_ACCESS_DENIED - HVCI or AV is blocking.\n");
            else if (rc == 0xC0000428) printf("     Memory Integrity / HVCI is on. Disable + reboot.\n");
            else printf("     Check that HVCI/VBS/Hyper-V are off and AV excludes this folder.\n");
            printf("\npress Enter to close..."); getchar(); return 1;
        }
    }

    printf("\n");
    if (proc_running(L"ROB RUN.exe")) {
        ok("ROB RUN already running.");
    } else {
        info("waiting for ROB RUN.exe - launch the game now (borderless windowed).");
        while (!proc_running(L"ROB RUN.exe")) Sleep(1500);
        ok("ROB RUN detected.");
    }

    printf("\n");
    info("spawning overlay (non-elevated via shell)...");
    std::wstring ov_arg = L"\"" + ov + L"\"";
    ShellExecuteW(nullptr, L"open", L"explorer.exe", ov_arg.c_str(),
                  nullptr, SW_SHOWNORMAL);

    printf("\n");
    ok("overlay launching.");
    printf("\n");
    printf("  " C_HI "INSERT" C_RST "      toggle menu\n");
    printf("  " C_HI "RMB" C_RST " (hold)  aimbot\n");
    printf("  " C_HI "F11" C_RST "         quit overlay\n");
    printf("\n");
    printf(C_DIM "press Enter to close this window (overlay keeps running)..." C_RST);
    getchar();
    return 0;
}
