@echo off
setlocal

where cl.exe >nul 2>nul
if not errorlevel 1 goto compile

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" (
  echo magichat: MSVC was not found. Install Visual Studio C++ build tools. 1>&2
  exit /b 1
)
set "VS_INSTALLATION="
for /f "usebackq tokens=*" %%I in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS_INSTALLATION=%%I"
if not defined VS_INSTALLATION exit /b 1
call "%VS_INSTALLATION%\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1

:compile
set "OUTPUT_DIR=%~dp0..\bin"
if not exist "%OUTPUT_DIR%" mkdir "%OUTPUT_DIR%"
cl.exe /nologo /std:c++20 /O2 /EHsc /utf-8 /MT /W4 /WX /DUNICODE /D_UNICODE /I"%~dp0..\..\common\include" /Fo:"%OUTPUT_DIR%\windows-service.obj" /Fe:"%OUTPUT_DIR%\windows-service.exe" "%~dp0index.cpp" /link /INCREMENTAL:NO advapi32.lib userenv.lib
if errorlevel 1 exit /b 1
del /q "%OUTPUT_DIR%\windows-service.obj" 2>nul
exit /b 0