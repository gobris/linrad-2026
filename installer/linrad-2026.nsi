; Windows installer for Linrad 2026. Build it with: make installer
; Installs for the current user, no administrator rights needed. Settings and
; recordings are in "Linrad 2026 data" in the local application data folder.
Target amd64-unicode
!include "MUI2.nsh"
!define NAME "Linrad 2026"
!define UNKEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\Linrad2026"
Name "${NAME}"
OutFile "..\build\linrad-2026-setup.exe"
InstallDir "$LOCALAPPDATA\Programs\Linrad 2026"
InstallDirRegKey HKCU "Software\Linrad2026" "Folder"
RequestExecutionLevel user
SetCompressor /SOLID lzma
!define MUI_ABORTWARNING
!define MUI_FINISHPAGE_RUN
!define MUI_FINISHPAGE_RUN_TEXT "Start Linrad 2026 now"
!define MUI_FINISHPAGE_RUN_FUNCTION StartLinrad
!insertmacro MUI_PAGE_LICENSE "..\LICENSE"
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"

Function StartLinrad
  SetOutPath "$INSTDIR"
  Exec '"$INSTDIR\linrad-2026.exe"'
FunctionEnd

Section "Linrad"
  SetOutPath "$INSTDIR"
  ClearErrors
  ; Files of earlier versions with the original screens.
  Delete "$INSTDIR\linrad64.exe"
  File "..\build\windows\linrad-2026.exe"
  File "..\build\windows\linrad-engine.exe"
  File "..\build\windows\linrad-2026-stress.exe"
  File "..\build\windows\errors.lir"
  File "..\build\windows\help.lir"
  File "..\build\windows\README.md"
  File "..\build\windows\LICENSE"
  File "..\build\windows\LICENSE-*.txt"
  File "..\build\windows\THIRD-PARTY-NOTICES.md"
  CreateDirectory "$INSTDIR\dll"
  ; The working folder of a shortcut is the current SetOutPath.
  CreateShortcut "$SMPROGRAMS\Linrad 2026.lnk" "$INSTDIR\linrad-2026.exe"
  CreateShortcut "$DESKTOP\Linrad 2026.lnk" "$INSTDIR\linrad-2026.exe"
  WriteRegStr HKCU "Software\Linrad2026" "Folder" "$INSTDIR"
  WriteUninstaller "$INSTDIR\uninstall.exe"
  WriteRegStr HKCU "${UNKEY}" "DisplayName" "${NAME}"
  WriteRegStr HKCU "${UNKEY}" "Publisher" "TA2NC"
  WriteRegStr HKCU "${UNKEY}" "DisplayVersion" "${VERSION}"
  WriteRegStr HKCU "${UNKEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKCU "${UNKEY}" "UninstallString" '"$INSTDIR\uninstall.exe"'
  WriteRegDWORD HKCU "${UNKEY}" "NoModify" 1
  WriteRegDWORD HKCU "${UNKEY}" "NoRepair" 1
SectionEnd

; Settings, recordings and driver files are kept.
Section "Uninstall"
  Delete "$INSTDIR\linrad-2026.exe"
  Delete "$INSTDIR\linrad-engine.exe"
  Delete "$INSTDIR\linrad-2026-stress.exe"
  Delete "$INSTDIR\errors.lir"
  Delete "$INSTDIR\help.lir"
  Delete "$INSTDIR\README.md"
  Delete "$INSTDIR\LICENSE"
  Delete "$INSTDIR\LICENSE-*.txt"
  Delete "$INSTDIR\THIRD-PARTY-NOTICES.md"
  Delete "$INSTDIR\uninstall.exe"
  RMDir "$INSTDIR\dll"
  RMDir "$INSTDIR\recordings"
  RMDir "$INSTDIR"
  Delete "$SMPROGRAMS\Linrad 2026.lnk"
  Delete "$DESKTOP\Linrad 2026.lnk"
  DeleteRegKey HKCU "${UNKEY}"
  DeleteRegKey HKCU "Software\Linrad2026"
SectionEnd
