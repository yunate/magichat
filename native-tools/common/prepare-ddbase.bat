@echo off
call "%~dp0setup-msvc.bat"
if errorlevel 1 exit /b 1

powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0..\build-all-natives.ps1" -BuildProject ddbase
if errorlevel 1 exit /b 1

set "MAGICHAT_DD_INCLUDE_DIR=%~dp0..\vendor\dd\projects"
set "MAGICHAT_DDBASE_LIB=%~dp0..\vendor\dd\bin\Release_x64\ddbase.lib"
exit /b 0