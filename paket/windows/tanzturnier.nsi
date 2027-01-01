; NSIS-Installer für das von bauen.ps1 erzeugte, bereits deployte Paket.
; Aufruf aus PowerShell:
;   makensis /DAPP_DIR=... /DOUT_FILE=... paket/windows/tanzturnier.nsi

Unicode true
!include "LogicLib.nsh"
!include "StrFunc.nsh"
${StrStr}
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

; Der Installationsordner gehört dem Programm allein: Beim Deinstallieren und bei jedem Update wird er ganz gelöscht.
PageEx directory
  DirText "Wählen Sie den Installationsordner für Tanzturnier. Bitte keinen Ordner mit eigenen Dateien: Updates löschen ihn vollständig."
  PageCallbacks "" "" OrdnerPruefen
PageExEnd
Page instfiles
UninstallText "Der folgende Ordner wird vollständig gelöscht, auch eigene Dateien darin. Veranstaltungen unter „Dokumente“ bleiben erhalten."
UninstPage uninstConfirm
UninstPage instfiles

; Ordner mit fremdem Inhalt: in einen eigenen Unterordner installieren.
Function EigenerOrdner
  ${If} ${FileExists} "$INSTDIR\*.*"
  ${AndIfNot} ${FileExists} "$INSTDIR\tanzturnier.exe"
    FindFirst $1 $2 "$INSTDIR\*.*"
    ${DoWhile} $2 != ""
      ${If} $2 != "."
      ${AndIf} $2 != ".."
        ${ExitDo}
      ${EndIf}
      FindNext $1 $2
    ${Loop}
    FindClose $1
    ${If} $2 != ""
      StrCpy $INSTDIR "$INSTDIR\Tanzturnier"
    ${EndIf}
  ${EndIf}
FunctionEnd

Function OrdnerPruefen
  StrCpy $3 $INSTDIR
  Call EigenerOrdner
  ${If} $3 != $INSTDIR
    MessageBox MB_OKCANCEL|MB_ICONINFORMATION "In „$3“ liegen schon andere Dateien. Tanzturnier wird deshalb in den Unterordner „$INSTDIR“ installiert." IDOK weiter
    StrCpy $INSTDIR $3
    Abort
    weiter:
  ${EndIf}
FunctionEnd

; Läuft das Programm in $0 noch? Dann ließe das Löschen gesperrte Dateien liegen, und es entstünde eine gemischte
; Installation. Die Datei eines laufenden Programms lässt sich nicht zum Schreiben öffnen. Kurz warten, dann fragen;
; still (/S) bricht es ab. Verändert $1 und $2.
!macro ProgrammBeendet un
Function ${un}ProgrammBeendet
  StrCpy $1 0
  ${DoWhile} ${FileExists} "$0\tanzturnier.exe"
    ClearErrors
    FileOpen $2 "$0\tanzturnier.exe" a
    ${IfNot} ${Errors}
      FileClose $2
      ${ExitDo}
    ${EndIf}
    IntOp $1 $1 + 1
    ${If} $1 >= 10
      MessageBox MB_RETRYCANCEL|MB_ICONEXCLAMATION "Tanzturnier läuft noch, oder die Datei „$0\tanzturnier.exe“ ist gesperrt. Bitte alle Fenster von Tanzturnier schließen, auch den Check-in, und dann „Wiederholen“ wählen." /SD IDCANCEL IDRETRY +2
      Abort "Abgebrochen, weil Tanzturnier noch läuft. Es wurde nichts geändert."
    ${EndIf}
    Sleep 500
  ${Loop}
FunctionEnd
!macroend
!insertmacro ProgrammBeendet ""
!insertmacro ProgrammBeendet "un."

!define APPS_SCHLUESSEL "Software\Microsoft\Windows\CurrentVersion\Uninstall\Tanzturnier"

Section "Tanzturnier" SEC_MAIN
  ; Verknüpfungen immer für alle Benutzer (öffentlicher Desktop/Startmenü), auch wenn
  ; der Installer mit einem anderen Administratorkonto angehoben wurde.
  SetShellVarContext all
  ; Vorhandene Installation zuerst sauber entfernen (auch andere Architektur oder
  ; andere Version): deren Deinstallationsprogramm still ausführen und abwarten.
  ; Nur wenn dort wirklich ein Uninstall.exe von Tanzturnier liegt - nie blind
  ; einen Ordner löschen, den jemand als Installationsziel gewählt hat.
  Call EigenerOrdner ; auch ohne Ordnerseite (/S), vor dem Entfernen
  StrCpy $0 "$INSTDIR"
  Call ProgrammBeendet
  ReadRegStr $0 HKLM "Software\Tanzturnier" "InstallDir"
  StrCmp $0 "" +1 +2
    StrCpy $0 "$INSTDIR"
  Call ProgrammBeendet
  IfFileExists "$0\Uninstall.exe" 0 alt_fertig
    ; Das löscht den ganzen Ordner. Unter „Programme“ legt niemand eigene Dateien ab, anderswo erst fragen.
    ; Ohne /SD, damit die Frage auch beim stillen Update aus dem Programm erscheint.
    ${StrStr} $1 "$0\" "$PROGRAMFILES64\"
    ${StrStr} $2 "$0\" "$PROGRAMFILES32\"
    ${If} $1 == ""
    ${AndIf} $2 == ""
      MessageBox MB_YESNO|MB_ICONEXCLAMATION|MB_DEFBUTTON2 "Tanzturnier ist in „$0“ installiert. Dieser Ordner wird jetzt vollständig gelöscht und neu angelegt, auch eigene Dateien darin. Liegen dort eigene Dateien, bitte erst sichern.$\r$\n$\r$\nJetzt fortfahren?" IDYES loeschen
      Abort "Abgebrochen. Es wurde nichts geändert."
      loeschen:
    ${EndIf}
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
  ; Eintrag unter „Einstellungen → Apps“, sonst lässt sich das Programm dort nicht deinstallieren.
  WriteRegStr HKLM "${APPS_SCHLUESSEL}" "DisplayName" "Tanzturnier"
  WriteRegStr HKLM "${APPS_SCHLUESSEL}" "DisplayIcon" "$INSTDIR\tanzturnier.exe"
  WriteRegStr HKLM "${APPS_SCHLUESSEL}" "Publisher" "Tanzturnier"
  WriteRegStr HKLM "${APPS_SCHLUESSEL}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKLM "${APPS_SCHLUESSEL}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
  WriteRegStr HKLM "${APPS_SCHLUESSEL}" "QuietUninstallString" '"$INSTDIR\Uninstall.exe" /S'
  WriteRegDWORD HKLM "${APPS_SCHLUESSEL}" "NoModify" 1
  WriteRegDWORD HKLM "${APPS_SCHLUESSEL}" "NoRepair" 1
  CreateDirectory "$SMPROGRAMS\Tanzturnier"
  CreateShortCut "$SMPROGRAMS\Tanzturnier\Tanzturnier.lnk" "$INSTDIR\tanzturnier.exe"
  CreateShortCut "$SMPROGRAMS\Tanzturnier\Tanzturnier Check-in.lnk" "$INSTDIR\Tanzturnier Check-in.exe"
  CreateShortCut "$DESKTOP\Tanzturnier.lnk" "$INSTDIR\tanzturnier.exe"
  ; Arbeitsplätze, Tablets und Anzeigen verbinden sich mit diesem Rechner. Ohne Regel fragt Windows beim ersten Start, bevor
  ; das Programm etwas dazu sagen kann. Nur private und Domänennetze; in öffentlichen fragt Windows weiter. Von Hand
  ; angelegte Regeln bleiben unberührt.
  nsExec::ExecToLog '"$SYSDIR\netsh.exe" advfirewall firewall delete rule name="Tanzturnier (Installer)"'
  Pop $0
  nsExec::ExecToLog '"$SYSDIR\netsh.exe" advfirewall firewall add rule name="Tanzturnier (Installer)" dir=in action=allow program="$INSTDIR\tanzturnier.exe" enable=yes profile=private,domain'
  Pop $0
SectionEnd

Section "Uninstall"
  SetShellVarContext all
  StrCpy $0 "$INSTDIR"
  Call un.ProgrammBeendet
  Delete "$DESKTOP\Tanzturnier.lnk"
  Delete "$SMPROGRAMS\Tanzturnier\Tanzturnier.lnk"
  Delete "$SMPROGRAMS\Tanzturnier\Tanzturnier Check-in.lnk"
  RMDir "$SMPROGRAMS\Tanzturnier"
  nsExec::ExecToLog '"$SYSDIR\netsh.exe" advfirewall firewall delete rule name="Tanzturnier (Installer)"'
  Pop $0
  Delete "$INSTDIR\Uninstall.exe"
  RMDir /r "$INSTDIR"
  DeleteRegKey HKLM "Software\Tanzturnier"
  DeleteRegKey HKLM "${APPS_SCHLUESSEL}"
SectionEnd
