; FreqHunter Windows NSIS Installer
;
; This script generates a standard Windows installer for FreqHunter plugin.
; It installs plugin formats (VST3, AAX) to the appropriate DAW plugin directories
; and provides an uninstall option.
;
; Usage: makensis FreqHunter.nsi
; Output: FreqHunter-<version>-win64.exe

!include "MUI2.nsh"

; ===== CONFIGURATION =====
!define VERSION "0.4.0"
!define APPNAME "FreqHunter"
!define APPDIR "$PROGRAMFILES64\FreqHunter"
!define OUTFILE "FreqHunter-${VERSION}-win64.exe"

; ===== INSTALLER PAGES =====
Name "${APPNAME} ${VERSION}"
OutFile "${OUTFILE}"
InstallDir "${APPDIR}"
ShowInstDetails show
ShowUninstDetails show

; MUI Settings
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_LANGUAGE "English"

; ===== INSTALLER SECTION =====
Section "Install"
    SetOutPath "${APPDIR}"

    ; Copy plugin binaries (provided by CPack/CMake build tree).
    ; These are placed by CMake's install() rules into the install staging directory.
    File /r "build\FreqHunter_artefacts\Release\VST3\*"
    File /r "build\FreqHunter_artefacts\Release\AAX\*"

    ; Copy documentation.
    File "README.md"

    ; Register uninstaller.
    WriteUninstaller "$APPDIR\Uninstall.exe"

    ; Add Start Menu shortcut.
    CreateDirectory "$SMPROGRAMS\${APPNAME}"
    CreateShortCut "$SMPROGRAMS\${APPNAME}\Uninstall.lnk" "$APPDIR\Uninstall.exe" "" "$APPDIR\Uninstall.exe" 0

    ; Notify DAWs of newly installed plugins (restart required).
    DetailPrint "FreqHunter installed successfully!"
    DetailPrint "Please restart your DAW to scan for the new plugin."
SectionEnd

; ===== UNINSTALLER SECTION =====
Section "Uninstall"
    RMDir /r "${APPDIR}"
    RMDir /r "$SMPROGRAMS\${APPNAME}"
SectionEnd
