@echo off
rem build.bat       -> build\MenuSongs.asi (32-bit)
rem build.bat test  -> also builds and runs build\test.exe (offline checks, see tests\test.cpp)
rem Needs Visual Studio 2022 or its Build Tools with the C++ x86 tools.
setlocal
cd /d "%~dp0"
call :vcvars || exit /b 1
if not exist build mkdir build
cl.exe /nologo /LD /O2 /EHsc /MT /W3 /std:c++17 /D_CRT_SECURE_NO_WARNINGS /Fobuild\ /Fe:build\MenuSongs.dll ^
  src\MenuSongs.cpp /link /MACHINE:X86 || exit /b 1
copy /y build\MenuSongs.dll build\MenuSongs.asi >nul
echo built build\MenuSongs.asi
if /i not "%~1"=="test" exit /b 0
cl.exe /nologo /O2 /EHsc /MT /W3 /std:c++17 /D_CRT_SECURE_NO_WARNINGS /Fobuild\ /Fe:build\test.exe tests\test.cpp ^
  /link /MACHINE:X86 || exit /b 1
for %%m in (default comment order unknown retry nobank) do (build\test.exe build\MenuSongs.dll %%m || exit /b 1)
exit /b 0

:vcvars
where cl.exe >nul 2>nul && exit /b 0
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "VSDIR="
if exist "%VSWHERE%" for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSDIR=%%i"
if not defined VSDIR for %%p in ("%ProgramFiles%" "%ProgramFiles(x86)%") do for %%e in (Enterprise Professional Community BuildTools) do (
  if not defined VSDIR if exist "%%~p\Microsoft Visual Studio\2022\%%e\VC\Auxiliary\Build\vcvarsall.bat" set "VSDIR=%%~p\Microsoft Visual Studio\2022\%%e"
)
if not defined VSDIR (
  echo Visual Studio C++ build tools not found.
  exit /b 1
)
call "%VSDIR%\VC\Auxiliary\Build\vcvarsall.bat" x86 >nul
exit /b 0
