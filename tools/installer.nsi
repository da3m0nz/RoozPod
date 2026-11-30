; RoozPod installer for Windows (NSIS 3). Per-user: no administrator rights.
; makensis /DVERSION=1.2.0 /DYEAR=2026 /DSOURCE=build\Windows /DICON=build\icons\launcher.ico /DOUT=downloads\RoozPod-Windows-Setup.exe tools\installer.nsi
;
; Shared YoRHa Software layout (same as YoRHa FM):
;   - installs to <system drive>\YoRHa Software\RoozPod (C:\YoRHa Software\RoozPod)
;   - Start menu shortcut in the "YoRHa Software" folder
;   - Welcome → Folder → Install → Finish, with the YoRHa Software artwork in tools\installer\
;   - the empty "YoRHa Software" folders are removed with the app
; Copies installed by 1.4.4 and earlier (%LOCALAPPDATA%\Programs\RoozPod) are moved to the new folder.
Unicode true
!include "MUI2.nsh"
!include "LogicLib.nsh"

!ifndef VERSION
  !define VERSION "0.0.0"
!endif
!define PRODUCT "RoozPod"
!define PUBLISHER "YoRHa Software"
!define FOLDER "YoRHa Software"
!define UNINSTALL_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\RoozPod"
!define RUN_KEY "Software\Microsoft\Windows\CurrentVersion\Run"
!ifndef ART
  !define ART "${__FILEDIR__}\installer"
!endif

Name "${PRODUCT}"
Caption "${PRODUCT} ${VERSION} Setup"
ManifestDPIAware true
OutFile "${OUT}"
; The real default is set in .onInit: <system drive>\YoRHa Software\RoozPod
InstallDir "C:\${FOLDER}\${PRODUCT}"
RequestExecutionLevel user
SetCompressor /SOLID lzma
BrandingText "© ${YEAR} ${PUBLISHER}"
VIProductVersion "${VERSION}.0"
VIAddVersionKey /LANG=0 "ProductName" "${PRODUCT}"
VIAddVersionKey /LANG=0 "CompanyName" "${PUBLISHER}"
VIAddVersionKey /LANG=0 "LegalCopyright" "© ${YEAR} ${PUBLISHER}"
VIAddVersionKey /LANG=0 "FileDescription" "${PRODUCT} Setup"
VIAddVersionKey /LANG=0 "FileVersion" "${VERSION}"
VIAddVersionKey /LANG=0 "ProductVersion" "${VERSION}"

!define MUI_ICON "${ICON}"
!define MUI_UNICON "${ICON}"
!define MUI_ABORTWARNING
!define MUI_WELCOMEFINISHPAGE_BITMAP "${ART}\installer-sidebar.bmp"
!define MUI_UNWELCOMEFINISHPAGE_BITMAP "${ART}\installer-sidebar.bmp"
!define MUI_HEADERIMAGE
!define MUI_HEADERIMAGE_RIGHT
!define MUI_HEADERIMAGE_BITMAP "${ART}\installer-header.bmp"
!define MUI_HEADERIMAGE_UNBITMAP "${ART}\installer-header.bmp"
!define MUI_FINISHPAGE_RUN "$INSTDIR\RoozPod.exe"
!define MUI_FINISHPAGE_RUN_TEXT "Launch ${PRODUCT}"
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"

Var Legacy ; folder of a 1.4.4-or-earlier install, removed after installing

Function .onInit
  StrCpy $0 $WINDIR 3
  StrCpy $INSTDIR "$0${FOLDER}\${PRODUCT}"
  ClearErrors
  ReadRegStr $1 HKCU "${UNINSTALL_KEY}" "InstallLocation"
  ${If} $1 == "$LOCALAPPDATA\Programs\RoozPod"
    StrCpy $Legacy $1
  ${ElseIf} $1 != ""
    StrCpy $INSTDIR $1
  ${EndIf}
FunctionEnd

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
  ; Shortcuts from earlier versions sat at the top of the Start menu.
  Delete "$SMPROGRAMS\روزپاد.lnk"
  Delete "$SMPROGRAMS\RoozPod.lnk"
  CreateDirectory "$SMPROGRAMS\${FOLDER}"
  CreateShortcut "$SMPROGRAMS\${FOLDER}\${PRODUCT}.lnk" "$INSTDIR\RoozPod.exe"
  ; Move an earlier install: drop its files and point "open at sign-in" at the new copy.
  ${If} $Legacy != ""
  ${AndIf} $Legacy != $INSTDIR
    RMDir /r "$Legacy"
    ClearErrors
    ReadRegStr $0 HKCU "${RUN_KEY}" "RoozPod"
    ${IfNot} ${Errors}
      WriteRegStr HKCU "${RUN_KEY}" "RoozPod" '"$INSTDIR\RoozPod.exe"'
    ${EndIf}
  ${EndIf}
  WriteRegStr HKCU "${UNINSTALL_KEY}" "DisplayName" "${PRODUCT}"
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
  Delete "$SMPROGRAMS\${FOLDER}\${PRODUCT}.lnk"
  RMDir "$SMPROGRAMS\${FOLDER}"
  Delete "$SMPROGRAMS\RoozPod.lnk"
  Delete "$SMPROGRAMS\روزپاد.lnk"
  RMDir /r "$INSTDIR"
  RMDir "$INSTDIR\.." ; the "YoRHa Software" folder, if nothing else is in it
  DeleteRegKey HKCU "${UNINSTALL_KEY}"
  ; Launch at sign-in, if it was turned on. Settings in HKCU\Software\RoozPod are kept.
  DeleteRegValue HKCU "${RUN_KEY}" "RoozPod"
SectionEnd
