Unicode True
!include "LogicLib.nsh"

Name "PTLand Launcher"
OutFile "${OUT_FILE}"
Icon "${ICON_FILE}"
RequestExecutionLevel user
AutoCloseWindow true
ShowInstDetails nevershow
SetCompressor /SOLID lzma

Section
  StrCpy $0 "$LOCALAPPDATA\PTLandLauncher\runtime"
  StrCpy $1 "$LOCALAPPDATA\PTLandLauncher\data"
  CreateDirectory "$1"

  ClearErrors
  FileOpen $2 "$0\build-id.txt" r
  IfErrors extract
  FileRead $2 $3
  FileClose $2
  ${If} $3 == "${BUILD_ID}"
    Goto launch
  ${EndIf}

extract:
  RMDir /r "$0"
  SetOutPath "$0"
  File /r "${DIST_DIR}\*.*"
  FileOpen $2 "$0\build-id.txt" w
  FileWrite $2 "${BUILD_ID}"
  FileClose $2

launch:
  SetOutPath "$1"
  Exec '"$0\prismlauncher.exe" -d "$1"'
SectionEnd
