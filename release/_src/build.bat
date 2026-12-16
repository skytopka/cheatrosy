@echo off
rem Build PLAY.exe from loader.cpp. Needs MSVC (cl.exe) in PATH.
setlocal
cd /d "%~dp0"

where cl >nul 2>nul
if not errorlevel 1 goto havecl
set VSWHERE=C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe
if exist "%VSWHERE%" goto gotvswhere
set VSWHERE=C:\Program Files\Microsoft Visual Studio\Installer\vswhere.exe
if exist "%VSWHERE%" goto gotvswhere
echo [!] vswhere not found
exit /b 1
:gotvswhere
set VSPATH=
for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -nologo -latest -prerelease -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set VSPATH=%%i
if "%VSPATH%"=="" (
    echo [!] MSVC not found
    exit /b 1
)
call "%VSPATH%\VC\Auxiliary\Build\vcvars64.bat" >nul

:havecl
cl /nologo /EHsc /O2 /W3 /MT /std:c++17 /DUNICODE /D_UNICODE ^
   loader.cpp ^
   /link /SUBSYSTEM:CONSOLE ^
   advapi32.lib shell32.lib user32.lib ^
   /OUT:..\PLAY.exe
if errorlevel 1 ( echo [!] build failed & exit /b 1 )

del *.obj 2>nul
echo.
echo [ok] built ..\PLAY.exe
exit /b 0
