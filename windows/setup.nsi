Unicode True
!include "MUI2.nsh"
!include "x64.nsh"
Name "cqdsraw"
OutFile "dist/cqdsraw-1.0.0-windows-x64-setup.exe"
RequestExecutionLevel user
InstallDir "$LOCALAPPDATA\Programs\cqdsraw"
SetCompressor /SOLID lzma
VIProductVersion "1.0.0.0"
VIAddVersionKey "ProductName" "cqdsraw"
VIAddVersionKey "ProductVersion" "1.0.0"
VIAddVersionKey "FileVersion" "1.0.0"
VIAddVersionKey "FileDescription" "cqdsraw Windows x64 Setup"
VIAddVersionKey "LegalCopyright" "cqdsraw"
!define MUI_ICON "icon.ico"
!define MUI_UNICON "icon.ico"
!define MUI_FINISHPAGE_RUN "$INSTDIR\cqdsraw.exe"
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "SimpChinese"
!insertmacro MUI_LANGUAGE "English"
!define KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\cqdsraw"
Function .onInit
  ${IfNot} ${RunningX64}
    MessageBox MB_ICONSTOP "Windows x64 is required."
    Abort
  ${EndIf}
FunctionEnd
Section
  SetShellVarContext current
  SetOutPath "$INSTDIR"
  File /r "dist/cqdsraw/*"
  WriteUninstaller "$INSTDIR\Uninstall.exe"
  CreateShortcut "$SMPROGRAMS\cqdsraw.lnk" "$INSTDIR\cqdsraw.exe"
  WriteRegStr HKCU "${KEY}" "DisplayName" "cqdsraw"
  WriteRegStr HKCU "${KEY}" "DisplayVersion" "1.0.0"
  WriteRegStr HKCU "${KEY}" "DisplayIcon" "$INSTDIR\cqdsraw.exe"
  WriteRegStr HKCU "${KEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
  WriteRegDWORD HKCU "${KEY}" "NoModify" 1
  WriteRegDWORD HKCU "${KEY}" "NoRepair" 1
SectionEnd
Section "Uninstall"
  SetShellVarContext current
  Delete "$SMPROGRAMS\cqdsraw.lnk"
  DeleteRegKey HKCU "${KEY}"
  Delete "$INSTDIR\cqdsraw.exe"
  Delete "$INSTDIR\Usage.txt"
  Delete "$INSTDIR\Licenses\COPYRIGHT"
  Delete "$INSTDIR\Licenses\LICENSE"
  Delete "$INSTDIR\Licenses\LICENSE.CDDL"
  Delete "$INSTDIR\Licenses\LICENSE.md"
  Delete "$INSTDIR\Licenses\LLVM-MinGW.txt"
  Delete "$INSTDIR\Licenses\NOTICE.txt"
  Delete "$INSTDIR\Licenses\README.ijg"
  Delete "$INSTDIR\Licenses\LibRaw-0.22.3.tar.gz"
  RMDir "$INSTDIR\Licenses"
  Delete "$INSTDIR\Uninstall.exe"
  RMDir "$INSTDIR"
SectionEnd
