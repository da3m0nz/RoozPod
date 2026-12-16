; RoozPod installer for Windows (NSIS 3). Installs for all users: Windows asks for
; administrator rights before anything is copied.
; makensis /DVERSION=1.2.0 /DYEAR=2026 /DSOURCE=build\Windows /DICON=build\icons\launcher.ico /DOUT=downloads\RoozPod-Windows-Setup.exe tools\installer.nsi
;
; Shared YoRHa Software layout (same as YoRHa FM):
;   - installs to C:\Program Files\YoRHa Software\RoozPod
;   - Start menu shortcut in the "YoRHa Software" folder (all users)
;   - Welcome → Folder → Install → Finish, with the YoRHa Software artwork in tools\installer\
;   - the empty "YoRHa Software" folders are removed with the app
; Per-user copies from earlier versions (%LOCALAPPDATA%\Programs\RoozPod in 1.4.4 and earlier,
; <system drive>\YoRHa Software\RoozPod in 1.4.5) are removed, and "open at sign-in" moves
; to the new copy. Settings in HKCU\Software\RoozPod are kept.
; RoozPod 2 (Tauri) adds /DWEBVIEW2=<MicrosoftEdgeWebview2Setup.exe>: the small Microsoft
; bootstrapper, run only on the rare Windows 10 without the WebView2 runtime.
Unicode true
!include "MUI2.nsh"
!include "LogicLib.nsh"
!include "x64.nsh"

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
InstallDir "$PROGRAMFILES64\${FOLDER}\${PRODUCT}"
RequestExecutionLevel admin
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
!define MUI_FINISHPAGE_RUN
!define MUI_FINISHPAGE_RUN_TEXT "Launch ${PRODUCT}"
!define MUI_FINISHPAGE_RUN_FUNCTION LaunchAsUser
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"

Var Legacy ; folder of a per-user install from an earlier version, removed after installing

Function .onInit
  SetShellVarContext all
  SetRegView 64
  ; Reinstall where the app already is (read here, after choosing the 64-bit registry view)
  ReadRegStr $1 HKLM "${UNINSTALL_KEY}" "InstallLocation"
  ${If} $1 != ""
    StrCpy $INSTDIR $1
  ${EndIf}
  ReadRegStr $1 HKCU "${UNINSTALL_KEY}" "InstallLocation"
  ${If} $1 != ""
    StrCpy $Legacy $1
  ${EndIf}
FunctionEnd

Function un.onInit
  SetShellVarContext all
  SetRegView 64
FunctionEnd

; Start the app without administrator rights, as the signed-in user.
Function LaunchAsUser
  Exec '"$WINDIR\explorer.exe" "$INSTDIR\RoozPod.exe"'
FunctionEnd

; Close a running copy so its files can be replaced.
!macro CloseRoozPod
  nsExec::Exec 'taskkill /IM RoozPod.exe /F'
  Sleep 500
!macroend

!ifdef WEBVIEW2
!define WEBVIEW2_KEY "Microsoft\EdgeUpdate\Clients\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}"
; The WebView2 runtime draws RoozPod 2's windows. Windows 11 has it; install it if it is missing.
Function WebView2
  ReadRegStr $0 HKLM "SOFTWARE\WOW6432Node\${WEBVIEW2_KEY}" "pv"
  ${If} $0 == ""
  ${OrIf} $0 == "0.0.0.0"
    ReadRegStr $0 HKCU "Software\${WEBVIEW2_KEY}" "pv"
  ${EndIf}
  ${If} $0 == ""
  ${OrIf} $0 == "0.0.0.0"
    DetailPrint "Installing the Microsoft Edge WebView2 runtime"
    SetOutPath "$PLUGINSDIR"
    File /oname=MicrosoftEdgeWebview2Setup.exe "${WEBVIEW2}"
    ExecWait '"$PLUGINSDIR\MicrosoftEdgeWebview2Setup.exe" /silent /install'
  ${EndIf}
FunctionEnd
!endif

Section "RoozPod"
  !insertmacro CloseRoozPod
!ifdef WEBVIEW2
  Call WebView2
  ; RoozPod 1's files (its fonts and data were separate files) make way for the single program
  RMDir /r "$INSTDIR"
!endif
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
  CreateDirectory "$SMPROGRAMS\${FOLDER}"
  CreateShortcut "$SMPROGRAMS\${FOLDER}\${PRODUCT}.lnk" "$INSTDIR\RoozPod.exe"
  ; Remove a per-user copy from an earlier version and its shortcuts, and point
  ; "open at sign-in" at the new copy.
  ${If} $Legacy != ""
  ${AndIf} $Legacy != $INSTDIR
    RMDir /r "$Legacy"
    RMDir "$Legacy\.." ; <system drive>\YoRHa Software, if now empty
    DeleteRegKey HKCU "${UNINSTALL_KEY}"
    SetShellVarContext current
    Delete "$SMPROGRAMS\${FOLDER}\${PRODUCT}.lnk"
    RMDir "$SMPROGRAMS\${FOLDER}"
    Delete "$SMPROGRAMS\RoozPod.lnk"
    Delete "$SMPROGRAMS\روزپاد.lnk"
    SetShellVarContext all
    ClearErrors
    ReadRegStr $0 HKCU "${RUN_KEY}" "RoozPod"
    ${IfNot} ${Errors}
      WriteRegStr HKCU "${RUN_KEY}" "RoozPod" '"$INSTDIR\RoozPod.exe"'
    ${EndIf}
  ${EndIf}
  WriteRegStr HKLM "${UNINSTALL_KEY}" "DisplayName" "${PRODUCT}"
  WriteRegStr HKLM "${UNINSTALL_KEY}" "DisplayVersion" "${VERSION}"
  WriteRegStr HKLM "${UNINSTALL_KEY}" "Publisher" "${PUBLISHER}"
  WriteRegStr HKLM "${UNINSTALL_KEY}" "DisplayIcon" "$INSTDIR\RoozPod.exe"
  WriteRegStr HKLM "${UNINSTALL_KEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKLM "${UNINSTALL_KEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
  WriteRegStr HKLM "${UNINSTALL_KEY}" "QuietUninstallString" '"$INSTDIR\Uninstall.exe" /S'
  WriteRegStr HKLM "${UNINSTALL_KEY}" "URLInfoAbout" "https://github.com/da3m0nz/RoozPod"
  WriteRegDWORD HKLM "${UNINSTALL_KEY}" "NoModify" 1
  WriteRegDWORD HKLM "${UNINSTALL_KEY}" "NoRepair" 1
SectionEnd

Section "Uninstall"
  !insertmacro CloseRoozPod
  Delete "$SMPROGRAMS\${FOLDER}\${PRODUCT}.lnk"
  RMDir "$SMPROGRAMS\${FOLDER}"
  RMDir /r "$INSTDIR"
  RMDir "$INSTDIR\.." ; the "YoRHa Software" folder, if nothing else is in it
  DeleteRegKey HKLM "${UNINSTALL_KEY}"
  ; Launch at sign-in, if it was turned on. Settings in HKCU\Software\RoozPod are kept.
  DeleteRegValue HKCU "${RUN_KEY}" "RoozPod"
SectionEnd
