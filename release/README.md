# sng Rob Run — open source

External overlay for ROB RUN. Full binaries + full source.

## Use

1. **Turn OFF and reboot:** Windows Security → Device security → Core isolation → Memory integrity. Disable Hyper-V and VBS too (admin cmd: `bcdedit /set hypervisorlaunchtype off`, then reboot).
2. Add this folder to your AV exclusions (Defender eats `.sys` and `kdmapper.exe`).
3. Double-click **`PLAY.exe`**. Self-elevates via UAC, runs preflight, maps the driver, waits for the game, spawns the overlay non-elevated.
4. When it says *waiting for ROB RUN.exe*, launch the game in borderless windowed.
5. Overlay attaches.

| Key | Action |
|---|---|
| `INSERT` | toggle menu |
| `RMB` (hold) | aimbot |
| `F11` | quit overlay |

## Layout

```
PLAY.exe                         loader (self-elevates)
overlay/UpdateHelper.exe         overlay
overlay/VMProtectSDK64.dll
overlay/offsets-cache.json       IL2CPP offsets - NEEDED for ESP/aim
overlay/assets/                  fonts, icons, pngs
driver/wdprof.sys                BYOVD driver image
mapper/kdmapper.exe              + kernel-mode.sys + egor.sys (same bytes)
_src/loader.cpp                  PLAY.exe source
_src/build.bat                   PLAY.exe build (needs MSVC)
_src/overlay-src/                full overlay source — all cpp/h files
_src/overlay-src/build.bat       overlay build (needs MSVC)
```

## Offsets

Offsets come from two sources, merged on startup and refreshed every 20 s:

1. **Live** — `https://offsets.oshe.win/games/robrun/offsets.json` (kittyhook.vip). Keeps the ~30 hot-path offsets fresh through game patches. No key required.
2. **Fallback** — `overlay/offsets-cache.json` (shipped in this release, dumped 2026-11-20). Covers the ~330 keys the live source doesn't yet ship. If AV deletes this file, the ~300 non-mapped keys stall out and part of the ESP/aim surface goes quiet.

On every launch the overlay writes a line to `%LOCALAPPDATA%\RobRun\run\status.log` that looks like `offsets: cache=1 kittyhook=1 keys=31`. If `keys=0`, your firewall is blocking kittyhook. If `cache=0`, AV ate the cache file.

If a future game patch breaks something not covered by kittyhook's 31 live keys, re-dump `overlay/offsets-cache.json` yourself and swap the file. The source for the fetcher is in `_src/overlay-src/src/verg/offsets_load.cpp` — grow the `KH_MAP` table to cover more keys.

## Skin changer

Status line will say `Applied <id>` on success, `Waiting for match/customize context (<id>)` while the game loads, or `Apply failed (<id>)` when the ID isn't in the catalog. Waiting is normal — click apply in menu once, then enter a match.

**Warning:** older builds of the skin path tripped EAC `E-0904`. Use on an alt first.

## Rebuilding from source

Needs Visual Studio 2022 or newer with the C++ Desktop workload.

**Overlay:**
```
cd _src\overlay-src
build.bat
```
Produces `_src\overlay-src\build\UpdateHelper.exe`.

**Loader:**
```
cd _src
build.bat
```
Produces `..\PLAY.exe`.

## BSOD recovery

`SYSTEM_THREAD_EXCEPTION_NOT_HANDLED` tied to `wdprof.sys` = mapped the driver twice in one boot. Reboot, delete `%LOCALAPPDATA%\sng_robrun\mapped.boot` if stale, re-run `PLAY.exe`. The loader's sentinel catches this before mapping; old batch versions did not.

## Disclaimers

Running kernel drivers with Memory Integrity off is risky — don't do this on a machine with your bank saved in the browser. Separate box or dual boot.

No key system. No HWID lock. No updates planned.
