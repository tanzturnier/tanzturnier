# Setzt TANZTURNIER_GEAENDERT (nur bei Paketen): ON, wenn der Quellstand vom Commit
# abweicht; paketablage laedt solche Pakete nicht hoch.
# Setzt TANZTURNIER_ZEITVERSION: Zeitpunkt des ausgecheckten Commits, Schema
# JJ.MMTT.HHMM. Gleicher Commit = gleiche Nummer auf jedem Rechner und System.
#
# Immer MEZ (UTC+1, auch im Sommer), nicht die Ortszeit des Commits oder des
# Rechners: Commits kommen aus verschiedenen Zeitzonen, und bei der Umstellung
# auf Winterzeit liefe die Nummer rueckwaerts. Dann boete das Programm ein neueres
# Paket nicht als Update an.
#
# Wird vor project() eingebunden, daher kein find_package(Git).

# safe.directory: Der Quellordner gehoert auf einer Netzfreigabe oder im Container
# einem anderen Benutzer; git verweigert sonst die Auskunft.
set(_tz_git git -c safe.directory=* --no-optional-locks -C "${CMAKE_CURRENT_SOURCE_DIR}")

execute_process(COMMAND ${_tz_git} log -1 --no-show-signature --format=%ct
    OUTPUT_VARIABLE _tz_zeit ERROR_VARIABLE _tz_fehler RESULT_VARIABLE _tz_code
    OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_STRIP_TRAILING_WHITESPACE)

set(TANZTURNIER_GEAENDERT OFF)
if(_tz_code EQUAL 0 AND _tz_zeit MATCHES "^[0-9]+$")
    if(TANZTURNIER_PAKET)
        # Nur was ins Paket eingeht, auch neue Dateien; Doku und Tests stoeren nicht.
        execute_process(COMMAND ${_tz_git} -c core.fileMode=false status --porcelain --untracked-files=all
                -- CMakeLists.txt CMakePresets.json README.md cmake src paket regelwerk lizenzen
            RESULT_VARIABLE _tz_code OUTPUT_VARIABLE _tz_dateien ERROR_VARIABLE _tz_fehler)
        if(NOT _tz_code EQUAL 0 OR NOT _tz_dateien STREQUAL "")
            set(TANZTURNIER_GEAENDERT ON)
            message(WARNING "Nicht eingecheckte Aenderungen: Das Paket traegt die Versionsnummer "
                "des letzten Commits und wird nicht hochgeladen.\n${_tz_dateien}${_tz_fehler}")
        endif()
    endif()
elseif(TANZTURNIER_PAKET)
    # Mit der Uhrzeit hiessen die Pakete desselben Standes je System anders.
    message(FATAL_ERROR "Versionsnummer: Der Zeitpunkt des Commits ist nicht lesbar. "
        "Pakete brauchen git im Suchpfad (Windows: winget install --exact --id Git.Git) "
        "und einen Quellordner mit Git-Verlauf.\n${_tz_code} ${_tz_fehler}")
else()
    message(WARNING "Kein Git-Commit lesbar, Versionsnummer aus der aktuellen Uhrzeit. ${_tz_fehler}")
    string(TIMESTAMP _tz_zeit "%s" UTC)
endif()

# string(TIMESTAMP) nimmt statt der Uhrzeit SOURCE_DATE_EPOCH, wenn gesetzt.
set(_tz_vorher "$ENV{SOURCE_DATE_EPOCH}")
math(EXPR _tz_zeit "${_tz_zeit} + 3600")
set(ENV{SOURCE_DATE_EPOCH} "${_tz_zeit}")
string(TIMESTAMP TANZTURNIER_ZEITVERSION "%y.%m%d.%H%M" UTC)
if(_tz_vorher STREQUAL "")
    unset(ENV{SOURCE_DATE_EPOCH})
else()
    set(ENV{SOURCE_DATE_EPOCH} "${_tz_vorher}")
endif()
