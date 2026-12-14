@echo off
setlocal

call "%~dp0..\..\common\prepare-ddbase.bat"
if errorlevel 1 exit /b 1

set "SOURCE=%~dp0index.cpp"
set "OUTPUT_DIR=%~dp0..\bin"
if not exist "%OUTPUT_DIR%" mkdir "%OUTPUT_DIR%"
set "OBJECT=%OUTPUT_DIR%\js-launcher.obj"
set "EXECUTABLE=%OUTPUT_DIR%\js-launcher.exe"

cl.exe /nologo /std:c++20 /O2 /EHsc /utf-8 /MT /W4 /WX /DUNICODE /D_UNICODE /I"%~dp0..\..\common\include" /I"%MAGICHAT_DD_INCLUDE_DIR%" /Fo:"%OBJECT%" /Fe:"%EXECUTABLE%" "%SOURCE%" /link /INCREMENTAL:NO "%MAGICHAT_DDBASE_LIB%" shell32.lib advapi32.lib
if errorlevel 1 exit /b 1

del /q "%OBJECT%" 2>nul
echo Built %EXECUTABLE%
exit /b 0