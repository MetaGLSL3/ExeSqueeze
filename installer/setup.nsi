; SPDX-License-Identifier: GPL-2.0-or-later
!ifndef PUBLISH_DIR
  !define PUBLISH_DIR "..\build\ui\x64\Release"
!endif
!ifndef ASSETS_DIR
  !define ASSETS_DIR "..\assets"
!endif
!ifndef SOURCE_ROOT
  !define SOURCE_ROOT ".."
!endif

!define APP_NAME "ExeSqueeze"
!define APP_VERSION "1.0.0"
!define APP_PUBLISHER "ExeSqueeze contributors"
!define APP_EXE "ExeSqueeze.exe"
!define UNINST_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\ExeSqueeze"

Unicode true
ManifestDPIAware true
RequestExecutionLevel admin
SetCompressor /SOLID lzma
Name "${APP_NAME} ${APP_VERSION}"
!ifndef OUTFILE
  !define OUTFILE "..\build\ExeSqueeze-${APP_VERSION}-Setup.exe"
!endif
OutFile "${OUTFILE}"
InstallDir "$PROGRAMFILES64\ExeSqueeze"
InstallDirRegKey HKLM "${UNINST_KEY}" "InstallLocation"

!include "MUI2.nsh"
!include "LogicLib.nsh"
!include "FileFunc.nsh"
!insertmacro GetSize

!define MUI_ABORTWARNING
!define MUI_ICON "${ASSETS_DIR}\installer.ico"
!define MUI_UNICON "${ASSETS_DIR}\uninstaller.ico"
!define MUI_HEADERIMAGE
!define MUI_HEADERIMAGE_BITMAP "${ASSETS_DIR}\nsis-header.bmp"
!define MUI_WELCOMEFINISHPAGE_BITMAP "${ASSETS_DIR}\nsis-welcome.bmp"
!define MUI_COMPONENTSPAGE_SMALLDESC

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "${SOURCE_ROOT}\LICENSE"
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"

Section "!ExeSqueeze (required)" SEC_APP
  SectionIn RO

  FindWindow $0 "WinUIDesktopWindowClass" "${APP_NAME}"
  ${If} $0 != 0
    IfSilent silent_running
    MessageBox MB_OK|MB_ICONEXCLAMATION "${APP_NAME} is running. Close it before continuing."
    silent_running:
      Abort
  ${EndIf}

  SetOutPath "$INSTDIR"
  File /r "${PUBLISH_DIR}\*.*"
  File "${ASSETS_DIR}\app.ico"

  CreateDirectory "$SMPROGRAMS\ExeSqueeze"
  CreateShortcut "$SMPROGRAMS\ExeSqueeze\ExeSqueeze.lnk" "$INSTDIR\${APP_EXE}" "" "$INSTDIR\app.ico" 0
  CreateShortcut "$SMPROGRAMS\ExeSqueeze\Uninstall ExeSqueeze.lnk" "$INSTDIR\Uninstall.exe"

  WriteUninstaller "$INSTDIR\Uninstall.exe"
  WriteRegStr HKLM "${UNINST_KEY}" "DisplayName" "${APP_NAME}"
  WriteRegStr HKLM "${UNINST_KEY}" "DisplayVersion" "${APP_VERSION}"
  WriteRegStr HKLM "${UNINST_KEY}" "Publisher" "${APP_PUBLISHER}"
  WriteRegStr HKLM "${UNINST_KEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKLM "${UNINST_KEY}" "DisplayIcon" "$INSTDIR\app.ico"
  WriteRegStr HKLM "${UNINST_KEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
  WriteRegDWORD HKLM "${UNINST_KEY}" "NoModify" 1
  WriteRegDWORD HKLM "${UNINST_KEY}" "NoRepair" 1
  ${GetSize} "$INSTDIR" "/S=0K" $0 $1 $2
  WriteRegDWORD HKLM "${UNINST_KEY}" "EstimatedSize" $0

  Call EnsureVcRuntime
SectionEnd

Section "Desktop shortcut" SEC_DESKTOP
  CreateShortcut "$DESKTOP\ExeSqueeze.lnk" "$INSTDIR\${APP_EXE}" "" "$INSTDIR\app.ico" 0
SectionEnd

Section "Explorer context menu" SEC_CONTEXT
  WriteRegStr HKCR "SystemFileAssociations\.exe\shell\ExeSqueeze" "MUIVerb" "Open with ExeSqueeze"
  WriteRegStr HKCR "SystemFileAssociations\.exe\shell\ExeSqueeze" "Icon" "$INSTDIR\app.ico"
  WriteRegStr HKCR "SystemFileAssociations\.exe\shell\ExeSqueeze\command" "" '"$INSTDIR\${APP_EXE}" "%1"'
  WriteRegStr HKCR "SystemFileAssociations\.dll\shell\ExeSqueeze" "MUIVerb" "Open with ExeSqueeze"
  WriteRegStr HKCR "SystemFileAssociations\.dll\shell\ExeSqueeze" "Icon" "$INSTDIR\app.ico"
  WriteRegStr HKCR "SystemFileAssociations\.dll\shell\ExeSqueeze\command" "" '"$INSTDIR\${APP_EXE}" "%1"'
SectionEnd

Function .onInit
  SetShellVarContext all
  SetRegView 64

  ReadRegStr $R0 HKLM "${UNINST_KEY}" "UninstallString"
  ${If} $R0 != ""
    ReadRegStr $R1 HKLM "${UNINST_KEY}" "InstallLocation"
    ${If} $R1 == ""
      StrCpy $R1 "$INSTDIR"
    ${EndIf}
    IfSilent remove 0
    MessageBox MB_YESNO|MB_ICONQUESTION "An existing ExeSqueeze installation was found. Remove it before continuing?" IDYES remove IDNO skip
    remove:
      ExecWait '"$R1\Uninstall.exe" /S _?=$R1'
    skip:
  ${EndIf}
FunctionEnd

Function EnsureVcRuntime
  ReadRegDWORD $0 HKLM "SOFTWARE\Microsoft\VisualStudio\14.0\VC\Runtimes\x64" "Installed"
  ${If} $0 != 1
  ${AndIf} ${FileExists} "$INSTDIR\msvcp140.dll"
    Return
  ${EndIf}
  ${If} $0 != 1
    ${If} ${FileExists} "$EXEDIR\vc_redist.x64.exe"
      ExecWait '"$EXEDIR\vc_redist.x64.exe" /quiet /norestart'
    ${ElseIf} ${FileExists} "$PLUGINSDIR\vc_redist.x64.exe"
      ExecWait '"$PLUGINSDIR\vc_redist.x64.exe" /quiet /norestart'
    ${Else}
      MessageBox MB_OK|MB_ICONEXCLAMATION "The Microsoft Visual C++ 2015-2022 x64 runtime is required. Install it and rerun the ExeSqueeze installer."
      Abort
    ${EndIf}
  ${EndIf}
FunctionEnd

Section "Uninstall"
  SetShellVarContext all
  SetRegView 64
  Delete "$DESKTOP\ExeSqueeze.lnk"
  Delete "$SMPROGRAMS\ExeSqueeze\ExeSqueeze.lnk"
  Delete "$SMPROGRAMS\ExeSqueeze\Uninstall ExeSqueeze.lnk"
  RMDir "$SMPROGRAMS\ExeSqueeze"
  DeleteRegKey HKLM "${UNINST_KEY}"
  DeleteRegKey HKCR "SystemFileAssociations\.exe\shell\ExeSqueeze"
  DeleteRegKey HKCR "SystemFileAssociations\.dll\shell\ExeSqueeze"
  RMDir /r "$INSTDIR"
SectionEnd
