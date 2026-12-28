Unicode True
SetCompressor /SOLID lzma
SetCompressorDictSize 16
RequestExecutionLevel admin

!include "MUI2.nsh"
!include "LogicLib.nsh"
!include "x64.nsh"
!include "nsDialogs.nsh"

Var DesktopCheckbox
Var CreateDesktop

!define APP_NAME "FelixZip"
!define APP_VERSION "7.0.1935.0"
!define APP_PUBLISHER "M2-Team and Contributors"
!define APP_EXE "FelixZip.exe"
!define UNINST_EXE "Uninstall.exe"
!define REG_UNINST "Software\Microsoft\Windows\CurrentVersion\Uninstall\FelixZip"

Name "${APP_NAME}"
Caption "${APP_NAME} ${APP_VERSION} 安装程序"
BrandingText "${APP_NAME} ${APP_VERSION}"
OutFile "..\FelixZip-Setup-${APP_VERSION}-x64.exe"
InstallDir "$PROGRAMFILES64\${APP_NAME}"
InstallDirRegKey HKLM "Software\${APP_NAME}" "InstallDir"

VIProductVersion "7.0.1935.0"
VIAddVersionKey /LANG=2052 "ProductName" "${APP_NAME}"
VIAddVersionKey /LANG=2052 "ProductVersion" "${APP_VERSION}"
VIAddVersionKey /LANG=2052 "FileVersion" "${APP_VERSION}"
VIAddVersionKey /LANG=2052 "FileDescription" "${APP_NAME} 安装程序（Windows 10/11 x64）"
VIAddVersionKey /LANG=2052 "CompanyName" "${APP_PUBLISHER}"
VIAddVersionKey /LANG=2052 "LegalCopyright" "© M2-Team and Contributors. All rights reserved."
VIAddVersionKey /LANG=2052 "OriginalFilename" "FelixZip-Setup-${APP_VERSION}-x64.exe"

!define MUI_ABORTWARNING
!define MUI_ICON "..\Assets\NanaZip.ico"
!define MUI_UNICON "..\Assets\NanaZip.ico"
!define MUI_COMPONENTSPAGE_SMALLDESC
!define MUI_FINISHPAGE_RUN "$INSTDIR\${APP_EXE}"
!define MUI_FINISHPAGE_RUN_TEXT "运行 ${APP_NAME}"
!define MUI_FINISHPAGE_TEXT "${APP_NAME} ${APP_VERSION} 已安装完成。$\r$\n$\r$\n已注册 .zip、.zipx、.rar、.7z、.tar、.gz、.tgz、.bz2、.xz、.001 等压缩格式，并在资源管理器右键菜单加入 ${APP_NAME} 压缩/解压/测试选项（Win11 如未直接显示，请点“显示更多选项”）。$\r$\n$\r$\n由于 Windows 10/11 会保护“默认应用”设置，若安装后未自动成为默认压缩软件，请前往“设置 → 应用 → 默认应用”，将上述压缩格式的默认程序选择为 ${APP_NAME}。"

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "..\License.md"
!insertmacro MUI_PAGE_DIRECTORY
Page custom DesktopPageCreate DesktopPageLeave
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_UNPAGE_FINISH

!insertmacro MUI_LANGUAGE "SimpChinese"

Function .onInit
  SetRegView 64
  StrCpy $CreateDesktop "1"
  ${IfNot} ${RunningX64}
    MessageBox MB_OK|MB_ICONSTOP "${APP_NAME} 仅支持 64 位 Windows 10（Build 19041）或更高版本 / Windows 11。"
    Abort
  ${EndIf}
FunctionEnd

Function DesktopPageCreate
  !insertmacro MUI_HEADER_TEXT "选择附加任务" "选择是否在桌面创建 ${APP_NAME} 快捷方式。"
  nsDialogs::Create 1018
  Pop $0
  ${If} $0 == error
    Abort
  ${EndIf}
  ${NSD_CreateCheckbox} 10u 10u 100% 14u "创建桌面快捷方式（可选）"
  Pop $DesktopCheckbox
  ${If} $CreateDesktop == "1"
    ${NSD_Check} $DesktopCheckbox
  ${EndIf}
  nsDialogs::Show
FunctionEnd

Function DesktopPageLeave
  ${NSD_GetState} $DesktopCheckbox $0
  ${If} $0 == "1"
    StrCpy $CreateDesktop "1"
  ${Else}
    StrCpy $CreateDesktop "0"
  ${EndIf}
FunctionEnd

Function un.onInit
  SetRegView 64
FunctionEnd

!macro RegisterExt EXT PROGID
  ReadRegStr $1 HKLM "Software\Classes\${EXT}" ""
  ${If} $1 != ""
    ${If} $1 != "${PROGID}"
      WriteRegStr HKLM "Software\${APP_NAME}\Backup\Ext\${PROGID}" "" "$1"
    ${EndIf}
  ${EndIf}
  WriteRegStr HKLM "Software\Classes\${PROGID}" "" "FelixZip 压缩文件"
  WriteRegStr HKLM "Software\Classes\${PROGID}" "FriendlyTypeName" "FelixZip 压缩文件"
  WriteRegStr HKLM "Software\Classes\${PROGID}\DefaultIcon" "" "$INSTDIR\${APP_EXE},0"
  WriteRegStr HKLM "Software\Classes\${PROGID}\shell\open" "FriendlyAppName" "${APP_NAME}"
  WriteRegStr HKLM "Software\Classes\${PROGID}\shell\open\command" "" '"$INSTDIR\${APP_EXE}" "%1"'
  WriteRegStr HKLM "Software\Classes\${EXT}" "" "${PROGID}"
  WriteRegStr HKLM "Software\Classes\${EXT}\OpenWithProgids" "${PROGID}" ""
  WriteRegStr HKCU "Software\Classes\${EXT}" "" "${PROGID}"
  WriteRegStr HKCU "Software\Classes\${EXT}\OpenWithProgids" "${PROGID}" ""
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Explorer\FileExts\${EXT}\OpenWithProgids" "${PROGID}" ""
  WriteRegStr HKLM "Software\${APP_NAME}\Capabilities\FileAssociations" "${EXT}" "${PROGID}"
!macroend

!macro UnregisterExt EXT PROGID
  ReadRegStr $0 HKLM "Software\Classes\${EXT}" ""
  ${If} $0 == "${PROGID}"
    DeleteRegValue HKLM "Software\Classes\${EXT}" ""
    ReadRegStr $1 HKLM "Software\${APP_NAME}\Backup\Ext\${PROGID}" ""
    ${If} $1 != ""
      WriteRegStr HKLM "Software\Classes\${EXT}" "" "$1"
    ${EndIf}
  ${EndIf}
  DeleteRegValue HKLM "Software\Classes\${EXT}\OpenWithProgids" "${PROGID}"
  DeleteRegKey HKLM "Software\Classes\${PROGID}"
  ReadRegStr $0 HKCU "Software\Classes\${EXT}" ""
  ${If} $0 == "${PROGID}"
    DeleteRegValue HKCU "Software\Classes\${EXT}" ""
  ${EndIf}
  DeleteRegValue HKCU "Software\Classes\${EXT}\OpenWithProgids" "${PROGID}"
  DeleteRegValue HKCU "Software\Microsoft\Windows\CurrentVersion\Explorer\FileExts\${EXT}\OpenWithProgids" "${PROGID}"
!macroend

!macro RegisterCtxVerb EXT KEY LABEL ARGS
  WriteRegStr HKLM "Software\Classes\SystemFileAssociations\${EXT}\shell\${KEY}" "MUIVerb" "${LABEL}"
  WriteRegStr HKLM "Software\Classes\SystemFileAssociations\${EXT}\shell\${KEY}" "Icon" "$INSTDIR\${APP_EXE},0"
  WriteRegStr HKLM "Software\Classes\SystemFileAssociations\${EXT}\shell\${KEY}\command" "" '"$INSTDIR\${APP_EXE}" ${ARGS} "%1"'
!macroend

!macro UnregisterCtxVerb EXT KEY
  DeleteRegKey HKLM "Software\Classes\SystemFileAssociations\${EXT}\shell\${KEY}"
!macroend

!macro RegisterCtxMenu EXT
  ; 清理旧版级联子菜单，改用 Explorer 各版本都稳定显示的一级菜单项
  DeleteRegKey HKLM "Software\Classes\SystemFileAssociations\${EXT}\shell\FelixZip"
  !insertmacro RegisterCtxVerb "${EXT}" "FelixZip.01.Open" "用 FelixZip 打开压缩包" ""
  !insertmacro RegisterCtxVerb "${EXT}" "FelixZip.02.ExtractHere" "FelixZip：解压到当前文件夹" "--extract-here"
  !insertmacro RegisterCtxVerb "${EXT}" "FelixZip.03.ExtractToFolder" "FelixZip：解压到同名文件夹" "--extract-to-folder"
  !insertmacro RegisterCtxVerb "${EXT}" "FelixZip.04.ExtractSmart" "FelixZip：智能解压" "--extract-smart"
  !insertmacro RegisterCtxVerb "${EXT}" "FelixZip.05.ExtractChoose" "FelixZip：解压到指定文件夹…" "--extract-choose"
  !insertmacro RegisterCtxVerb "${EXT}" "FelixZip.06.Test" "FelixZip：测试压缩包" "--test-archive"
!macroend

!macro UnregisterCtxMenu EXT
  DeleteRegKey HKLM "Software\Classes\SystemFileAssociations\${EXT}\shell\FelixZip"
  !insertmacro UnregisterCtxVerb "${EXT}" "FelixZip.01.Open"
  !insertmacro UnregisterCtxVerb "${EXT}" "FelixZip.02.ExtractHere"
  !insertmacro UnregisterCtxVerb "${EXT}" "FelixZip.03.ExtractToFolder"
  !insertmacro UnregisterCtxVerb "${EXT}" "FelixZip.04.ExtractSmart"
  !insertmacro UnregisterCtxVerb "${EXT}" "FelixZip.05.ExtractChoose"
  !insertmacro UnregisterCtxVerb "${EXT}" "FelixZip.06.Test"
!macroend

!macro RegisterAddArchiveVerb ROOTKEY
  WriteRegStr HKLM "Software\Classes\${ROOTKEY}\shell\FelixZip.AddToArchive" "MUIVerb" "FelixZip：添加到压缩包…"
  WriteRegStr HKLM "Software\Classes\${ROOTKEY}\shell\FelixZip.AddToArchive" "Icon" "$INSTDIR\${APP_EXE},0"
  WriteRegStr HKLM "Software\Classes\${ROOTKEY}\shell\FelixZip.AddToArchive" "MultiSelectModel" "Player"
  WriteRegStr HKLM "Software\Classes\${ROOTKEY}\shell\FelixZip.AddToArchive\command" "" '"$INSTDIR\${APP_EXE}" --add-to-archive "%1"'
!macroend

!macro UnregisterAddArchiveVerb ROOTKEY
  DeleteRegKey HKLM "Software\Classes\${ROOTKEY}\shell\FelixZip.AddToArchive"
!macroend

Section "FelixZip 主程序（必需）" SecMain
  SectionIn RO
  SetRegView 64
  SetShellVarContext all

  SetOutPath "$INSTDIR"
  File /r "payload\*.*"
  WriteUninstaller "$INSTDIR\${UNINST_EXE}"

  CreateDirectory "$SMPROGRAMS\FelixZip"
  CreateShortcut "$SMPROGRAMS\FelixZip\FelixZip.lnk" "$INSTDIR\${APP_EXE}" "" "$INSTDIR\${APP_EXE}" 0
  CreateShortcut "$SMPROGRAMS\FelixZip\卸载 FelixZip.lnk" "$INSTDIR\${UNINST_EXE}" "" "$INSTDIR\${UNINST_EXE}" 0

  ${If} $CreateDesktop == "1"
    CreateShortcut "$DESKTOP\FelixZip.lnk" "$INSTDIR\${APP_EXE}" "" "$INSTDIR\${APP_EXE}" 0
  ${EndIf}

  WriteRegStr HKLM "Software\${APP_NAME}" "InstallDir" "$INSTDIR"
  WriteRegStr HKLM "Software\${APP_NAME}\Capabilities" "ApplicationName" "${APP_NAME}"
  WriteRegStr HKLM "Software\${APP_NAME}\Capabilities" "ApplicationDescription" "FelixZip 压缩文件管理器"
  WriteRegStr HKLM "Software\${APP_NAME}\Capabilities" "ApplicationIcon" "$INSTDIR\${APP_EXE},0"
  WriteRegStr HKLM "Software\RegisteredApplications" "${APP_NAME}" "Software\${APP_NAME}\Capabilities"
  WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\App Paths\${APP_EXE}" "" "$INSTDIR\${APP_EXE}"
  WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\App Paths\${APP_EXE}" "Path" "$INSTDIR"

  !insertmacro RegisterExt ".zip" "FelixZip.zip"
  !insertmacro RegisterExt ".zipx" "FelixZip.zipx"
  !insertmacro RegisterExt ".rar" "FelixZip.rar"
  !insertmacro RegisterExt ".7z" "FelixZip.7z"
  !insertmacro RegisterExt ".tar" "FelixZip.tar"
  !insertmacro RegisterExt ".gz" "FelixZip.gz"
  !insertmacro RegisterExt ".tgz" "FelixZip.tgz"
  !insertmacro RegisterExt ".bz2" "FelixZip.bz2"
  !insertmacro RegisterExt ".xz" "FelixZip.xz"
  !insertmacro RegisterExt ".001" "FelixZip.001"

  !insertmacro RegisterCtxMenu ".zip"
  !insertmacro RegisterCtxMenu ".zipx"
  !insertmacro RegisterCtxMenu ".rar"
  !insertmacro RegisterCtxMenu ".7z"
  !insertmacro RegisterCtxMenu ".tar"
  !insertmacro RegisterCtxMenu ".gz"
  !insertmacro RegisterCtxMenu ".tgz"
  !insertmacro RegisterCtxMenu ".bz2"
  !insertmacro RegisterCtxMenu ".xz"
  !insertmacro RegisterCtxMenu ".001"

  !insertmacro RegisterAddArchiveVerb "*"
  !insertmacro RegisterAddArchiveVerb "Directory"

  WriteRegStr HKLM "${REG_UNINST}" "DisplayName" "${APP_NAME} ${APP_VERSION}"
  WriteRegStr HKLM "${REG_UNINST}" "DisplayVersion" "${APP_VERSION}"
  WriteRegStr HKLM "${REG_UNINST}" "Publisher" "${APP_PUBLISHER}"
  WriteRegStr HKLM "${REG_UNINST}" "DisplayIcon" "$INSTDIR\${APP_EXE},0"
  WriteRegStr HKLM "${REG_UNINST}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKLM "${REG_UNINST}" "UninstallString" '"$INSTDIR\${UNINST_EXE}"'
  WriteRegStr HKLM "${REG_UNINST}" "QuietUninstallString" '"$INSTDIR\${UNINST_EXE}" /S'
  WriteRegDWORD HKLM "${REG_UNINST}" "NoModify" 1
  WriteRegDWORD HKLM "${REG_UNINST}" "NoRepair" 1
  WriteRegDWORD HKLM "${REG_UNINST}" "EstimatedSize" 11000

  System::Call 'shell32::SHChangeNotify(i 0x08000000, i 0, p 0, p 0)'
SectionEnd

Section "Uninstall"
  SetRegView 64
  SetShellVarContext all

  nsExec::ExecToLog 'cmd /c taskkill /F /IM FelixZip.exe /T & taskkill /F /IM FelixZip.Universal.Windows.exe /T & taskkill /F /IM FelixZip.Modern.FileManager.exe /T'

  Delete "$DESKTOP\FelixZip.lnk"
  Delete "$SMPROGRAMS\FelixZip\FelixZip.lnk"
  Delete "$SMPROGRAMS\FelixZip\卸载 FelixZip.lnk"
  RMDir "$SMPROGRAMS\FelixZip"

  DeleteRegKey HKLM "${REG_UNINST}"
  DeleteRegKey HKLM "Software\Microsoft\Windows\CurrentVersion\App Paths\${APP_EXE}"
  DeleteRegValue HKLM "Software\RegisteredApplications" "${APP_NAME}"

  !insertmacro UnregisterExt ".zip" "FelixZip.zip"
  !insertmacro UnregisterExt ".zipx" "FelixZip.zipx"
  !insertmacro UnregisterExt ".rar" "FelixZip.rar"
  !insertmacro UnregisterExt ".7z" "FelixZip.7z"
  !insertmacro UnregisterExt ".tar" "FelixZip.tar"
  !insertmacro UnregisterExt ".gz" "FelixZip.gz"
  !insertmacro UnregisterExt ".tgz" "FelixZip.tgz"
  !insertmacro UnregisterExt ".bz2" "FelixZip.bz2"
  !insertmacro UnregisterExt ".xz" "FelixZip.xz"
  !insertmacro UnregisterExt ".001" "FelixZip.001"

  !insertmacro UnregisterCtxMenu ".zip"
  !insertmacro UnregisterCtxMenu ".zipx"
  !insertmacro UnregisterCtxMenu ".rar"
  !insertmacro UnregisterCtxMenu ".7z"
  !insertmacro UnregisterCtxMenu ".tar"
  !insertmacro UnregisterCtxMenu ".gz"
  !insertmacro UnregisterCtxMenu ".tgz"
  !insertmacro UnregisterCtxMenu ".bz2"
  !insertmacro UnregisterCtxMenu ".xz"
  !insertmacro UnregisterCtxMenu ".001"

  !insertmacro UnregisterAddArchiveVerb "*"
  !insertmacro UnregisterAddArchiveVerb "Directory"

  DeleteRegKey HKLM "Software\${APP_NAME}\Capabilities"
  DeleteRegKey HKLM "Software\${APP_NAME}"

  RMDir /r "$INSTDIR"
  System::Call 'shell32::SHChangeNotify(i 0x08000000, i 0, p 0, p 0)'
SectionEnd