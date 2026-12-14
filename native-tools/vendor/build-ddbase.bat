@echo off
setlocal

if not "%MAGICHAT_DD_SYNCED%"=="1" (
  call "%~dp0update-dd.bat"
  if errorlevel 1 exit /b 1
)

if not exist "%~dp0dd\projects\ddbase\ddbase.vcxproj" (
  echo magichat: dd sources are missing. Run git submodule update --init --recursive. 1>&2
  exit /b 1
)

call "%~dp0..\common\setup-msvc.bat"
if errorlevel 1 exit /b 1

msbuild.exe "%~dp0dd\projects\ddbase\ddbase.vcxproj" /t:Build /p:Configuration=Release /p:Platform=x64 "/p:SolutionDir=%~dp0dd/" /m /v:minimal /nologo
if errorlevel 1 exit /b 1
exit /b 0