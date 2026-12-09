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
if not defined VS_INSTALLATION (
  echo magichat: Visual Studio C++ build tools are not installed. 1>&2
  exit /b 1
)

call "%VS_INSTALLATION%\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1

:compile
set "OUTPUT_DIR=%~dp0..\bin"
if not exist "%OUTPUT_DIR%" mkdir "%OUTPUT_DIR%"
cl.exe /nologo /std:c++20 /O2 /EHsc /utf-8 /MT /W4 /WX /DUNICODE /D_UNICODE /I"%~dp0..\..\common\include" /Fo:"%OUTPUT_DIR%\\" /Fe:"%OUTPUT_DIR%\native-worker.exe" "%~dp0index.cpp" "%~dp0workerConnection.cpp" "%~dp0nativeWorkerService.cpp" "%~dp0desktopOverlay\desktopOverlayService.cpp" "%~dp0desktopOverlay\input.cpp" "%~dp0desktopOverlay\llHookInputCapture.cpp" "%~dp0desktopOverlay\rawInputCapture.cpp" "%~dp0desktopOverlay\surface.cpp" "%~dp0desktopOverlay\render.cpp" "%~dp0desktopOverlay\mouseTraceDrawer.cpp" /link /INCREMENTAL:NO user32.lib gdi32.lib gdiplus.lib
if errorlevel 1 exit /b 1
del /q "%OUTPUT_DIR%\index.obj" "%OUTPUT_DIR%\workerConnection.obj" "%OUTPUT_DIR%\nativeWorkerService.obj" "%OUTPUT_DIR%\desktopOverlayService.obj" "%OUTPUT_DIR%\input.obj" "%OUTPUT_DIR%\llHookInputCapture.obj" "%OUTPUT_DIR%\rawInputCapture.obj" "%OUTPUT_DIR%\surface.obj" "%OUTPUT_DIR%\render.obj" "%OUTPUT_DIR%\mouseTraceDrawer.obj" 2>nul
echo Built %OUTPUT_DIR%\native-worker.exe
exit /b 0