@echo off
setlocal

call "%~dp0..\..\common\prepare-ddbase.bat"
if errorlevel 1 exit /b 1

set "DD_ROOT=%~dp0..\..\vendor\dd"
msbuild.exe "%DD_ROOT%\projects\ddwin\ddwin.vcxproj" /t:Build /p:Configuration=Release /p:Platform=x64 "/p:SolutionDir=%DD_ROOT%/" /m /v:minimal /nologo
if errorlevel 1 exit /b 1

set "OUTPUT_DIR=%~dp0..\bin"
if not exist "%OUTPUT_DIR%" mkdir "%OUTPUT_DIR%"
cl.exe /nologo /std:c++20 /O2 /EHsc /utf-8 /MT /W4 /WX /DUNICODE /D_UNICODE ^
  /I"%~dp0..\..\common\include" /external:I"%MAGICHAT_DD_INCLUDE_DIR%" /external:W0 ^
  /Fo:"%OUTPUT_DIR%\\" /Fe:"%OUTPUT_DIR%\native-worker.exe" ^
  "%~dp0index.cpp" "%~dp0app.cpp" "%~dp0messageWindow.cpp" "%~dp0nativeWorkerService.cpp" ^
  "%~dp0..\..\common\src\pipeSocket.cpp" ^
  "%~dp0desktopOverlay\desktopOverlayService.cpp" ^
  "%~dp0desktopOverlay\mouseTraceDrawer\mouseTrailConfig.cpp" ^
  "%~dp0desktopOverlay\boardDrawer\boardConfig.cpp" ^
  "%~dp0desktopOverlay\boardDrawer\boardWindow.cpp" "%~dp0desktopOverlay\mouseTraceDrawer\mouseTraceWindow.cpp" ^
  "%~dp0desktopOverlay\graphics\llHookInputCapture.cpp" "%~dp0desktopOverlay\graphics\surface.cpp" ^
  "%~dp0desktopOverlay\graphics\render.cpp" ^
  "%~dp0desktopOverlay\mouseTraceDrawer\mouseTraceRender.cpp" "%~dp0desktopOverlay\mouseTraceDrawer\mouseTraceDrawer.cpp" "%~dp0desktopOverlay\boardDrawer\boardRender.cpp" ^
  "%~dp0desktopOverlay\boardDrawer\editableDrawer.cpp" ^
  "%~dp0desktopOverlay\boardDrawer\rectEditControl.cpp" ^
  "%~dp0desktopOverlay\boardDrawer\penDrawer.cpp" "%~dp0desktopOverlay\boardDrawer\rectangleDrawer.cpp" ^
  "%~dp0desktopOverlay\boardDrawer\arrowDrawer.cpp" ^
  "%~dp0desktopOverlay\boardDrawer\numberDrawer.cpp" ^
  "%~dp0desktopOverlay\boardDrawer\textEditDrawer.cpp" "%~dp0desktopOverlay\boardDrawer\textEditor.cpp" comctl32.lib ^
  /link /INCREMENTAL:NO "%DD_ROOT%\bin\Release_x64\ddwin.lib" "%MAGICHAT_DDBASE_LIB%" user32.lib gdi32.lib gdiplus.lib advapi32.lib shell32.lib
if errorlevel 1 exit /b 1
for %%F in (index app messageWindow pipeSocket nativeWorkerService desktopOverlayService mouseTrailConfig boardConfig boardWindow mouseTraceWindow llHookInputCapture surface render mouseTraceRender mouseTraceDrawer boardRender editableDrawer rectEditControl penDrawer rectangleDrawer arrowDrawer numberDrawer textEditDrawer textEditor) do del /q "%OUTPUT_DIR%\%%F.obj" 2>nul
echo Built %OUTPUT_DIR%\native-worker.exe
exit /b 0