@echo off
setlocal

call "%~dp0..\..\common\prepare-ddbase.bat"
if errorlevel 1 exit /b 1

set "OUTPUT_DIR=%~dp0..\bin"
if not exist "%OUTPUT_DIR%" mkdir "%OUTPUT_DIR%"
cl.exe /nologo /std:c++20 /O2 /EHsc /utf-8 /MT /W4 /WX /DUNICODE /D_UNICODE /I"%~dp0..\..\common\include" /I"%MAGICHAT_DD_INCLUDE_DIR%" /Fo:"%OUTPUT_DIR%\windows-service.obj" /Fe:"%OUTPUT_DIR%\windows-service.exe" "%~dp0index.cpp" /link /INCREMENTAL:NO "%MAGICHAT_DDBASE_LIB%" advapi32.lib userenv.lib
if errorlevel 1 exit /b 1
del /q "%OUTPUT_DIR%\windows-service.obj" 2>nul
exit /b 0