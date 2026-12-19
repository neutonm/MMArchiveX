Unicode true
RequestExecutionLevel user
Name "MMArchiveX"
OutFile "MMArchiveX-windows-x64-setup.exe"
InstallDir "$LOCALAPPDATA\Programs\MMArchiveX"
!define UNINSTALL_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\MMArchiveX"

Page directory
Page instfiles
UninstPage uninstConfirm
UninstPage instfiles

Section
  SetOutPath "$INSTDIR"
  File /r "MMArchiveX\*"
  WriteUninstaller "$INSTDIR\Uninstall.exe"
  CreateShortcut "$SMPROGRAMS\MMArchiveX.lnk" "$INSTDIR\MMArchiveX.exe"
  WriteRegStr HKCU "${UNINSTALL_KEY}" "DisplayName" "MMArchiveX"
  WriteRegStr HKCU "${UNINSTALL_KEY}" "DisplayIcon" "$INSTDIR\MMArchiveX.exe"
  WriteRegStr HKCU "${UNINSTALL_KEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
SectionEnd

Section "Uninstall"
  !include "uninstall.nsh"
  Delete "$INSTDIR\Uninstall.exe"
  RMDir "$INSTDIR"
  Delete "$SMPROGRAMS\MMArchiveX.lnk"
  DeleteRegKey HKCU "${UNINSTALL_KEY}"
SectionEnd
