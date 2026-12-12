!include "${PROJECT_DIR}\build\generated-version.nsh"
!include "${PROJECT_DIR}\build\nsis\utils.nsh"

!ifdef BUILD_UNINSTALLER
  !include "${PROJECT_DIR}\build\nsis\uninstall.nsh"
!else
  !include "${PROJECT_DIR}\build\nsis\install.nsh"
!endif
