@echo off
setlocal

call "%~dp0..\..\common\prepare-ddbase.bat"
if errorlevel 1 exit /b 1

set "OUTPUT_DIR=%~dp0..\bin"
if not exist "%OUTPUT_DIR%" mkdir "%OUTPUT_DIR%"
cl.exe /nologo /std:c++20 /O2 /EHsc /utf-8 /MT /W4 /WX /DUNICODE /D_UNICODE /I"%~dp0..\..\common\include" /I"%MAGICHAT_DD_INCLUDE_DIR%" /Fo:"%OUTPUT_DIR%\\" /Fe:"%OUTPUT_DIR%\native-worker.exe" "%~dp0index.cpp" "%~dp0workerConnection.cpp" "%~dp0nativeWorkerService.cpp" "%~dp0desktopOverlay\desktopOverlayService.cpp" "%~dp0desktopOverlay\llHookInputCapture.cpp" "%~dp0desktopOverlay\surface.cpp" "%~dp0desktopOverlay\render.cpp" "%~dp0desktopOverlay\mouseTraceDrawer.cpp" /link /INCREMENTAL:NO "%MAGICHAT_DDBASE_LIB%" user32.lib gdi32.lib gdiplus.lib
if errorlevel 1 exit /b 1
del /q "%OUTPUT_DIR%\index.obj" "%OUTPUT_DIR%\workerConnection.obj" "%OUTPUT_DIR%\nativeWorkerService.obj" "%OUTPUT_DIR%\desktopOverlayService.obj" "%OUTPUT_DIR%\llHookInputCapture.obj" "%OUTPUT_DIR%\surface.obj" "%OUTPUT_DIR%\render.obj" "%OUTPUT_DIR%\mouseTraceDrawer.obj" 2>nul
echo Built %OUTPUT_DIR%\native-worker.exe
exit /b 0