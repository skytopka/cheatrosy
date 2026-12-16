@echo off
setlocal enabledelayedexpansion
cd /d "%~dp0"

set "ROOT=%~dp0"
rem sng: UI port ? swapped from ArcRaidersCheat/third_party/imgui (1.91.9b) to
rem verg's in-tree vendor copy (1.93 WIP) so his gui/ modules compile.
set "IMGUI=%ROOT%src\verg\vendor\imgui"
set "IMGUI_PARENT=%ROOT%src\verg\vendor"
set "SRCDIR=%ROOT%src"
set "RRDIR=%ROOT%src\rrtool"
if not exist "%IMGUI%\imgui.cpp" (
    echo [!] imgui not found at %IMGUI%
    exit /b 1
)

where cl >nul 2>nul
if not errorlevel 1 goto havecl
set "VSWHERE=C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "%VSWHERE%" goto gotvswhere
set "VSWHERE=C:\Program Files\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "%VSWHERE%" goto gotvswhere
echo [!] vswhere not found
exit /b 1
:gotvswhere
set "VSPATH="
for /f "usebackq tokens=*" %%i in (`^"!VSWHERE!^" -nologo -latest -prerelease -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath 2^>nul`) do set "VSPATH=%%i"
if not defined VSPATH (echo [!] MSVC not found & exit /b 1)
call "%VSPATH%\VC\Auxiliary\Build\vcvars64.bat" >nul

:havecl
if not exist build mkdir build

rem Regenerate verg.rsp so new verg sources get picked up.
where py >nul 2>nul
if not errorlevel 1 (
    py "%ROOT%gen_verg_rsp.py" >nul 2>nul
) else (
    python "%ROOT%gen_verg_rsp.py" >nul 2>nul
)

pushd build

rem C++ sources (overlay + bridge + Neverlose menu)
set "VMPDIR=%ROOT%third_party\vmprotect"
rem SNG_VMP=1: lightest VMProtect mode ? aim.cpp uses BeginMutation (code
rem   mutation only, no Virtualization). Mutation does not trip 24H2's CFG
rem   like full Virtualization did, so the overlay stays stable AND ships
rem   with aim.cpp hot-path scrambled against trivial IDA reads.
set CXXFLAGS=/nologo /std:c++17 /EHsc /O2 /W3 /MT /DUNICODE /D_UNICODE /DSNG_VMP=1 ^
 /I "%SRCDIR%" /I "%SRCDIR%\verg" /I "%RRDIR%" /I "%IMGUI_PARENT%" /I "%IMGUI%" /I "%IMGUI%\backends" /I "%VMPDIR%"

set CPPSRC="%SRCDIR%\main.cpp" "%SRCDIR%\overlay.cpp" "%SRCDIR%\esp.cpp" ^
 "%SRCDIR%\sng_gui.cpp" "%SRCDIR%\sng_skins_ui.cpp" "%SRCDIR%\config.cpp" "%SRCDIR%\theme.cpp" ^
 "%SRCDIR%\sng_bridge.cpp" "%SRCDIR%\sng_session.cpp" "%SRCDIR%\verg_bridge.cpp" "%SRCDIR%\sng_snap_adapter.cpp" ^
 "%SRCDIR%\image.cpp" ^
 "%SRCDIR%\verg\offsets_load.cpp" ^
 "%IMGUI%\imgui.cpp" "%IMGUI%\imgui_draw.cpp" "%IMGUI%\imgui_tables.cpp" ^
 "%IMGUI%\imgui_widgets.cpp" ^
 "%IMGUI%\backends\imgui_impl_dx11.cpp" "%IMGUI%\backends\imgui_impl_win32.cpp"

rem C sources from the RRTool port. MSVC compiles .c as C automatically.
set CSRC="%RRDIR%\rr_mem.c" "%RRDIR%\rr_chain.c" "%RRDIR%\rr_game.c" "%RRDIR%\rr_aim.c" ^
 "%RRDIR%\rr_classscan.c" "%RRDIR%\rr_nodescan.c" "%RRDIR%\rr_spawn.c" ^
 "%RRDIR%\rr_find.c" "%RRDIR%\rr_unity.c" "%RRDIR%\rr_skin_dict.c" ^
 "%RRDIR%\rr_los.c" "%RRDIR%\rr_los_capture.c" "%RRDIR%\rr_los_geom.c" "%RRDIR%\rr_los_runtime.c" ^
 "%SRCDIR%\rrtool_bushes.c" "%SRCDIR%\weapon_table.c" "%SRCDIR%\rrtool_fast_loot.c" "%SRCDIR%\rrtool_fast_loot_v2.c" "%SRCDIR%\rrtool_antiflash.c" "%SRCDIR%\rrtool_crosshair.c"

set LIBS=user32.lib gdi32.lib shell32.lib ole32.lib advapi32.lib ^
 d3d11.lib dxgi.lib d3dcompiler.lib dwmapi.lib psapi.lib winmm.lib ^
 winhttp.lib crypt32.lib cabinet.lib windowscodecs.lib ^
 "%VMPDIR%\VMProtectSDK64.lib"

rem Compile embedded resources (original verg 3D preview model, textures & fonts)
rc /nologo /I "%SRCDIR%\verg" /fo embed.res "%SRCDIR%\verg\embed.rc"
if %ERRORLEVEL% neq 0 (echo [!] rc failed & popd & exit /b 1)

rem Pull verg sources via response file (verg_drv_shim.cpp removed ? native egor transport now).
cl %CXXFLAGS% %CPPSRC% %CSRC% @"%ROOT%verg.rsp" /link /SUBSYSTEM:WINDOWS /OUT:UpdateHelper.exe embed.res %LIBS%
set RC=%ERRORLEVEL%
popd
if %RC% neq 0 (echo [!] build failed & exit /b %RC%)

rem Stage VMProtect SDK dll next to the exe (needed when SNG_VMP=1 even with
rem the lightest BeginMutation marker ? SDK calls still resolve against it).
if exist "%VMPDIR%\VMProtectSDK64.dll" copy /y "%VMPDIR%\VMProtectSDK64.dll" "build\" >nul

rem Sync fonts next to the exe. The theme loader expects "assets\..." relative
rem to the working directory; CWD when launched from play.bat is build\.
if exist "%ROOT%assets" (
    if not exist "build\assets" mkdir "build\assets"
    xcopy /y /q /s "%ROOT%assets\*" "build\assets\" >nul
)

echo.
echo [ok] built build\UpdateHelper.exe
exit /b 0
