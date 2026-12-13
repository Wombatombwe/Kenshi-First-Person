@echo off
setlocal
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "VSROOT="
if exist "%VSWHERE%" (
  "%VSWHERE%" -all -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath > "%TEMP%\kfpc_vsroots.txt"
  for /f "usebackq delims=" %%i in ("%TEMP%\kfpc_vsroots.txt") do if exist "%%i\VC\Auxiliary\Build\vcvarsall.bat" set "VSROOT=%%i"
  del "%TEMP%\kfpc_vsroots.txt"
)
if not defined VSROOT (
  echo Visual Studio C++ x64 build tools were not found.
  echo Install the Visual Studio component: Desktop development with C++.
  exit /b 1
)
set "VCVARS=%VSROOT%\VC\Auxiliary\Build\vcvars64.bat"
set "VCVARSALL=%VSROOT%\VC\Auxiliary\Build\vcvarsall.bat"
if not exist "%VCVARS%" (
  echo Visual Studio x64 environment script is missing: %VCVARS%
  exit /b 1
)
if not exist "%VCVARSALL%" (
  echo Visual Studio installation is incomplete. Missing: %VCVARSALL%
  exit /b 1
)
call "%VCVARS%"
if errorlevel 1 exit /b 1
where cl.exe >nul 2>nul
if errorlevel 1 (
  echo MSVC compiler cl.exe is not available after environment setup.
  exit /b 1
)
set "ROOT=%~dp0"
set "SRC=%ROOT%src"
set "OUT=%ROOT%build"
if not exist "%OUT%" mkdir "%OUT%"

cl /nologo /O2 /MT /EHsc /std:c++17 /utf-8 /W4 /DNDEBUG /DUNICODE /D_UNICODE ^
  /Fe:"%OUT%\KFPC_x64.dll" /Fo"%OUT%\\" /LD ^
  "%SRC%\plugin.cpp" "%SRC%\paths.cpp" "%SRC%\log.cpp" "%SRC%\config.cpp" "%SRC%\version.cpp" ^
  "%SRC%\integration.cpp" "%SRC%\camera.cpp" ^
  /link /DLL /DEF:"%SRC%\KFPC.def" bcrypt.lib user32.lib

if errorlevel 1 exit /b 1
echo Built %OUT%\KFPC_x64.dll
exit /b 0
