/* rr_mem.c — driver transport + target-module lookup.
 *
 * sng (2026-11-21): egor-style transport. UpdateHelper hosts a `.rdata2` PE
 * section containing a DrvComm handshake struct; the mapped driver
 * (wdprof.sys) finds us by scanning for that section + our PID, then services
 * ops via status-code RPC + a 1024-span bulk scatter buffer.
 *
 * This file keeps its historic C API (rr_read, rr_write, rr_module, rr_attach,
 * rr_drv_open, rr_u*, rr_peb, rr_image_base, rr_scan, rr_modules, rr_u64 etc.)
 * so our 17 downstream .c files don't change. All transport runs through the
 * C bridge `verg/driver_bridge.cpp` which fronts verg's C++ driver_* modules.
 *
 * Legacy IOCTL path (rrdrv.sys) available behind `USE_LEGACY_RRDRV` for one
 * release of rollback. */

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winternl.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "rr_mem.h"
#include "shared/drv_channel_section.h"

/* Phase 2 stealth default: no named proof-of-life event probes. Rebuild both
   driver and overlay with /DSNG_BIND_DIAG=1 to re-enable the stage ladder. */
#ifndef SNG_BIND_DIAG
#define SNG_BIND_DIAG 0
#endif

/* ===== Cross-language bridge into verg's C++ driver modules. ===== */
extern void               sng_comm_init(void);
extern int                sng_drv_connect(unsigned ms);
extern void               sng_drv_disconnect(void);
extern int                sng_drv_set_target(unsigned long pid);
extern unsigned long long sng_drv_get_base(void);
extern unsigned long long sng_drv_get_peb(void);
extern int                sng_drv_read (unsigned long long addr, void* dst, unsigned long long n);
extern int                sng_drv_write(unsigned long long addr, const void* src, unsigned long long n);
extern int                sng_drv_alloc(unsigned long long* out, unsigned long long n);
extern int                sng_drv_up(void);
extern int                sng_drv_hide_self(int hide);
extern int                sng_drv_query_region(unsigned long long addr, void* out);
extern unsigned long long sng_comm_addr(void);

/* sng: diagnostic logging via main.cpp's status.log writer. */
extern void boot_crumb_c(const char* msg);
#define boot_crumb boot_crumb_c

/* ===== State ===== */
static uint64_t g_peb       = 0;
static uint64_t g_game_base = 0;
static int      g_bound     = 0;    /* 1 = comm_init+connect+set_target+get_base all done */
static uint32_t g_bound_pid = 0;    /* target PID the channel is currently pointed at  */
static __declspec(thread) int g_ok = 0;

uint32_t g_rr_pid = 0;

static volatile long g_calls = 0;
static volatile long g_bytes = 0;

long rr_stat_calls(void) { return g_calls; }
long rr_stat_bytes(void) { return g_bytes; }
void rr_stat_reset(void) { g_calls = 0; g_bytes = 0; }

/* ===== Blind-bind diagnostics =====
 *
 * The driver publishes five named events so the next status.log tells us
 * exactly which stage is broken without a kernel debugger:
 *
 *   entry   - driver EntryPoint ran after mapping
 *   thread  - driver's ipc_loop system thread started
 *   scan    - at least one process-scan pass entered grab_cheat()
 *   match   - a process with .rdata2 whose +16 == its own PID was found
 *   bulk    - Connect() mapped the 1 MB bulk scatter buffer
 *
 * The events are created by the driver under \BaseNamedObjects with a NULL
 * DACL; `Global\` is the user-mode spelling of that directory.
 */

#if SNG_BIND_DIAG
static int wdp_event_state(const char* name)
{
    HANDLE h = OpenEventA(SYNCHRONIZE, FALSE, name);
    if (!h)
        return 0;
    DWORD w = WaitForSingleObject(h, 0);
    CloseHandle(h);
    return (w == WAIT_OBJECT_0) ? 1 : 0;
}

static int diag_event_mask(void)
{
    int m = 0;
    if (wdp_event_state("Global\\wdprof_entry_alive"))  m |= 1;
    if (wdp_event_state("Global\\wdprof_thread_alive")) m |= 2;
    if (wdp_event_state("Global\\wdprof_scan_tick"))    m |= 4;
    if (wdp_event_state("Global\\wdprof_target_match")) m |= 8;
    if (wdp_event_state("Global\\wdprof_bulk_ready"))   m |= 16;
    return m;
}

static void diag_events_line_mask(const char* tag, int m)
{
    char buf[224];
    _snprintf_s(buf, sizeof buf, _TRUNCATE,
        "drv: events[%s] entry=%d thread=%d scan=%d match=%d bulk=%d",
        tag, (m & 1) ? 1 : 0, (m & 2) ? 1 : 0, (m & 4) ? 1 : 0,
        (m & 8) ? 1 : 0, (m & 16) ? 1 : 0);
    boot_crumb(buf);
}

static void diag_events_line(const char* tag)
{
    diag_events_line_mask(tag, diag_event_mask());
}
#endif /* SNG_BIND_DIAG */

static void diag_section_line(void)
{
    HMODULE mod = GetModuleHandleW(NULL);
    char buf[240];
    if (!mod) {
        boot_crumb("drv: section: GetModuleHandle(NULL) returned 0");
        return;
    }
    {
        unsigned char* base = (unsigned char*)mod;
        IMAGE_DOS_HEADER* dos = (IMAGE_DOS_HEADER*)base;
        IMAGE_NT_HEADERS* nt;
        IMAGE_SECTION_HEADER* sec;
        WORD i;
        if (dos->e_magic != IMAGE_DOS_SIGNATURE) {
            boot_crumb("drv: section: bad MZ in own image");
            return;
        }
        nt = (IMAGE_NT_HEADERS*)(base + dos->e_lfanew);
        if (nt->Signature != IMAGE_NT_SIGNATURE) {
            boot_crumb("drv: section: bad PE signature in own image");
            return;
        }
        sec = IMAGE_FIRST_SECTION(nt);
        for (i = 0; i < nt->FileHeader.NumberOfSections; i++) {
            if (memcmp(sec[i].Name, DRV_CHANNEL_SECTION_NAME, 8) == 0) {
                unsigned long long va = (unsigned long long)(uintptr_t)(base + sec[i].VirtualAddress);
                unsigned long chars = sec[i].Characteristics;
                _snprintf_s(buf, sizeof buf, _TRUNCATE,
                    "drv: image=%p .rdata2 rva=0x%lX va=0x%llX vsize=0x%lX chars=0x%08lX writable=%d",
                    (void*)base, (unsigned long)sec[i].VirtualAddress, va,
                    (unsigned long)sec[i].Misc.VirtualSize, chars,
                    (chars & IMAGE_SCN_MEM_WRITE) ? 1 : 0);
                boot_crumb(buf);
                return;
            }
        }
    }
    boot_crumb("drv: image has NO .rdata2 section — linker dropped/merged it");
}

static void diag_readback_line(unsigned long long gc_addr)
{
    volatile unsigned long long* p = (volatile unsigned long long*)(uintptr_t)gc_addr;
    unsigned long long raw_status = p[0];
    unsigned long long raw_slot = p[1];
    unsigned long raw_pid = *(volatile unsigned long*)(uintptr_t)(gc_addr + 16);
    unsigned long raw_key = *(volatile unsigned long*)(uintptr_t)(gc_addr + 20);
    unsigned long our_pid = (unsigned long)GetCurrentProcessId();
    char buf[240];
    _snprintf_s(buf, sizeof buf, _TRUNCATE,
        "drv: section readback pid=%lu expect=%lu pid_ok=%d status=0x%llX slot=0x%llX key_set=%d",
        raw_pid, our_pid, (raw_pid == our_pid) ? 1 : 0, raw_status, raw_slot,
        raw_key ? 1 : 0);
    boot_crumb(buf);
}

/* Never log the key value, only whether pad0 was populated. */
static void diag_key_line(void)
{
    unsigned long long addr = sng_comm_addr();
    unsigned long key = *(volatile unsigned long*)(uintptr_t)(addr + 20);
    boot_crumb(key ? "drv: session key published (pad0 nonzero)"
                   : "drv: session key MISSING (pad0=0)");
}

/* ===== Lifecycle ===== */

int rr_drv_open(void) {
    if (g_bound) {
        if (g_bound_pid == g_rr_pid) {
            extern int sng_drv_stuck(void);
            if (!sng_drv_stuck())
                return 1;
            /* The driver channel timed out and never returned to idle.
               Tear the session down and re-init below so operations can
               resume without restarting the overlay. */
            boot_crumb("drv: channel stuck, re-opening");
            rr_drv_close();
        } else {
            /* A different game process is attached. Re-target the driver; with
               VEIL on, the driver reconnects on its held EPROCESS reference
               instead of rescanning the (now hidden) process list. */
            boot_crumb("drv: target changed, re-opening channel");
            rr_drv_close();
        }
    }

    /* One-shot per stage so retries don't spam. Reset on close. */
    static int s_logged_init = 0, s_logged_conn_fail = 0, s_logged_target_fail = 0, s_logged_base_fail = 0;

    sng_comm_init();
    if (!s_logged_init) {
        s_logged_init = 1;
        extern unsigned long       sng_comm_client_pid(void);
        extern unsigned long long  sng_comm_status_ptr(void);
        extern unsigned long long  sng_comm_bulk_ptr(void);
        extern unsigned long       sng_comm_bulk_size(void);
        char buf[512];
        unsigned long long gc_addr = sng_comm_addr();
        unsigned long cpid_in_section = *(unsigned long*)(uintptr_t)(gc_addr + 16);
        _snprintf_s(buf, sizeof buf, _TRUNCATE,
            "drv: comm_init done — our_pid=%lu g_comm@0x%llX section_pid_slot=%lu status_ptr=0x%llX bulk_ptr=0x%llX bulk_size=%lu",
            (unsigned long)GetCurrentProcessId(),
            gc_addr,
            cpid_in_section,
            sng_comm_status_ptr(),
            sng_comm_bulk_ptr(),
            sng_comm_bulk_size());
        boot_crumb(buf);
        diag_section_line();
        diag_readback_line(gc_addr);
#if SNG_BIND_DIAG
        diag_events_line("pre-connect");
#endif
    }

    if (!sng_drv_connect(5000)) {
#if SNG_BIND_DIAG
        /* Log the ladder whenever it advances (e.g. the driver was mapped
           after the overlay started). Repeating the same five zeros every
           5.5 s would just fill status.log. */
        static int s_last_ladder = -1;
        int m = diag_event_mask();
        if (m != s_last_ladder) {
            s_last_ladder = m;
            diag_events_line_mask("timeout", m);
        }
#endif
        if (!s_logged_conn_fail) {
            s_logged_conn_fail = 1;
            boot_crumb("drv: connect TIMED OUT after 5s — no .rdata2 + pid match");
        }
        return 0;
    }
    /* Reset timeout log so a later disconnect+reconnect can report again. */
    s_logged_conn_fail = 0;
#if SNG_BIND_DIAG
    diag_events_line("online");
#endif
    diag_key_line();
    boot_crumb("drv: driver status=0 (ONLINE)");

    if (!g_rr_pid) return 0;

    if (!sng_drv_set_target(g_rr_pid)) {
        if (!s_logged_target_fail) {
            s_logged_target_fail = 1;
            char buf[128];
            _snprintf_s(buf, sizeof buf, _TRUNCATE,
                "drv: set_target(pid=%lu) FAILED", (unsigned long)g_rr_pid);
            boot_crumb(buf);
        }
        return 0;
    }

    g_game_base = sng_drv_get_base();
    if (!g_game_base) {
        if (!s_logged_base_fail) {
            s_logged_base_fail = 1;
            boot_crumb("drv: get_base returned 0 — target_process unresolved in driver");
        }
        return 0;
    }

    g_peb = sng_drv_get_peb();
    g_bound = 1;
    g_bound_pid = g_rr_pid;

    /* Phase 2 VEIL is DISABLED for stability. Unlinking our EPROCESS from
       ActiveProcessLinks is a DKOM operation; a corrupted/raced list or a
       stale EPROCESS reference bugchecks the whole machine (0xA
       IRQL_NOT_LESS_OR_EQUAL in ntoskrnl). Do not call op 10 by default. */
    boot_crumb("drv: VEIL disabled for kernel stability");
    return 1;
}

void rr_drv_close(void) {
    if (g_bound) {
        sng_drv_disconnect();
    }
    /* No VEIL restore: re-linking into ActiveProcessLinks whose neighbours
       may have exited is a use-after-free risk. The process stays hidden
       until it exits; the kernel handles a self-looped exit entry. */
    g_peb = 0;
    g_game_base = 0;
    g_bound = 0;
    g_bound_pid = 0;
    g_ok = 0;
}

int rr_drv_live(void)  { return g_ok; }
int rr_drv_ready(void) { return (sng_drv_up() && g_bound) ? 1 : 0; }

/* Phase 2 op 10 is disabled for kernel stability (VEIL/DKOM can bugcheck
 * ntoskrnl). Keep the API returning 0 so callers degrade gracefully. */
int rr_drv_hide_process(uint32_t pid, int hide) {
    (void)pid; (void)hide;
    return 0;
}

/* Phase 2 op 12. `list_regions` cannot discover a single heap without this:
   the old rrdrv exposed WM_IO_REGION, and the egor stub made regions=0. */
int rr_query_region(uint64_t addr, RR_REGION* out) {
    if (!g_bound || !out || !addr) {
        if (out) memset(out, 0, sizeof(*out));
        return 0;
    }
    memset(out, 0, sizeof(*out));
    return sng_drv_query_region(addr, out) ? 1 : 0;
}

/* Thread-context read not supported. */
long rr_drv_get_context(uint32_t thread_id, RR_THREAD_CTX* out) {
    (void)thread_id;
    if (out) memset(out, 0, sizeof(*out));
    return -1;
}

/* Remote alloc goes through egor op 9. */
int rr_drv_alloc_remote(uint32_t pid, size_t size, uint32_t protect, uint64_t* out) {
    (void)pid; (void)protect;
    if (out) *out = 0;
    if (!g_bound || !size || size > 0x2000000u || !out) return 0;
    unsigned long long a = 0;
    if (!sng_drv_alloc(&a, (unsigned long long)size)) return 0;
    *out = a;
    return 1;
}

/* ===== Batch — satisfies the API, routes to scatter ===== */
long g_batch_status = 0, g_batch_info = 0, g_batch_expected = 0;
static SRWLOCK g_batch_lock = SRWLOCK_INIT;

/* sng: scatter bridge from driver_bridge.cpp. */
struct sng_span { unsigned long long address; unsigned size; unsigned offset; };
extern int sng_drv_read_scatter(const struct sng_span* sp, unsigned long n,
                                void* out, unsigned long out_size);

static int rr_read_batch_locked(RR_RD_REQ* items, int n) {
    if (!items || n <= 0) return 0;

    static int s_logged_once = 0;

    unsigned total = 0;
    for (int i = 0; i < n; i++) total += items[i].size;
    if (n <= 1024 && total > 0 && total <= 0x100000u) {
        static struct sng_span spans[1024];
        static unsigned char   staging[0x100000];
        unsigned off = 0;
        for (int i = 0; i < n; i++) {
            spans[i].address = items[i].addr;
            spans[i].size    = items[i].size;
            spans[i].offset  = off;
            off += items[i].size;
        }
        /* Failed spans leave their destination untouched in both the bulk and
         * op-8 paths. Clear the staging buffer first so callers see zero, not
         * data from the previous batch. */
        memset(staging, 0, total);
        if (sng_drv_read_scatter(spans, (unsigned long)n, staging, (unsigned long)total)) {
            int ok = 0;
            for (int i = 0; i < n; i++) {
                memcpy(items[i].dst, staging + spans[i].offset, items[i].size);
                ok++;
            }
            if (!s_logged_once) {
                s_logged_once = 1;
                char b[128];
                _snprintf_s(b, sizeof b, _TRUNCATE,
                    "batch: scatter path ok (n=%d total=%u)", n, total);
                boot_crumb(b);
            }
            return ok;
        } else if (!s_logged_once) {
            s_logged_once = 1;
            char b[128];
            _snprintf_s(b, sizeof b, _TRUNCATE,
                "batch: scatter FAILED (n=%d total=%u) — falling back serial", n, total);
            boot_crumb(b);
        }
    } else if (!s_logged_once) {
        s_logged_once = 1;
        char b[128];
        _snprintf_s(b, sizeof b, _TRUNCATE,
            "batch: scatter SKIPPED (n=%d total=%u > caps) — serial", n, total);
        boot_crumb(b);
    }

    int ok = 0;
    for (int i = 0; i < n; i++) {
        if (sng_drv_read(items[i].addr, items[i].dst, items[i].size)) ok++;
    }
    return ok > 0 ? ok : -1;
}

/* The reader and the skin worker both call batch reads. rr_read_batch_locked
 * uses one static span/staging buffer, so serialize the whole operation. The
 * driver itself is already serialized; this only protects the UM staging. */
int rr_read_batch(RR_RD_REQ* items, int n) {
    AcquireSRWLockExclusive(&g_batch_lock);
    int r = rr_read_batch_locked(items, n);
    ReleaseSRWLockExclusive(&g_batch_lock);
    return r;
}

/* ===== Read / Write ===== */

int rr_read(uint64_t addr, void* out, size_t n) {
    if (!g_bound || !out || n == 0) return 0;
    g_calls++;
    g_bytes += (long)n;
    if (sng_drv_read(addr, out, (unsigned long long)n)) { g_ok = 1; return 1; }
    return 0;
}

int rr_write(uint64_t addr, const void* in, size_t n) {
    if (!g_bound || !in || n == 0) return 0;
    g_calls++;
    g_bytes += (long)n;
    return sng_drv_write(addr, in, (unsigned long long)n) ? 1 : 0;
}

int rr_ok(void) { return g_ok; }

uint64_t rr_u64(uint64_t a) { uint64_t v = 0; g_ok = 0; rr_read(a, &v, 8); return v; }
uint32_t rr_u32(uint64_t a) { uint32_t v = 0; g_ok = 0; rr_read(a, &v, 4); return v; }
int32_t  rr_i32(uint64_t a) { int32_t  v = 0; g_ok = 0; rr_read(a, &v, 4); return v; }
float    rr_f32(uint64_t a) { float    v = 0; g_ok = 0; rr_read(a, &v, 4); return v; }

/* ===== Process attach ===== */

typedef struct _RR_PE32 { DWORD dwSize, cntUsage, th32ProcessID; ULONG_PTR th32DefaultHeapID;
    DWORD th32ModuleID, cntThreads, th32ParentProcessID; LONG pcPriClassBase; DWORD dwFlags;
    CHAR szExeFile[MAX_PATH]; } RR_PE32;

int rr_process_visible(uint32_t pid) {
    if (!pid) return 0;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return -1;
    RR_PE32 e;
    e.dwSize = sizeof(e);
    typedef BOOL (WINAPI* F)(HANDLE, RR_PE32*);
    F first = (F)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "Process32First");
    F next  = (F)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "Process32Next");
    int found = 0;
    if (first && first(snap, &e)) {
        do {
            if (e.th32ProcessID == pid) { found = 1; break; }
        } while (next && next(snap, &e));
    }
    CloseHandle(snap);
    return found;
}

static uint32_t g_forced_pid = 0;
void rr_force_pid(uint32_t pid) { g_forced_pid = pid; }

int rr_attach(const char* exe_name) {
    if (g_forced_pid) { g_rr_pid = g_forced_pid; return 1; }
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    RR_PE32 e;
    e.dwSize = sizeof(e);
    typedef BOOL (WINAPI* F)(HANDLE, RR_PE32*);
    F first = (F)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "Process32First");
    F next  = (F)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "Process32Next");
    int found = 0;
    if (first && first(snap, &e)) {
        do {
            if (!_stricmp(e.szExeFile, exe_name)) { g_rr_pid = e.th32ProcessID; found = 1; break; }
        } while (next && next(snap, &e));
    }
    CloseHandle(snap);
    return found;
}

uint64_t rr_image_base(void) {
    if (g_game_base) return g_game_base;
    g_game_base = sng_drv_get_base();
    return g_game_base;
}

uint64_t rr_peb(void) {
    if (g_peb) return g_peb;
    g_peb = sng_drv_get_peb();
    return g_peb;
}

/* ===== Module lookup via target PEB->Ldr ===== */

/* x64 PEB/LDR offsets:
 *   PEB +0x18: Ldr
 *   LDR +0x10: InLoadOrderModuleList head
 *   Entry +0x00: Flink; +0x30: DllBase; +0x40: SizeOfImage
 *   Entry +0x58: BaseDllName (counted UNICODE_STRING). */
#define PL(v) ((v) >= 0x10000ULL && (v) < 0x00007FFFFFFFFFFFULL)

int rr_module(const char* name, uint64_t* base, uint32_t* size) {
    *base = 0;
    if (size) *size = 0;

    /* Fast path: GameAssembly.dll == target image section base. */
    if (!_stricmp(name, "GameAssembly.dll")) {
        uint64_t b = rr_image_base();
        if (!b) return 0;
        *base = b;
        if (size) *size = 0;   /* unknown here, callers that need size walk the LDR */
        return 1;
    }

    uint64_t peb = rr_peb();
    if (!peb) return 0;

    uint64_t ldr = rr_u64(peb + 0x18);
    if (!PL(ldr)) return 0;
    uint64_t head = ldr + 0x10;
    uint64_t cur  = rr_u64(head);
    if (!PL(cur)) return 0;

    wchar_t want[64];
    MultiByteToWideChar(CP_ACP, 0, name, -1, want, 64);

    for (int i = 0; i < 512; i++) {
        if (cur == head || !PL(cur)) break;

        USHORT blen = (USHORT)rr_u32(cur + 0x58);
        uint64_t bbuf = rr_u64(cur + 0x60);
        if (blen > 0 && blen < 512 && PL(bbuf)) {
            wchar_t got[256];
            size_t chars = blen / 2;
            if (chars > 255) chars = 255;
            if (rr_read(bbuf, got, chars * 2)) {
                got[chars] = 0;
                if (_wcsicmp(got, want) == 0) {
                    *base = rr_u64(cur + 0x30);
                    if (size) *size = rr_u32(cur + 0x40);
                    return PL(*base) ? 1 : 0;
                }
            }
        }
        cur = rr_u64(cur);
    }
    return 0;
}

int rr_modules(char* names, uint64_t* bases, uint32_t* sizes, int max) {
    if (!names || !bases || max <= 0) return 0;
    uint64_t peb = rr_peb();
    if (!peb) return 0;
    uint64_t ldr = rr_u64(peb + 0x18);
    if (!PL(ldr)) return 0;
    uint64_t head = ldr + 0x10;
    uint64_t cur = rr_u64(head);
    if (!PL(cur)) return 0;

    int n = 0;
    for (int i = 0; i < 512 && n < max; i++) {
        if (cur == head || !PL(cur)) break;
        USHORT blen = (USHORT)rr_u32(cur + 0x58);
        uint64_t bbuf = rr_u64(cur + 0x60);
        char* slot = names + (size_t)n * 64;
        slot[0] = 0;
        if (blen > 0 && blen < 512 && PL(bbuf)) {
            wchar_t got[256];
            size_t chars = blen / 2;
            if (chars > 255) chars = 255;
            if (rr_read(bbuf, got, chars * 2)) {
                got[chars] = 0;
                WideCharToMultiByte(CP_ACP, 0, got, -1, slot, 64, NULL, NULL);
            }
        }
        bases[n] = rr_u64(cur + 0x30);
        if (sizes) sizes[n] = rr_u32(cur + 0x40);
        if (slot[0]) n++;
        cur = rr_u64(cur);
    }
    return n;
}

/* ===== Pattern scan ===== */

int rr_scan(uint64_t start, uint64_t size, const uint8_t* pat, const char* mask,
            uint64_t* hits, int max_hits) {
    if (!size || !pat || !mask) return 0;
    size_t plen = strlen(mask);
    if (!plen || plen > 128 || size < plen) return 0;

    enum { CHUNK = 0x8000 };   /* 32 KB chunks */
    static uint8_t buf[CHUNK + 128];
    int found = 0;

    for (uint64_t off = 0; off + plen <= size; off += CHUNK) {
        size_t want = (size_t)((size - off) < CHUNK ? (size - off) : CHUNK);
        size_t read_n = want + plen - 1;
        if (read_n > sizeof(buf)) read_n = sizeof(buf);
        if (!rr_read(start + off, buf, read_n)) continue;

        for (size_t i = 0; i + plen <= read_n; i++) {
            size_t k = 0;
            for (; k < plen; k++) {
                if (mask[k] == 'x' && buf[i + k] != pat[k]) break;
            }
            if (k == plen) {
                if (found < max_hits) hits[found] = start + off + i;
                found++;
                if (found >= max_hits) return found;
            }
        }
    }
    return found;
}
