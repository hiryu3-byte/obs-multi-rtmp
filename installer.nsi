OutFile "obs-multi-rtmp-setup.exe"

; PLUGIN_SOURCE_DIR is the installed plugin folder, laid out for OBS Studio 33+:
;   obs-multi-rtmp\obs-multi-rtmp.dll
;   obs-multi-rtmp\data\...
!ifndef PLUGIN_SOURCE_DIR
    !define PLUGIN_SOURCE_DIR "release\Release\obs-multi-rtmp"
!endif

!define PLUGIN_NAME "obs-multi-rtmp"

Unicode true
RequestExecutionLevel user

SetDatablockOptimize on
SetCompress auto
SetCompressor /SOLID lzma

Name "${PLUGIN_NAME}"
Caption "Multiple RTMP Output Plugin for OBS Studio"
Icon "${NSISDIR}\Contrib\Graphics\Icons\win-install.ico"

Var /Global DefInstDir
Var /Global PluginDir

Function .onInit
    ReadEnvStr $0 "ALLUSERSPROFILE"
    StrCpy $DefInstDir "$0\obs-studio\plugins"
    StrCpy $PluginDir "$DefInstDir\${PLUGIN_NAME}"
    StrCpy $INSTDIR "$DefInstDir"

    IfFileExists "$PluginDir\*.*" AskUninst DontAskUninst
    AskUninst:
        MessageBox MB_YESNO|MB_ICONQUESTION "${PLUGIN_NAME} is already installed.$\r$\n$\r$\nYes = install / update$\r$\nNo = uninstall" IDYES NotDoUninst IDNO DoUninst
    DoUninst:
        ; Remove only this plugin's folder, never the shared plugins folder.
        RMDir /r "$PluginDir"
        MessageBox MB_OK|MB_ICONINFORMATION "${PLUGIN_NAME} has been removed."
        Quit
    NotDoUninst:
    DontAskUninst:
FunctionEnd

Function onDirPageLeave
    StrCmp "$INSTDIR" "$DefInstDir" DirNotModified DirModified
    DirModified:
        MessageBox MB_OK|MB_ICONSTOP "Please don't change the install directory."
        Abort
    DirNotModified:
FunctionEnd

Page directory "" "" onDirPageLeave
Page instfiles

Section
    ; Clean out the pre-OBS-33 layout (bin\64bit\) so OBS doesn't see a stale legacy copy.
    RMDir /r "$PluginDir\bin"
    Delete "$PluginDir\${PLUGIN_NAME}.dll"
    Delete "$PluginDir\${PLUGIN_NAME}.pdb"

    SetOutPath "$INSTDIR"
    File /r "${PLUGIN_SOURCE_DIR}"
SectionEnd
