!ifndef MAGICHAT_INSTALLER_COMMANDS_NSH
!define MAGICHAT_INSTALLER_COMMANDS_NSH

!macro runCleanup
  DetailPrint "Stopping MagicHat and removing its service"
  InitPluginsDir
  File /oname=$PLUGINSDIR\cleanup.ps1 "${PROJECT_DIR}\scripts\cleanup.ps1"
  nsExec::ExecToLog `"$WINDIR\Sysnative\WindowsPowerShell\v1.0\powershell.exe" -NoLogo -NoProfile -NonInteractive -ExecutionPolicy Bypass -File "$PLUGINSDIR\cleanup.ps1"`
  Pop $R3
  ${If} $R3 != 0
    Abort "MagicHat cleanup failed ($R3)."
  ${EndIf}
!macroend

!macro runInstaller OPERATION DIRECTORY ARGUMENTS
  DetailPrint "Running MagicHat ${OPERATION}"
  System::Call 'kernel32::SetEnvironmentVariableW(w "ELECTRON_RUN_AS_NODE", p 0) i .R3'
  System::Call 'kernel32::SetEnvironmentVariableW(w "NODE_OPTIONS", p 0) i .R4'
  ${If} $R3 == 0
  ${OrIf} $R4 == 0
    StrCpy $R3 "failed to configure the Electron environment"
  ${Else}
    nsExec::ExecToLog `"${DIRECTORY}\MagicHat.exe" --installer ${OPERATION} ${ARGUMENTS}`
    Pop $R3
  ${EndIf}
  ${If} $R3 != 0
    !if "${OPERATION}" == "--pre-uninstall"
      DetailPrint "MagicHat pre-uninstall failed ($R3). Continuing with cleanup."
    !else
      Abort "MagicHat post-install failed ($R3)."
    !endif
  ${EndIf}
!macroend

!endif
