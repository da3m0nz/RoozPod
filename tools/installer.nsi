; RoozPod installer for Windows (NSIS 3). Per-user: no administrator rights.
; makensis /DVERSION=1.2.0 /DSOURCE=build\Windows /DICON=build\icons\launcher.ico /DOUT=downloads\RoozPod-Windows-Setup.exe tools\installer.nsi
Unicode true
!include "MUI2.nsh"
!include "LogicLib.nsh"

!ifndef VERSION
  !define VERSION "0.0.0"
!endif
!define PUBLISHER "YoRHa Software"
!define UNINSTALL_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\RoozPod"

Name "RoozPod"
Caption "RoozPod ${VERSION} Setup"
ManifestDPIAware true
OutFile "${OUT}"
InstallDir "$LOCALAPPDATA\Programs\RoozPod"
InstallDirRegKey HKCU "${UNINSTALL_KEY}" "InstallLocation"
RequestExecutionLevel user
SetCompressor /SOLID lzma
BrandingText "${PUBLISHER}"
VIProductVersion "${VERSION}.0"
VIAddVersionKey /LANG=0 "ProductName" "RoozPod"
VIAddVersionKey /LANG=0 "CompanyName" "${PUBLISHER}"
VIAddVersionKey /LANG=0 "LegalCopyright" "${PUBLISHER} © ${YEAR}"
VIAddVersionKey /LANG=0 "FileDescription" "RoozPod installer"
VIAddVersionKey /LANG=0 "FileVersion" "${VERSION}"
VIAddVersionKey /LANG=0 "ProductVersion" "${VERSION}"

!define MUI_ICON "${ICON}"
!define MUI_UNICON "${ICON}"
!define MUI_ABORTWARNING
!define MUI_FINISHPAGE_RUN "$INSTDIR\RoozPod.exe"
!define MUI_FINISHPAGE_RUN_TEXT "Launch RoozPod"
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"

; Close a running copy so its files can be replaced.
!macro CloseRoozPod
  nsExec::Exec 'taskkill /IM RoozPod.exe /F'
  Sleep 500
!macroend

Section "RoozPod"
  !insertmacro CloseRoozPod
  SetOutPath "$INSTDIR"
  File /r "${SOURCE}\*.*"
  WriteUninstaller "$INSTDIR\Uninstall.exe"
  ; After each install the first-run setup shows again (settings are kept): clear its "done" bit.
  ClearErrors
  ReadRegDWORD $0 HKCU "Software\RoozPod" "Planner"
  ${IfNot} ${Errors}
    IntOp $0 $0 & 0xDFFFFFFF
    WriteRegDWORD HKCU "Software\RoozPod" "Planner" $0
  ${EndIf}
  Delete "$SMPROGRAMS\روزپاد.lnk"   ; shortcut name used by 1.2.0
  CreateShortcut "$SMPROGRAMS\RoozPod.lnk" "$INSTDIR\RoozPod.exe"
  WriteRegStr HKCU "${UNINSTALL_KEY}" "DisplayName" "RoozPod"
  WriteRegStr HKCU "${UNINSTALL_KEY}" "DisplayVersion" "${VERSION}"
  WriteRegStr HKCU "${UNINSTALL_KEY}" "Publisher" "${PUBLISHER}"
  WriteRegStr HKCU "${UNINSTALL_KEY}" "DisplayIcon" "$INSTDIR\RoozPod.exe"
  WriteRegStr HKCU "${UNINSTALL_KEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKCU "${UNINSTALL_KEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
  WriteRegStr HKCU "${UNINSTALL_KEY}" "QuietUninstallString" '"$INSTDIR\Uninstall.exe" /S'
  WriteRegStr HKCU "${UNINSTALL_KEY}" "URLInfoAbout" "https://github.com/da3m0nz/RoozPod"
  WriteRegDWORD HKCU "${UNINSTALL_KEY}" "NoModify" 1
  WriteRegDWORD HKCU "${UNINSTALL_KEY}" "NoRepair" 1
SectionEnd

Section "Uninstall"
  !insertmacro CloseRoozPod
  Delete "$SMPROGRAMS\RoozPod.lnk"
  Delete "$SMPROGRAMS\روزپاد.lnk"
  RMDir /r "$INSTDIR"
  DeleteRegKey HKCU "${UNINSTALL_KEY}"
  ; Launch at sign-in, if it was turned on. Settings in HKCU\Software\RoozPod are kept.
  DeleteRegValue HKCU "Software\Microsoft\Windows\CurrentVersion\Run" "RoozPod"
SectionEnd
