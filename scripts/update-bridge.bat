@echo off
setlocal
if "%MAGICHAT_BRIDGE_SYNCED%"=="1" exit /b 0
set "GIT_TERMINAL_PROMPT=0"
if exist "%~dp0..\vendor\ddts-ws-bridge\.git" (
  git -C "%~dp0..\vendor\ddts-ws-bridge" diff --quiet HEAD --
  if errorlevel 1 (
    echo magichat: Cannot sync ddts-ws-bridge. Check the submodule for local changes. 1>&2
    exit /b 1
  )
)
git -C "%~dp0.." submodule update --init --remote --checkout -- vendor/ddts-ws-bridge
if errorlevel 1 exit /b 1
git -C "%~dp0..\vendor\ddts-ws-bridge" log -1 --format="[bridge] ddts-ws-bridge %%h"
exit /b %errorlevel%
