@echo off
if /i "%VSCMD_ARG_TGT_ARCH%"=="x64" exit /b 0

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" (
  echo magichat: MSVC was not found. Install Visual Studio C++ build tools. 1>&2
  exit /b 1
)

set "VS_INSTALLATION="
for /f "usebackq tokens=*" %%I in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS_INSTALLATION=%%I"
if not defined VS_INSTALLATION (
  echo magichat: Visual Studio C++ build tools are not installed. 1>&2
  exit /b 1
)

call "%VS_INSTALLATION%\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
exit /b 0