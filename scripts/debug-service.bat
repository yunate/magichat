@echo off
setlocal DisableDelayedExpansion
if "%~1"=="stop" goto stop_service
if "%~1"=="prepare" goto prepare_service
exit /b 1

:stop_service
"%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe" -NoLogo -NoProfile -NonInteractive -ExecutionPolicy Bypass -Command ^
    "$ErrorActionPreference = 'Stop';" ^
    "$service = Get-Service | Where-Object { $_.Name -eq 'magichat-debug' };" ^
    "if ($null -eq $service -or $service.Status -eq 'Stopped') { exit 0 };" ^
    "if ($service.Status -eq 'StartPending') { $service.WaitForStatus([System.ServiceProcess.ServiceControllerStatus]::Running, [TimeSpan]::FromSeconds(30)) };" ^
    "if ($service.Status -ne 'StopPending') { $service.Stop() };" ^
    "$service.WaitForStatus([System.ServiceProcess.ServiceControllerStatus]::Stopped, [TimeSpan]::FromSeconds(30));" ^
    "Write-Output '[start] Debug service stopped.'"
exit /b %ERRORLEVEL%

:prepare_service
for %%I in ("%~dp0..") do set "ROOT=%%~fI"
set "ELECTRON_RUN_AS_NODE="
set "NODE_OPTIONS="
"%ROOT%\node_modules\electron\dist\electron.exe" "%ROOT%" --installer --local-debug "%ROOT%"
endlocal & set "ELECTRON_RUN_AS_NODE=" & set "NODE_OPTIONS=" & exit /b %ERRORLEVEL%