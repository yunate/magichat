!include "${PROJECT_DIR}\build\generated-version.nsh"
!include "${PROJECT_DIR}\build\installerCommands.nsh"

Var magicHatRoot
Var versionDirectory

!ifndef BUILD_UNINSTALLER
  Var magicHatFailureTitle
  Var magicHatFailureSubtitle
!endif

!macro customHeader
  ShowInstDetails show
  ShowUninstDetails show

  !ifndef BUILD_UNINSTALLER
    Function magicHatInstallPageLeave
      IfAbort 0 magicHatInstallPageLeaveDone
      ${If} $LANGUAGE == ${LANG_SIMPCHINESE}
        StrCpy $magicHatFailureTitle "安装失败"
        StrCpy $magicHatFailureSubtitle "安装未完成. 请查看下方错误详情."
      ${Else}
        StrCpy $magicHatFailureTitle "Installation failed"
        StrCpy $magicHatFailureSubtitle "Setup did not complete. Review the error details below."
      ${EndIf}
      SetDetailsView show
      ShowWindow $mui.InstFilesPage.ProgressBar ${SW_HIDE}
      GetDlgItem $R0 $HWNDPARENT 2
      SendMessage $R0 ${WM_SETTEXT} 0 "STR:$(^CloseBtn)"
      magicHatInstallPageLeaveDone:
    FunctionEnd
  !endif
!macroend

!macro customInit
  ${If} $perMachineInstallationFolder != ""
    StrCpy $INSTDIR $perMachineInstallationFolder
  ${EndIf}
!macroend

!macro customCheckAppRunning
  # cleanup must run after pre-uninstall, not during electron-builder's early checks.
!macroend

!macro extractAndMoveFiles
  # 设置释放文件路径到对应 version 下
  RMDir /r "$versionDirectory"
  IfFileExists "$versionDirectory\." 0 +2
    Abort "Failed to remove the previous version installation."
  Push $INSTDIR
  StrCpy $INSTDIR "$versionDirectory"
  SetOutPath "$INSTDIR"
  !insertmacro extractEmbeddedAppPackage
  Pop $INSTDIR

  # 释放 `auncher.exe` 和 `卸载文件` 到安装目录下
  SetOutPath "$INSTDIR"
  File "/oname=${UNINSTALL_FILENAME}" "${UNINSTALLER_OUT_FILE}"
  File /oname=launcher.exe "${PROJECT_DIR}\native-tools\launcher\bin\launcher.exe"

  # 重置文件权限
  SetOutPath "$TEMP"
  nsExec::ExecToLog `"$SYSDIR\icacls.exe" "$versionDirectory" /reset /T /Q`
  Pop $R3
  ${If} $R3 != 0
    Abort "Failed to reset MagicHat file permissions."
  ${EndIf}

  # 移动 theme 文件
  SetShellVarContext current
  SetOutPath "$APPDATA\magichat\data\themes"
  File /r /x "dark" /x "mainTheme.css" /x "theme.ts" "${PROJECT_DIR}\client\src\windows\main\themes\*.*"
!macroend

!macro installMagicHat
  # 设置一些变量
  SetShellVarContext current
  StrCpy $magicHatRoot "$LOCALAPPDATA\MagicHat"
  StrCpy $versionDirectory "$magicHatRoot\version\${MAGICHAT_VERSION}"
  StrCpy $appExe "$INSTDIR\launcher.exe"
  StrCpy $launchLink "$appExe"

  # runCleanup 来停止主程序和卸载服务等等
  DetailPrint "stop main process and service..."
  !insertmacro runCleanup

  # 释放文件
  DetailPrint "extracting files..."
  !insertmacro extractAndMoveFiles

  # 写入安装目录和快捷方式信息, 注册 Windows 已安装应用条目及卸载命令
  DetailPrint "Writing registry info..."
  SetShellVarContext all
  !insertmacro setLinkVars
  !insertmacro registryAddInstallInfo

  # 创建快捷方式
  DetailPrint "Writing shortcuts..."
  Var /GLOBAL keepShortcuts
  StrCpy $keepShortcuts "false"
  SetOutPath "$INSTDIR"
  !insertmacro addStartMenuLink $keepShortcuts
  !insertmacro addDesktopLink $keepShortcuts

  # 调用 --post-install
  DetailPrint "Running --post-install..."
  !insertmacro runInstaller "--post-install" "$versionDirectory" "--write-version"
  SetShellVarContext all

  ${If} ${isForceRun}
  ${AndIf} ${Silent}
    HideWindow
    !insertmacro StartApp
  ${EndIf}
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
  SetOutPath "$TEMP"
  RMDir /r /REBOOTOK "$magicHatRoot\tmp"
  RMDir /r /REBOOTOK "$magicHatRoot\version"
  Delete /REBOOTOK "$magicHatRoot\active-version"
  RMDir /REBOOTOK "$magicHatRoot"
  SetRebootFlag false
  SetShellVarContext all
!macroend
