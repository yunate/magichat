@echo off
setlocal
set "GIT_TERMINAL_PROMPT=0"
if exist "%~dp0dd\.git" (
  git -C "%~dp0dd" diff --quiet HEAD --
  if errorlevel 1 (
    echo magichat: Cannot sync dd. Check the submodule for local changes. 1>&2
    exit /b 1
  )
)
git -C "%~dp0..\.." submodule update --init --remote --checkout -- native-tools/vendor/dd
if errorlevel 1 exit /b 1
git -C "%~dp0dd" log -1 --format="[native] dd %%h"
exit /b %errorlevel%