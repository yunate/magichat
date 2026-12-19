Var magicHatRoot
Var versionDirectory

!macro customHeader
  ShowUninstDetails show
!macroend

!macro customUnInstall
  SetShellVarContext current
  StrCpy $magicHatRoot "$LOCALAPPDATA\MagicHat"

  # 调用 --pre-uninstall
  DetailPrint "Running --pre-uninstall..."
  FileOpen $R3 "$magicHatRoot\active-version" r
  ${If} ${Errors}
    DetailPrint "Cannot read the active version. Continuing with cleanup."
  ${Else}
    FileRead $R3 $R4
    FileClose $R3
    ${If} ${Errors}
    ${OrIf} $R4 == ""
      DetailPrint "Cannot resolve the active version. Continuing with cleanup."
    ${Else}
      StrCpy $versionDirectory "$magicHatRoot\version\$R4"
      !insertmacro runInstaller "--pre-uninstall" "$versionDirectory" ""
    ${EndIf}
  ${EndIf}

  # 执行 runCleanup
  DetailPrint "Stopping main process and service..."
  ClearErrors
  !insertmacro runCleanup

  # 移除一些文件
  DetailPrint "Removing MagicHat version files..."
  DeleteRegValue HKCU "Software\Microsoft\Windows\CurrentVersion\Run" "MagicHat"
  DeleteRegValue HKCU "Software\Microsoft\Windows\CurrentVersion\Explorer\StartupApproved\Run" "MagicHat"
  SetOutPath "$TEMP"
  RMDir /r /REBOOTOK "$magicHatRoot\tmp"
  RMDir /r /REBOOTOK "$magicHatRoot\version"
  Delete /REBOOTOK "$magicHatRoot\active-version"
  RMDir /REBOOTOK "$magicHatRoot"
  SetRebootFlag false
  SetShellVarContext all
!macroend