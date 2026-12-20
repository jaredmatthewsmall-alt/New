; Pillar installer: installs for the current user (no admin needed), makes Desktop and
; Start menu shortcuts with the Pillar icon, registers .pillar playlists and .pillarpack files, adds an uninstaller.
; Build:  makensis -DVERSION=1.3.1 packaging\installer.nsi   (after build-windows.ps1 has filled dist\Pillar)

Unicode true
!ifndef VERSION
  !define VERSION "1.3.1"
!endif
!define APP "Pillar"
!define EXE "Pillar.exe"
!define UNINST_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\Pillar"
!define SRC "..\dist\Pillar"

Name "${APP}"
OutFile "..\dist\Pillar-Setup-${VERSION}.exe"
InstallDir "$LOCALAPPDATA\Programs\Pillar"
InstallDirRegKey HKCU "Software\Pillar" "InstallDir"
RequestExecutionLevel user
SetCompressor /SOLID lzma
BrandingText "Pillar ${VERSION}"
VIProductVersion "${VERSION}.0"
VIAddVersionKey /LANG=1033 "ProductName" "Pillar"
VIAddVersionKey /LANG=1033 "FileDescription" "Pillar Setup"
VIAddVersionKey /LANG=1033 "FileVersion" "${VERSION}"
VIAddVersionKey /LANG=1033 "ProductVersion" "${VERSION}"
VIAddVersionKey /LANG=1033 "LegalCopyright" ""

!include "MUI2.nsh"
!include "Sections.nsh"
!include "FileFunc.nsh"
!define MUI_ICON "..\resources\icon.ico"
!define MUI_UNICON "..\resources\icon.ico"
!define MUI_HEADERIMAGE
!define MUI_HEADERIMAGE_RIGHT
!define MUI_HEADERIMAGE_BITMAP "installerHeader.bmp"
!define MUI_HEADERIMAGE_UNBITMAP "installerHeader.bmp"
!define MUI_WELCOMEFINISHPAGE_BITMAP "installerSidebar.bmp"
!define MUI_UNWELCOMEFINISHPAGE_BITMAP "installerSidebar.bmp"
!define MUI_ABORTWARNING
!define MUI_FINISHPAGE_RUN "$INSTDIR\${EXE}"
!define MUI_LANGDLL_REGISTRY_ROOT HKCU
!define MUI_LANGDLL_REGISTRY_KEY "Software\Pillar"
!define MUI_LANGDLL_REGISTRY_VALUENAME "InstallerLanguage"

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

!insertmacro MUI_LANGUAGE "English"
!insertmacro MUI_LANGUAGE "Korean"
!insertmacro MUI_LANGUAGE "Japanese"
!insertmacro MUI_RESERVEFILE_LANGDLL

LangString SecMoreBibles ${LANG_ENGLISH} "More Bibles"
LangString SecMoreBibles ${LANG_KOREAN} "추가 성경"
LangString SecMoreBibles ${LANG_JAPANESE} "その他の聖書"
LangString SecMoreBiblesDesc ${LANG_ENGLISH} "Public-domain and openly licensed translations in English, Spanish, Portuguese, Latin and other languages. Tick the ones you want; you can also add them later in Pillar (Bible panel ▸ translation list ▸ Get more Bibles…)."
LangString SecMoreBiblesDesc ${LANG_KOREAN} "영어, 스페인어, 포르투갈어, 라틴어 등의 퍼블릭 도메인 및 공개 라이선스 번역본입니다. 원하는 것을 선택하세요. 나중에 Pillar에서도 추가할 수 있습니다 (성경 패널 ▸ 번역본 목록 ▸ 성경 더 받기…)."
LangString SecMoreBiblesDesc ${LANG_JAPANESE} "英語、スペイン語、ポルトガル語、ラテン語などのパブリックドメインおよびオープンライセンスの翻訳です。必要なものを選んでください。あとで Pillar からも追加できます(聖書パネル ▸ 翻訳の一覧 ▸ ほかの聖書を入手…)。"
LangString SecMainDesc ${LANG_ENGLISH} "Pillar with the KJV, Korean (개역한글) and Japanese (口語訳) Bibles."
LangString SecMainDesc ${LANG_KOREAN} "Pillar와 KJV, 개역한글, 口語訳 성경."
LangString SecMainDesc ${LANG_JAPANESE} "Pillar と KJV、개역한글、口語訳の聖書。"

Function un.onInit
  !insertmacro MUI_UNGETLANGUAGE
FunctionEnd

Section "Pillar" SecMain
  SectionIn RO
  ; An update started from Pillar (/RELAUNCH): give Pillar a moment to save and close by itself
  ${GetParameters} $R0
  ClearErrors
  ${GetOptions} $R0 "/RELAUNCH" $R1
  IfErrors +2 0
    Sleep 2500
  ; Close a running copy so its files can be replaced
  nsExec::Exec 'taskkill /F /IM "${EXE}" /T'
  Sleep 500
  SetOutPath "$INSTDIR"
  File /r /x optional "${SRC}\*.*"
  File "/oname=Pillar.ico" "..\resources\icon.ico"

  ; Shortcuts with the Pillar icon
  CreateShortcut "$DESKTOP\Pillar.lnk" "$INSTDIR\${EXE}" "" "$INSTDIR\Pillar.ico" 0 SW_SHOWNORMAL "" "Pillar"
  CreateShortcut "$SMPROGRAMS\Pillar.lnk" "$INSTDIR\${EXE}" "" "$INSTDIR\Pillar.ico" 0 SW_SHOWNORMAL "" "Pillar"

  ; .pillar playlists open in Pillar and show the Pillar icon
  WriteRegStr HKCU "Software\Classes\.pillar" "" "Pillar.Playlist"
  WriteRegStr HKCU "Software\Classes\Pillar.Playlist" "" "Pillar playlist"
  WriteRegStr HKCU "Software\Classes\Pillar.Playlist\DefaultIcon" "" "$INSTDIR\Pillar.ico,0"
  WriteRegStr HKCU "Software\Classes\Pillar.Playlist\shell\open\command" "" '"$INSTDIR\${EXE}" "%1"'
  ; .pillarpack files (songs, presentations and themes shared by another Pillar user) open in Pillar too
  WriteRegStr HKCU "Software\Classes\.pillarpack" "" "Pillar.Pack"
  WriteRegStr HKCU "Software\Classes\Pillar.Pack" "" "Pillar songs and themes"
  WriteRegStr HKCU "Software\Classes\Pillar.Pack\DefaultIcon" "" "$INSTDIR\Pillar.ico,0"
  WriteRegStr HKCU "Software\Classes\Pillar.Pack\shell\open\command" "" '"$INSTDIR\${EXE}" "%1"'

  ; Apps & features entry
  WriteUninstaller "$INSTDIR\Uninstall Pillar.exe"
  WriteRegStr HKCU "Software\Pillar" "InstallDir" "$INSTDIR"
  WriteRegStr HKCU "${UNINST_KEY}" "DisplayName" "Pillar"
  WriteRegStr HKCU "${UNINST_KEY}" "DisplayIcon" "$INSTDIR\Pillar.ico"
  WriteRegStr HKCU "${UNINST_KEY}" "DisplayVersion" "${VERSION}"
  WriteRegStr HKCU "${UNINST_KEY}" "Publisher" "Pillar"
  WriteRegStr HKCU "${UNINST_KEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKCU "${UNINST_KEY}" "UninstallString" '"$INSTDIR\Uninstall Pillar.exe"'
  WriteRegDWORD HKCU "${UNINST_KEY}" "NoModify" 1
  WriteRegDWORD HKCU "${UNINST_KEY}" "NoRepair" 1
  WriteRegDWORD HKCU "${UNINST_KEY}" "EstimatedSize" 150000

  ; Tell Explorer to refresh icons
  System::Call 'shell32::SHChangeNotify(i 0x08000000, i 0, p 0, p 0)'
SectionEnd

; Optional Bibles, each a tick box under "More Bibles" (unticked removes it from an existing copy)
!include "optional-bibles.nsh"

; (after the sections, so it knows their names)
Function .onInit
  !insertmacro MUI_LANGDLL_DISPLAY
  ; Updating a copy keeps the Bibles it has ticked
  !insertmacro OptionalBiblesInit
FunctionEnd

Function .onInstSuccess
  !insertmacro OptionalBiblesDone
  ; Updated from inside Pillar: open the new Pillar
  ${GetParameters} $R0
  ClearErrors
  ${GetOptions} $R0 "/RELAUNCH" $R1
  IfErrors +2 0
    Exec '"$INSTDIR\${EXE}"'
FunctionEnd

!insertmacro MUI_FUNCTION_DESCRIPTION_BEGIN
  !insertmacro MUI_DESCRIPTION_TEXT ${SecMain} $(SecMainDesc)
  !insertmacro OptionalBiblesDescriptions
!insertmacro MUI_FUNCTION_DESCRIPTION_END

Section "Uninstall"
  nsExec::Exec 'taskkill /F /IM "${EXE}" /T'
  Sleep 500
  Delete "$DESKTOP\Pillar.lnk"
  Delete "$SMPROGRAMS\Pillar.lnk"
  RMDir /r "$INSTDIR"
  DeleteRegKey HKCU "Software\Classes\Pillar.Playlist"
  DeleteRegKey HKCU "Software\Classes\Pillar.Pack"
  ReadRegStr $0 HKCU "Software\Classes\.pillarpack" ""
  StrCmp $0 "Pillar.Pack" 0 +2
    DeleteRegKey HKCU "Software\Classes\.pillarpack"
  ReadRegStr $0 HKCU "Software\Classes\.pillar" ""
  StrCmp $0 "Pillar.Playlist" 0 +2
    DeleteRegKey HKCU "Software\Classes\.pillar"
  DeleteRegKey HKCU "${UNINST_KEY}"
  DeleteRegKey HKCU "Software\Pillar"
  ; Songs, playlists and settings in %APPDATA%\Pillar are kept
  System::Call 'shell32::SHChangeNotify(i 0x08000000, i 0, p 0, p 0)'
SectionEnd
