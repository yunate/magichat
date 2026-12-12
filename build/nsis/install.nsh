Var magicHatRoot
Var versionDirectory
Var magicHatUpdate
Var magicHatFailureTitle
Var magicHatFailureSubtitle

!macro customHeader
  ShowInstDetails show
  RequestExecutionLevel user

  !include "include\installer.nsh"

  Function extractAndMoveFiles
    # 设置释放文件路径到对应 version 下
    RMDir /r "$versionDirectory"
    IfFileExists "$versionDirectory\." 0 +2
      Abort "Failed to remove the previous version installation."
    Push $INSTDIR
    StrCpy $INSTDIR "$versionDirectory"
    SetOutPath "$INSTDIR"
    !insertmacro extractEmbeddedAppPackage
    Pop $INSTDIR

    ${If} $magicHatUpdate == "true"
      SetOutPath "$versionDirectory\installer"
      File /oname=uninstall.exe "${UNINSTALLER_OUT_FILE}"
      File /oname=launcher.exe "${PROJECT_DIR}\native-tools\launcher\bin\launcher.exe"
      !insertmacro writeMoveMap "$versionDirectory\installer\move-map.ini" "installer/launcher.exe" "$INSTDIR\launcher.exe"
      !insertmacro writeMoveMap "$versionDirectory\installer\move-map.ini" "installer/uninstall.exe" "$INSTDIR\${UNINSTALL_FILENAME}"
    ${Else}
      SetOutPath "$INSTDIR"
      File "/oname=${UNINSTALL_FILENAME}" "${UNINSTALLER_OUT_FILE}"
      File /oname=launcher.exe "${PROJECT_DIR}\native-tools\launcher\bin\launcher.exe"
    ${EndIf}

    # 重置文件权限
    SetOutPath "$TEMP"
    nsExec::ExecToLog `"$SYSDIR\icacls.exe" "$versionDirectory" /reset /T /Q`
    Pop $R3
    ${If} $R3 != 0
      Abort "Failed to reset MagicHat file permissions."
    ${EndIf}

    SetOutPath "$versionDirectory\installer\themes"
    File /r /x "dark" /x "mainTheme.css" /x "theme.ts" "${PROJECT_DIR}\client\src\windows\main\themes\*.*"

    !insertmacro writeMoveMap "$versionDirectory\installer\move-map.ini" "installer/themes" "$APPDATA\magichat\data\themes"
  FunctionEnd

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
!macroend

!macro preInit
  StrCpy $magicHatUpdate "false"
  ${GetParameters} $R0
  ClearErrors
  ${GetOptions} $R0 "--update" $R1
  ${IfNot} ${Errors}
    StrCpy $magicHatUpdate "true"
    !insertmacro check64BitAndSetRegView
    ReadRegStr $perMachineInstallationFolder HKLM "${INSTALL_REGISTRY_KEY}" InstallLocation
    ${If} $perMachineInstallationFolder == ""
      Abort "The registered MagicHat installation directory is missing."
    ${EndIf}
    StrCpy $INSTDIR $perMachineInstallationFolder
    ${IfNot} ${FileExists} "$INSTDIR\launcher.exe"
      Abort "The registered MagicHat launcher does not exist."
    ${EndIf}
    Return
  ${EndIf}

  ${IfNot} ${UAC_IsAdmin}
    !insertmacro UAC_RunElevated
    ${If} $0 != 0
      SetErrorLevel $0
    ${Else}
      SetErrorLevel $2
    ${EndIf}
    Quit
  ${EndIf}
!macroend

!macro customInit
  ${If} $perMachineInstallationFolder != ""
    StrCpy $INSTDIR $perMachineInstallationFolder
  ${EndIf}
!macroend

!macro customCheckAppRunning
  # cleanup must run after pre-uninstall, not during electron-builder's early checks.
!macroend

!macro writeMoveMap FILE_PATH SOURCE TARGET
  Push $R3
  ClearErrors
  ${IfNot} ${FileExists} "${FILE_PATH}"
    FileOpen $R3 "${FILE_PATH}" w
    ${If} ${Errors}
      Abort "Failed to create the installation move map."
    ${EndIf}
    FileWriteUTF16LE /BOM $R3 "$\r$\n"
    ${If} ${Errors}
      FileClose $R3
      Abort "Failed to write the installation move map."
    ${EndIf}
    FileClose $R3
    ${If} ${Errors}
      Abort "Failed to close the installation move map."
    ${EndIf}
    WriteINIStr "${FILE_PATH}" "installation" "version" "${MAGICHAT_VERSION}"
    ${If} ${Errors}
      Abort "Failed to write the installation move map."
    ${EndIf}
  ${EndIf}
  WriteINIStr "${FILE_PATH}" "moves" "${SOURCE}" "${TARGET}"
  ${If} ${Errors}
    Abort "Failed to write the installation move map."
  ${EndIf}
  Pop $R3
!macroend

!macro writeActiveVersion
  Push $R3
  Push $R4
  ClearErrors
  GetTempFileName $R4 "$magicHatRoot"
  ${If} ${Errors}
    Abort "Failed to create the active version temporary file."
  ${EndIf}
  FileOpen $R3 "$R4" w
  ${If} ${Errors}
    Abort "Failed to open the active version temporary file."
  ${EndIf}
  FileWrite $R3 "${MAGICHAT_VERSION}"
  ${If} ${Errors}
    FileClose $R3
    Abort "Failed to write the active version."
  ${EndIf}
  FileClose $R3
  ${If} ${Errors}
    Abort "Failed to close the active version temporary file."
  ${EndIf}
  System::Call 'kernel32::MoveFileExW(w "$R4", w "$magicHatRoot\active-version", i 9) i .R3'
  ${If} $R3 == 0
    Abort "Failed to replace the active version."
  ${EndIf}
  Pop $R4
  Pop $R3
!macroend

!macro updateMagicHat
  DetailPrint "extracting files..."
  Call extractAndMoveFiles
  !insertmacro writeActiveVersion
  SetErrorLevel 0
!macroend

!macro installMagicHat
  # 设置一些变量
  SetShellVarContext current
  StrCpy $magicHatRoot "$LOCALAPPDATA\MagicHat"
  StrCpy $versionDirectory "$magicHatRoot\version\${MAGICHAT_VERSION}"
  StrCpy $appExe "$INSTDIR\launcher.exe"
  StrCpy $launchLink "$appExe"

  ${If} $magicHatUpdate == "true"
    !insertmacro updateMagicHat
    Return
  ${EndIf}

  # runCleanup 来停止主程序和卸载服务等等
  DetailPrint "stop main process and service..."
  !insertmacro runCleanup

  # 释放文件
  DetailPrint "extracting files..."
  Call extractAndMoveFiles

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
  !insertmacro runInstaller "--post-install" "$versionDirectory" ""
  !insertmacro writeActiveVersion
  SetShellVarContext all

  ${If} ${isForceRun}
  ${AndIf} ${Silent}
    HideWindow
    !insertmacro StartApp
  ${EndIf}
!macroend