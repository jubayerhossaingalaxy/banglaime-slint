; Suborno Slint UI installer (per-user, no admin required).
; Build: makensis -DEXE_PATH=<path to SubornoSlintUi.exe> SubornoSlintUi.nsi
Unicode True
!include "MUI2.nsh"

!ifndef EXE_PATH
  !define EXE_PATH "SubornoSlintUi.exe"
!endif

Name "Suborno Slint UI"
OutFile "SubornoSlintUi-Setup.exe"
InstallDir "$LOCALAPPDATA\SubornoSlintUi"
InstallDirRegKey HKCU "Software\SubornoSlintUi" "InstallDir"
RequestExecutionLevel user
SetCompressor /SOLID lzma

!define MUI_ABORTWARNING
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!define MUI_FINISHPAGE_RUN "$INSTDIR\SubornoSlintUi.exe"
!define MUI_FINISHPAGE_RUN_TEXT "Open Suborno Settings"
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"

VIProductVersion "0.1.0.0"
VIAddVersionKey "ProductName" "Suborno Slint UI"
VIAddVersionKey "FileDescription" "Suborno Bangla Keyboard - Settings (Slint UI)"
VIAddVersionKey "FileVersion" "0.1.0.0"
VIAddVersionKey "LegalCopyright" "GPL-3.0-or-later, Suborno IME Authors"

Section "Suborno Slint UI" SecMain
  SetOutPath "$INSTDIR"
  File "${EXE_PATH}"
  File "README.txt"
  WriteRegStr HKCU "Software\SubornoSlintUi" "InstallDir" "$INSTDIR"
  WriteUninstaller "$INSTDIR\Uninstall.exe"
  CreateShortcut "$DESKTOP\Suborno Settings.lnk" "$INSTDIR\SubornoSlintUi.exe"
  CreateDirectory "$SMPROGRAMS\Suborno"
  CreateShortcut "$SMPROGRAMS\Suborno\Suborno Settings.lnk" "$INSTDIR\SubornoSlintUi.exe"
  CreateShortcut "$SMPROGRAMS\Suborno\Suborno Top Bar.lnk" "$INSTDIR\SubornoSlintUi.exe" "--topbar"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\SubornoSlintUi" \
    "DisplayName" "Suborno Slint UI"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\SubornoSlintUi" \
    "UninstallString" "$INSTDIR\Uninstall.exe"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\SubornoSlintUi" \
    "DisplayVersion" "0.1.0"
SectionEnd

Section "Uninstall"
  Delete "$INSTDIR\SubornoSlintUi.exe"
  Delete "$INSTDIR\README.txt"
  Delete "$INSTDIR\Uninstall.exe"
  RMDir "$INSTDIR"
  Delete "$DESKTOP\Suborno Settings.lnk"
  Delete "$SMPROGRAMS\Suborno\Suborno Settings.lnk"
  Delete "$SMPROGRAMS\Suborno\Suborno Top Bar.lnk"
  RMDir "$SMPROGRAMS\Suborno"
  DeleteRegKey HKCU "Software\SubornoSlintUi"
  DeleteRegKey HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\SubornoSlintUi"
  ; User settings (HKCU\Software\Suborno) and learnt words are kept.
SectionEnd
