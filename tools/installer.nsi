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
;
; An installed copy (any version) is removed with its own uninstaller before the new one is
; copied, and an open RoozPod is closed first (Setup says so and asks). The uninstaller has
; the same look: Welcome → what to remove → Uninstall → Finish; it can also delete the
; person's settings, reminders and notes (off unless chosen).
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

Var Legacy   ; folder of a per-user install from an earlier version, removed after installing
Var Previous ; the version already installed, if any
Var Welcome  ; the welcome page's text
Var AtSignIn ; "open at sign-in" as it was, put back after the old copy is removed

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
!define MUI_WELCOMEPAGE_TEXT "$Welcome"
!define MUI_PAGE_CUSTOMFUNCTION_LEAVE AskToClose
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!define MUI_WELCOMEPAGE_TITLE "Remove ${PRODUCT}"
!define MUI_WELCOMEPAGE_TEXT "This will remove ${PRODUCT} from this computer.$\r$\n$\r$\nYour settings, reminders and notes are kept unless you choose to delete them on the next page.$\r$\n$\r$\nClick Next to continue."
!define MUI_PAGE_CUSTOMFUNCTION_LEAVE un.AskToClose
!insertmacro MUI_UNPAGE_WELCOME
!define MUI_COMPONENTSPAGE_TEXT_TOP "Choose what to remove."
!insertmacro MUI_UNPAGE_COMPONENTS
!insertmacro MUI_UNPAGE_INSTFILES
!define MUI_FINISHPAGE_TITLE "${PRODUCT} has been removed"
!define MUI_FINISHPAGE_TEXT "${PRODUCT} is no longer on this computer.$\r$\n$\r$\nThank you for using it."
!insertmacro MUI_UNPAGE_FINISH
!insertmacro MUI_LANGUAGE "English"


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
  ReadRegStr $Previous HKLM "${UNINSTALL_KEY}" "DisplayVersion"
  ${If} $Previous == ""
    ReadRegStr $Previous HKCU "${UNINSTALL_KEY}" "DisplayVersion"
  ${EndIf}
  ${If} $Previous != ""
    StrCpy $Welcome "${PRODUCT} $Previous is installed on this computer. Setup will remove it first, then install ${PRODUCT} ${VERSION}.$\r$\n$\r$\nYour settings, reminders and notes are kept.$\r$\n$\r$\nClick Next to continue."
  ${Else}
    StrCpy $Welcome "Setup will install ${PRODUCT} ${VERSION} on this computer.$\r$\n$\r$\nClick Next to continue."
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

; Whether RoozPod is open: tasklist's line for it, or nothing.
!macro IsOpen UN
Function ${UN}IsOpen
  nsExec::ExecToStack 'cmd /c tasklist /FI "IMAGENAME eq RoozPod.exe" /NH | find /I "RoozPod.exe"'
  Pop $0 ; 0 when found
  Pop $1
  Push $0
FunctionEnd

; Leaving the welcome page: if RoozPod is open, say it will be closed (or stay, with Cancel).
Function ${UN}AskToClose
  Call ${UN}IsOpen
  Pop $0
  ${If} $0 == 0
    MessageBox MB_OKCANCEL|MB_ICONINFORMATION "${PRODUCT} is open. Setup will close it to continue." /SD IDOK IDOK +2
    Abort
  ${EndIf}
FunctionEnd
!macroend
!insertmacro IsOpen ""
!insertmacro IsOpen "un."

; Close a running copy so its files can be replaced (also when Setup runs silently).
!macro CloseRoozPod
  nsExec::Exec 'taskkill /IM RoozPod.exe /F'
  Sleep 800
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
  ClearErrors
  ReadRegStr $AtSignIn HKCU "${RUN_KEY}" "RoozPod"
  ; The installed copy goes first, with its own uninstaller (settings stay; _?= keeps it in place
  ; so Setup waits for it), then anything it left.
  ${If} ${FileExists} "$INSTDIR\Uninstall.exe"
    DetailPrint "Removing ${PRODUCT} $Previous"
    ExecWait '"$INSTDIR\Uninstall.exe" /S _?=$INSTDIR'
    Delete "$INSTDIR\Uninstall.exe"
  ${EndIf}
  ${If} $Legacy != ""
  ${AndIf} ${FileExists} "$Legacy\Uninstall.exe"
    DetailPrint "Removing the earlier per-user copy"
    ExecWait '"$Legacy\Uninstall.exe" /S _?=$Legacy'
  ${EndIf}
  RMDir /r "$INSTDIR"
!ifdef WEBVIEW2
  Call WebView2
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
  ${EndIf}
  ; "open at sign-in" points at the new copy, if it was on (the old uninstaller removed it)
  ${If} $AtSignIn != ""
    WriteRegStr HKCU "${RUN_KEY}" "RoozPod" '"$INSTDIR\RoozPod.exe"'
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

Section "-un.RoozPod"
  !insertmacro CloseRoozPod
  Delete "$SMPROGRAMS\${FOLDER}\${PRODUCT}.lnk"
  RMDir "$SMPROGRAMS\${FOLDER}"
  RMDir /r "$INSTDIR"
  RMDir "$INSTDIR\.." ; the "YoRHa Software" folder, if nothing else is in it
  DeleteRegKey HKLM "${UNINSTALL_KEY}"
  ; Launch at sign-in, if it was turned on. Settings in HKCU\Software\RoozPod are kept.
  DeleteRegValue HKCU "${RUN_KEY}" "RoozPod"
SectionEnd

; Off unless chosen (and never in a silent uninstall, which updates use).
Section /o "un.My settings, reminders and notes" UnData
  SetShellVarContext current
  RMDir /r "$APPDATA\io.github.da3m0nz.RoozPod"
  RMDir /r "$LOCALAPPDATA\io.github.da3m0nz.RoozPod"
  DeleteRegKey HKCU "Software\RoozPod"
  SetShellVarContext all
SectionEnd

!insertmacro MUI_UNFUNCTION_DESCRIPTION_BEGIN
  !insertmacro MUI_DESCRIPTION_TEXT ${UnData} "Also delete your settings, reminders, notes and downloaded wallpapers. Wallpapers you saved to Pictures stay."
!insertmacro MUI_UNFUNCTION_DESCRIPTION_END
