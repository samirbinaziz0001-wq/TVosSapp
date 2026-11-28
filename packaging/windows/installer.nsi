; TVosSapp Windows Installer Script (NSIS)
!include "MUI2.nsh"

Name "TVosSapp"
OutFile "TVosSapp-Setup.exe"
Unicode True
InstallDir "$PROGRAMFILES64\TVosSapp"
InstallDirRegKey HKLM "Software\TVosSapp" "Install_Dir"
RequestExecutionLevel admin

!define MUI_ABORTWARNING
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"

Section "TVosSapp Core" SecMain
    SetOutPath "$INSTDIR"
    File /r "dist\*.*"

    WriteRegStr HKLM "Software\TVosSapp" "Install_Dir" "$INSTDIR"
    WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\TVosSapp" "DisplayName" "TVosSapp (Native C++ TV OS)"
    WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\TVosSapp" "UninstallString" '"$INSTDIR\uninstall.exe"'
    WriteUninstaller "$INSTDIR\uninstall.exe"

    CreateDirectory "$SMPROGRAMS\TVosSapp"
    CreateShortCut "$SMPROGRAMS\TVosSapp\TVosSapp.lnk" "$INSTDIR\TVosSapp.exe"
    CreateShortCut "$DESKTOP\TVosSapp.lnk" "$INSTDIR\TVosSapp.exe"
SectionEnd

Section "Uninstall"
    Delete "$DESKTOP\TVosSapp.lnk"
    RMDir /r "$SMPROGRAMS\TVosSapp"
    RMDir /r "$INSTDIR"
    DeleteRegKey HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\TVosSapp"
    DeleteRegKey HKLM "Software\TVosSapp"
SectionEnd
