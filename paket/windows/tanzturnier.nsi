; NSIS-Installer für das von bauen.ps1 erzeugte, bereits deployte Paket.
; Aufruf aus PowerShell:
;   makensis /DAPP_DIR=... /DOUT_FILE=... paket/windows/tanzturnier.nsi

Unicode true
RequestExecutionLevel admin
InstallDir "$PROGRAMFILES64\Tanzturnier"
InstallDirRegKey HKLM "Software\Tanzturnier" "InstallDir"

!ifndef APP_DIR
  !error "APP_DIR fehlt"
!endif
!ifndef OUT_FILE
  !error "OUT_FILE fehlt"
!endif

!ifdef SIGNIEREN
  !uninstfinalize '"${POWERSHELL}" -NoProfile -ExecutionPolicy Bypass -File "${SIGNIEREN}" "%1"' = 0
!endif

Name "Tanzturnier"
OutFile "${OUT_FILE}"

PageEx directory
  DirText "Wählen Sie den Installationsordner für Tanzturnier."
PageExEnd
Page instfiles
UninstPage uninstConfirm
UninstPage instfiles

Section "Tanzturnier" SEC_MAIN
  ; Verknüpfungen immer für alle Benutzer (öffentlicher Desktop/Startmenü), auch wenn
  ; der Installer mit einem anderen Administratorkonto angehoben wurde.
  SetShellVarContext all
  ; Vorhandene Installation zuerst sauber entfernen (auch andere Architektur oder
  ; andere Version): deren Deinstallationsprogramm still ausführen und abwarten.
  ; Nur wenn dort wirklich ein Uninstall.exe von Tanzturnier liegt - nie blind
  ; einen Ordner löschen, den jemand als Installationsziel gewählt hat.
  ReadRegStr $0 HKLM "Software\Tanzturnier" "InstallDir"
  StrCmp $0 "" +1 +2
    StrCpy $0 "$INSTDIR"
  IfFileExists "$0\Uninstall.exe" 0 alt_fertig
    DetailPrint "Entferne vorhandene Installation in $0"
    ExecWait '"$0\Uninstall.exe" /S _?=$0'
    Delete "$0\Uninstall.exe"
    RMDir "$0"
  alt_fertig:
  SetOutPath "$INSTDIR"
  ; Ganzer Programmordner: Qt-DLLs, OpenSSL und libcurl/libssh2 (Hochladen) liegen darin.
  File /r "${APP_DIR}\*"
  WriteRegStr HKLM "Software\Tanzturnier" "InstallDir" "$INSTDIR"
  WriteUninstaller "$INSTDIR\Uninstall.exe"
  CreateDirectory "$SMPROGRAMS\Tanzturnier"
  CreateShortCut "$SMPROGRAMS\Tanzturnier\Tanzturnier.lnk" "$INSTDIR\tanzturnier.exe"
  CreateShortCut "$SMPROGRAMS\Tanzturnier\Tanzturnier Check-in.lnk" "$INSTDIR\Tanzturnier Check-in.exe"
  CreateShortCut "$DESKTOP\Tanzturnier.lnk" "$INSTDIR\tanzturnier.exe"
SectionEnd

Section "Uninstall"
  SetShellVarContext all
  Delete "$DESKTOP\Tanzturnier.lnk"
  Delete "$SMPROGRAMS\Tanzturnier\Tanzturnier.lnk"
  Delete "$SMPROGRAMS\Tanzturnier\Tanzturnier Check-in.lnk"
  RMDir "$SMPROGRAMS\Tanzturnier"
  Delete "$INSTDIR\Uninstall.exe"
  RMDir /r "$INSTDIR"
  DeleteRegKey HKLM "Software\Tanzturnier"
SectionEnd
