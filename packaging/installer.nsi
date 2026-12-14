; monco-fx Windows installer (NSIS 3). Build:
;   makensis -DVERSION=0.2.0 -DBIN=../bin -DOUTFILE=../release/monco-fx-setup-windows-x64.exe packaging/installer.nsi
Unicode true
!include "MUI2.nsh"
!include "x64.nsh"
!include "Sections.nsh"

!ifndef VERSION
  !define VERSION "0.0.0"
!endif
!ifndef NUMVER
  !define NUMVER "${VERSION}"
!endif
!ifndef BIN
  !define BIN "..\bin"
!endif
!ifndef OUTFILE
  !define OUTFILE "monco-fx-setup-windows-x64.exe"
!endif
!define UNINST_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\monco-fx"

Name "monco-fx ${VERSION}"
OutFile "${OUTFILE}"
InstallDir "$PROGRAMFILES64\monco-fx"
RequestExecutionLevel admin
SetCompressor /SOLID lzma
BrandingText "monco-fx ${VERSION} · MIT"
VIProductVersion "${NUMVER}.0"
VIAddVersionKey "ProductName" "monco-fx"
VIAddVersionKey "CompanyName" "monco"
VIAddVersionKey "LegalCopyright" "(c) 2026 David Ferreira Marques, MIT License"
VIAddVersionKey "FileDescription" "monco-fx audio plugins installer"
VIAddVersionKey "FileVersion" "${NUMVER}"
VIAddVersionKey "ProductVersion" "${VERSION}"

!define MUI_ABORTWARNING
!define MUI_COMPONENTSPAGE_SMALLDESC
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "..\LICENSE"
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"
!insertmacro MUI_LANGUAGE "Portuguese"

!macro PLUGIN_FORMATS NAME
  Section "VST3" sec_${NAME}_vst3
    SetOutPath "$COMMONFILES64\VST3\${NAME}.vst3\Contents\x86_64-win"
    File "${BIN}\${NAME}.vst3\Contents\x86_64-win\${NAME}.vst3"
  SectionEnd
  Section "CLAP" sec_${NAME}_clap
    SetOutPath "$COMMONFILES64\CLAP"
    File "${BIN}\${NAME}.clap"
  SectionEnd
  Section /o "VST2 (legacy)" sec_${NAME}_vst2
    SetOutPath "$PROGRAMFILES64\VSTPlugins\monco"
    File "${BIN}\${NAME}-vst.dll"
  SectionEnd
!macroend

SectionGroup /e "Pedalboard - every pedal on one board" grp_board
  !insertmacro PLUGIN_FORMATS "Pedalboard"
SectionGroupEnd
SectionGroup /e "Kappa Hybrid 60 - guitar preamp" grp_kappa
  !insertmacro PLUGIN_FORMATS "KappaHybrid60"
SectionGroupEnd
SectionGroup /e "Valve Channel - valve mic pre + EQ" grp_valve
  !insertmacro PLUGIN_FORMATS "ValveChannel"
SectionGroupEnd
SectionGroup /e "Green Ringer - octave-up fuzz" grp_green
  !insertmacro PLUGIN_FORMATS "GreenRinger"
SectionGroupEnd
SectionGroup /e "Kerf Comp - compressor" grp_kcomp
  !insertmacro PLUGIN_FORMATS "KerfComp"
SectionGroupEnd
SectionGroup /e "Kerf Drive - overdrive" grp_kdrive
  !insertmacro PLUGIN_FORMATS "KerfDrive"
SectionGroupEnd
SectionGroup /e "Kerf Bits - bit crusher" grp_kbits
  !insertmacro PLUGIN_FORMATS "KerfBits"
SectionGroupEnd
SectionGroup /e "Kerf Reverb - room and hall" grp_kreverb
  !insertmacro PLUGIN_FORMATS "KerfReverb"
SectionGroupEnd

Section "-common"
  ${If} ${RunningX64}
    SetRegView 64
  ${EndIf}
  SetOutPath "$INSTDIR"
  File "..\LICENSE"
  File "INSTALL.txt"
  File "THIRD_PARTY_NOTICES.txt"
  WriteUninstaller "$INSTDIR\Uninstall monco-fx.exe"
  WriteRegStr HKLM "${UNINST_KEY}" "DisplayName" "monco-fx ${VERSION}"
  WriteRegStr HKLM "${UNINST_KEY}" "DisplayVersion" "${VERSION}"
  WriteRegStr HKLM "${UNINST_KEY}" "Publisher" "monco"
  WriteRegStr HKLM "${UNINST_KEY}" "URLInfoAbout" "https://github.com/dferreiramarques/monco-fx"
  WriteRegStr HKLM "${UNINST_KEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKLM "${UNINST_KEY}" "UninstallString" '"$INSTDIR\Uninstall monco-fx.exe"'
  WriteRegDWORD HKLM "${UNINST_KEY}" "NoModify" 1
  WriteRegDWORD HKLM "${UNINST_KEY}" "NoRepair" 1
SectionEnd

Function .onInit
  ${IfNot} ${RunningX64}
    MessageBox MB_ICONSTOP "monco-fx needs 64-bit Windows."
    Abort
  ${EndIf}
  SetRegView 64
FunctionEnd

!macro UNINSTALL_PLUGIN NAME
  RMDir /r "$COMMONFILES64\VST3\${NAME}.vst3"
  Delete "$COMMONFILES64\CLAP\${NAME}.clap"
  Delete "$PROGRAMFILES64\VSTPlugins\monco\${NAME}-vst.dll"
!macroend

Section "Uninstall"
  SetRegView 64
  !insertmacro UNINSTALL_PLUGIN "Pedalboard"
  !insertmacro UNINSTALL_PLUGIN "KappaHybrid60"
  !insertmacro UNINSTALL_PLUGIN "ValveChannel"
  !insertmacro UNINSTALL_PLUGIN "GreenRinger"
  !insertmacro UNINSTALL_PLUGIN "KerfComp"
  !insertmacro UNINSTALL_PLUGIN "KerfDrive"
  !insertmacro UNINSTALL_PLUGIN "KerfBits"
  !insertmacro UNINSTALL_PLUGIN "KerfReverb"
  RMDir "$PROGRAMFILES64\VSTPlugins\monco"
  Delete "$INSTDIR\LICENSE"
  Delete "$INSTDIR\INSTALL.txt"
  Delete "$INSTDIR\THIRD_PARTY_NOTICES.txt"
  Delete "$INSTDIR\Uninstall monco-fx.exe"
  RMDir "$INSTDIR"
  DeleteRegKey HKLM "${UNINST_KEY}"
SectionEnd
