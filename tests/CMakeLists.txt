# Ein Testprogramm je Bereich, alle mit QtTest.
function(tz_test name)
    add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE ${ARGN} daten Qt6::Test)
    # Regeldateien für tests/testregelwerk.h (mitgelieferte Fassungen).
    target_compile_definitions(${name} PRIVATE TZ_REGELWERK_ORDNER="${PROJECT_SOURCE_DIR}/regelwerk")
    add_test(NAME ${name} COMMAND ${name})
endfunction()

tz_test(tst_skating kern Qt6::Core)
# Beispiele und Lösungen aus dem Lehrbuch für Scrutineers (WDSF-Anforderung 2.1/2.2)
tz_test(tst_skatingbuch kern Qt6::Core)
target_compile_definitions(tst_skatingbuch PRIVATE TZ_TESTDATEN="${PROJECT_SOURCE_DIR}/tests/daten")
tz_test(tst_vorrunde kern Qt6::Core)
tz_test(tst_stammdaten kern Qt6::Core)
tz_test(tst_namensform kern Qt6::Core)
tz_test(tst_speicher daten)
target_compile_definitions(tst_speicher PRIVATE TZ_TESTDATEN="${PROJECT_SOURCE_DIR}/tests/daten"
    TZ_REGELWERK_PFAD="${PROJECT_SOURCE_DIR}/regelwerk/dtv-tso-2027.json"
    TZ_REGELWERK_2026_PFAD="${PROJECT_SOURCE_DIR}/regelwerk/dtv-tso-2026.json"
    TZ_AUFSTIEG_PFAD="${PROJECT_SOURCE_DIR}/regelwerk/dtv-aufstieg.json")
tz_test(tst_dateisperre daten)
# Beschreibung der Veranstaltungsdatei für andere Programme: Schema, Beispiele, Protokoll (dateiformat/README.md).
tz_test(tst_dateiformat daten)
target_compile_definitions(tst_dateiformat PRIVATE TZ_DATEIFORMAT="${PROJECT_SOURCE_DIR}/dateiformat" TZ_NETZFELDER="${PROJECT_SOURCE_DIR}/tests/daten/netzfelder.txt" TZ_QUELLEN="${PROJECT_SOURCE_DIR}/src")
tz_test(tst_rundenablauf kern)
# Statische Prüfung: keine Fassungsvergleiche im Kern (ADR „Regelwerk als Daten“).
target_compile_definitions(tst_rundenablauf PRIVATE TZ_QUELLEN="${PROJECT_SOURCE_DIR}/src")
foreach(t tst_sonderfaelle tst_gesamtergebnis tst_aufstieg tst_auswertung tst_checkin)
    tz_test(${t} kern Qt6::Core)
endforeach()
tz_test(tst_nachtrag daten kern Qt6::Core)
tz_test(tst_esv esv druck)
target_compile_definitions(tst_esv PRIVATE TZ_ESV_DATEN="${PROJECT_SOURCE_DIR}/tests/daten/esv")
# HTML-Ergebnisexport; TZ_HTML_BEISPIEL: Ordner für den Beispielexport.
tz_test(tst_html htmlexport)
set_tests_properties(tst_html PROPERTIES ENVIRONMENT "TZ_HTML_BEISPIEL=${CMAKE_BINARY_DIR}/beispiel")
# Rechnen und Ordnen für die Seiten, Textfassung: ohne Export.
tz_test(tst_htmllogik htmlexport)
# TV-/Grafik-Export (CSV/XML, bestehendes Dateiformat der Sendergrafik).
tz_test(tst_tvexport tvexport)
# Ergebnisdaten als JSON: Turnierdurchlauf gegen das Schema.
tz_test(tst_feed feedversand)
target_compile_definitions(tst_feed PRIVATE TZ_FEED_SCHEMA="${PROJECT_SOURCE_DIR}/src/feed/ergebnisdaten.schema.json")
# HeatDraw: Abbildung und Versand gegen die Attrappe; TZ_HEATDRAW_OPENAPI: Schemata der Vorlage als JSON (docs/heatdraw.md).
tz_test(tst_heatdraw heatdraw heatdrawattrappe)
tz_test(tst_heatdrawsender heatdrawversand heatdrawattrappe)
# Gegen den echten Dienst, nur in Bauten mit TANZTURNIER_HEATDRAW_TOKEN; sonst meldet ctest ihn als übersprungen.
tz_test(tst_heatdrawecht heatdrawversand heatdrawattrappe)
set_tests_properties(tst_heatdrawecht PROPERTIES TIMEOUT 300 SKIP_REGULAR_EXPRESSION "SKIP   : TstHeatdrawecht::initTestCase")
# Vorläufige Sperre: in keiner öffentlichen Ausgabe, Plätze der übrigen unverändert.
tz_test(tst_paarsperre htmlexport feed tvexport server)
# Hochladen (src/upload): Abgleich gegen eine Attrappe, kein Netz.
tz_test(tst_upload upload)
# Sicherungskopien der Veranstaltungsdatei (R13).
tz_test(tst_sicherung daten)
# Absolute Wertung (WDSF AJS); Testvektoren erfunden (tests/daten/ajs).
tz_test(tst_ajs daten)
# Absolute Wertung mit Skating (AJS 24): Kreuze, Plätze, Gewicht der Tänze.
tz_test(tst_ajsskating kern Qt6::Core)
# AJS 24 im Turnier: Regeldatei, Runden, Speichern, laufende Turniere mit AJS 3.0
tz_test(tst_ajs24 daten)
target_compile_definitions(tst_ajs24 PRIVATE TZ_REVISION8="${PROJECT_SOURCE_DIR}/tests/daten/regelwerke/wdsf-2027-revision8/wdsf-2027.json"
    TZ_REVISION9="${PROJECT_SOURCE_DIR}/tests/daten/regelwerke/wdsf-2027-revision9/wdsf-2027.json")
# Abweichungen je Wertungsrichter (AJS): Rechnung und Bericht für die Chairperson; TZ_DRUCK_BEISPIEL: Ordner für das Beispiel-PDF.
tz_test(tst_ajsabweichung druck htmlexport)
set_tests_properties(tst_ajsabweichung PROPERTIES ENVIRONMENT "TZ_DRUCK_BEISPIEL=${CMAKE_BINARY_DIR}")
# Testmodus („Test: …“): zufällig ausgefüllte Runden müssen auswertbar sein.
tz_test(tst_testmodus daten)
# Eingabe nach jedem Tanz, Kreuzsummen je Wertungsrichter.
tz_test(tst_eingabemaske daten)
target_compile_definitions(tst_ajs PRIVATE TZ_AJS_DATEN="${PROJECT_SOURCE_DIR}/tests/daten/ajs/testvektoren.json")
# Startgeld: Rechenfunktion, Buchen, Speichern/Laden (2026-12-20).
tz_test(tst_startgeld daten)
# Aufstieg durch Beschluss (TSO 2027 D 5.5.6, F I 7.2.4): Kern, ESV, Speichern.
tz_test(tst_beschluss esv daten)
# Equality-Paare (TSO 2027 Anhang 8, Paket 1).
tz_test(tst_equality esv daten)
target_compile_definitions(tst_equality PRIVATE TZ_TESTDATEN="${PROJECT_SOURCE_DIR}/tests/daten")
# Doppelstart (TSO F I 5.3, Anhang 6; Paket 1).
tz_test(tst_doppelstart esv daten)
# Klasse E mit einem Tanz (TSO F I 3.2, 4.9.2): Regeldaten, Vorbelegung, Hinweis, ESV, Bestand.
tz_test(tst_eklasse esvnetz daten)
target_compile_definitions(tst_eklasse PRIVATE TZ_TESTDATEN="${PROJECT_SOURCE_DIR}/tests/daten")
# Kombinierte Turniere (TSO F I 6.1/6.2, 7.1.10; Paket 1).
tz_test(tst_kombiniert esv daten)
# Errechnete Kombination (TSO F I 4.2.2, 6.8.3.2; Beschluss 95): Kern, Speichern, Druck.
tz_test(tst_errechnetekombination druck)
# Aufstellung von Formationen und Gruppen (kern/aufstellung.h)
tz_test(tst_aufstellung daten)
# Zeitplan (docs/zeitplan.md): Berechnung, Nachführen, Prognose, Speichern.
tz_test(tst_zeitplan daten)
# Personalplanung (docs/personalplanung.md): Lizenztabelle, Zeiten, Eignung, Speichern.
tz_test(tst_personalplan daten)
tz_test(tst_veranstaltungspruefung daten)
# Vergleichslauf (Regel-Engine-Entwurf 5.2, Schritt 0): Referenzausgabe unter
# tests/daten/vergleichslauf; neu schreiben mit TANZTURNIER_VERGLEICHSLAUF_NEU=1.
tz_test(tst_vergleichslauf druck htmlexport esv server)
target_compile_definitions(tst_vergleichslauf PRIVATE TZ_TESTDATEN="${PROJECT_SOURCE_DIR}/tests/daten")
# Abdruck der Rechen- und Prüffunktionen mit Zufallseingaben unter tests/daten/kernabdruck;
# neu schreiben mit TANZTURNIER_KERNABDRUCK_NEU=1.
tz_test(tst_kernabdruck daten kern Qt6::Core)
target_compile_definitions(tst_kernabdruck PRIVATE TZ_TESTDATEN="${PROJECT_SOURCE_DIR}/tests/daten")
# Prüfsummen der mitgelieferten Regeldateien festgenagelt (Änderung nur als neue Revision).
tz_test(tst_regelpruefsummen daten)
# Rechenbausteine mit Kennung@Version (Regel-Engine-Entwurf Schritt 1) und
# statische Prüfung: Vergleiche mit Wertungsverfahren/Rundenart::Endrunde nehmen nicht zu.
tz_test(tst_verfahren daten)
target_compile_definitions(tst_verfahren PRIVATE TZ_QUELLEN="${PROJECT_SOURCE_DIR}/src"
    TZ_AJS_DATEN="${PROJECT_SOURCE_DIR}/tests/daten/ajs/testvektoren.json")
# Rangschlüssel mit Richtung, Platzbereiche je Phase (Regel-Engine-Entwurf
# Schritt 3); Gleichheit mit dem alten Weg (Sternchen, Nachrücker, Hoffnungsrunde, Stichrunde).
tz_test(tst_phasen daten)
# Lader Schema 2 (Regel-Engine-Entwurf Schritt 4): Abläufe, Graphprüfung,
# Beispielrechnungen; Schema-1-Dateien mit denselben Werten wie vorher.
tz_test(tst_regelwerkschema2 daten)
target_compile_definitions(tst_regelwerkschema2 PRIVATE TZ_TESTDATEN="${PROJECT_SOURCE_DIR}/tests/daten")
# Regel-Engine (Entwurf Schritt 5): Ablaufgraph, Bausteine, Sperre, Beispielrechnungen.
tz_test(tst_engine daten)
target_compile_definitions(tst_engine PRIVATE TZ_TESTDATEN="${PROJECT_SOURCE_DIR}/tests/daten")
# Formation und Solo-Formation (kern/formation.h) mit der mitgelieferten Regeldatei.
tz_test(tst_formation daten)
target_compile_definitions(tst_formation PRIVATE TZ_AJS_DATEN="${PROJECT_SOURCE_DIR}/tests/daten/ajs/testvektoren.json")
tz_test(tst_wdsfarten daten)
# Zulässige Wertungen je Runde, Übergänge nach der Wertung, Einzel als Ablauf der Regeldatei
tz_test(tst_wertungsarten daten)
tz_test(tst_jmc daten)
# Diamond Cup (zielzahl@1, ablaufJeStartgruppe): Ablauf, Grenzfälle, Speichern, Ausgaben
tz_test(tst_diamondcup druck htmlexport server feedversand)
# Hoffnungsrunde als Baustein (Phase::hoffnungsrunde, aufsteiger@1): Ablauf, Speichern, Korrektur, Ausgaben
tz_test(tst_hoffnungsrunde druck htmlexport server)
target_compile_definitions(tst_hoffnungsrunde PRIVATE TZ_TESTDATEN="${PROJECT_SOURCE_DIR}/tests/daten")
# Verband TAF: Zuordnung, Dateiformat, Sendesperre ESV/WDSF, Texte ohne TSO; dazu die Schreibweise „nicht WDSF“
tz_test(tst_tafablauf druck htmlexport feed)
tz_test(tst_tafarten daten druck htmlexport feed server tvexport)
# Druck, Webseite und Tablet sagen über dieselbe Runde dasselbe (Prüfrunde 2 vom 31.12.2026).
tz_test(tst_ausgaben daten druck htmlexport server)
tz_test(tst_startbuchpunkte)
tz_test(tst_taf druck htmlexport server esv wdsf)
target_compile_definitions(tst_taf PRIVATE TZ_TESTDATEN="${PROJECT_SOURCE_DIR}/tests/daten" TZ_QUELLEN="${PROJECT_SOURCE_DIR}/src")
# Ligatabelle (kern/ligatabelle.h): TSO I 23.1, Zuordnung über Dateien, Speichern
tz_test(tst_ligatabelle druck)
target_compile_definitions(tst_ligatabelle PRIVATE TZ_TESTDATEN="${PROJECT_SOURCE_DIR}/tests/daten")
set_tests_properties(tst_errechnetekombination tst_ligatabelle PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen") # laufen auch ohne Bildschirm
# Serienwertung Senioren Gold/Diamond Cup (kern/serienwertung.h): TSO F I 4.12, 4.13, 9.1
tz_test(tst_serienwertung druck)
set_tests_properties(tst_serienwertung PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
# Solo und Synchro Duo Standard/Latein (TSO F Teil III)
tz_test(tst_solosynchro esvnetz esv daten)
tz_test(tst_einzelzulassung daten)
tz_test(tst_gerichtswechsel kern)
tz_test(tst_rundenvermerk kern)
tz_test(tst_gruppenregeln daten)
# Zertifizierung: jeder erfüllte Punkt der Anforderungen nennt einen Test, den es gibt
tz_test(tst_nachweis Qt6::Core)
target_compile_definitions(tst_nachweis PRIVATE TZ_WURZEL="${PROJECT_SOURCE_DIR}")
# Geführter Ablauf: genauer Wortlaut, Reihenfolge und alle Felder von Hindernissen und Hinweisen.
tz_test(tst_ablauftexte daten)
# Ablaufplan (kern/ablaufplan.h): Graph und Layout aus den Ablaufdaten der
# Schema-2-Testdateien und dem impliziten Ablauf der Schema-1-Dateien.
tz_test(tst_ablaufplan daten)
target_compile_definitions(tst_ablaufplan PRIVATE TZ_TESTDATEN="${PROJECT_SOURCE_DIR}/tests/daten")
# Systemformulare: Brücke zu den Qt-Feldern (ohne Mac/Windows, mit Attrappe).
tz_test(tst_formspiegel Qt6::Widgets)
target_sources(tst_formspiegel PRIVATE ${PROJECT_SOURCE_DIR}/src/app/nativ/formspiegel.cpp
    ${PROJECT_SOURCE_DIR}/src/app/nativ/nativformular.cpp ${PROJECT_SOURCE_DIR}/src/app/nativ/nativformular.h)
target_include_directories(tst_formspiegel PRIVATE ${PROJECT_SOURCE_DIR}/src/app)
# Videosignal: Bildgeber und SDI-Ausgabe gegen eine nachgebaute DeckLink-Bibliothek (nur Linux).
if(LINUX AND TARGET tanzturnier)
    add_library(attrappe_decklink MODULE attrappe_decklink.cpp)
    target_compile_options(attrappe_decklink PRIVATE -w) # fremde Kopfdateien
    set_target_properties(attrappe_decklink PROPERTIES PREFIX "" OUTPUT_NAME "libDeckLinkAPI"
        LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/attrappen")
    # Nachgebaute OMT-Bibliothek; libvmx muss nur da sein, deshalb zweimal dieselbe.
    foreach(bibliothek omt vmx)
        add_library(attrappe_${bibliothek} MODULE attrappe_omt.cpp)
        set_target_properties(attrappe_${bibliothek} PROPERTIES PREFIX "lib" OUTPUT_NAME "${bibliothek}"
            LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/attrappen")
    endforeach()
    add_test(NAME video_vorlagen COMMAND tanzturnier --video-vorlagen ${CMAKE_CURRENT_BINARY_DIR}/video-vorlagen)
    set_tests_properties(video_vorlagen PROPERTIES TIMEOUT 120 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    # KI-Assistent: Werkzeuge, Sperre, Personendaten und Freigabe am echten Programm (ADR-37).
    add_test(NAME assistent_werkzeuge COMMAND tanzturnier --selbsttest)
    set_tests_properties(assistent_werkzeuge PROPERTIES TIMEOUT 120
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;TANZTURNIER_SELBSTTEST_TEIL=assistent;TANZTURNIER_KEIN_NETZ=1")
    # Wechsel zwischen Hauptfenster, Turnier und Check-in, Abbau mit offenen Fenstern.
    add_test(NAME fensterwechsel COMMAND tanzturnier --selbsttest)
    set_tests_properties(fensterwechsel PROPERTIES TIMEOUT 120
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;TANZTURNIER_SELBSTTEST_TEIL=fenster;TANZTURNIER_KEIN_NETZ=1")
    # Aufstieg durch Beschluss: Rückfrage bei geteiltem Platz über die Grenze.
    add_test(NAME beschluss_rueckfrage COMMAND tanzturnier --selbsttest)
    set_tests_properties(beschluss_rueckfrage PROPERTIES TIMEOUT 120
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;TANZTURNIER_SELBSTTEST_TEIL=beschluss;TANZTURNIER_KEIN_NETZ=1")
    # Stammdaten: Eingabe einer neuen Person beginnt bei der ID, Turnierleitung in andere Turniere kopieren.
    add_test(NAME stammdaten_eingabe COMMAND tanzturnier --selbsttest)
    set_tests_properties(stammdaten_eingabe PROPERTIES TIMEOUT 120
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;TANZTURNIER_SELBSTTEST_TEIL=stammdaten;TANZTURNIER_KEIN_NETZ=1")
    # Befunde zu Turnierablauf und Fenstern.
    add_test(NAME ablauffenster COMMAND tanzturnier --selbsttest)
    set_tests_properties(ablauffenster PROPERTIES TIMEOUT 300
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;TANZTURNIER_SELBSTTEST_TEIL=ablauffenster;TANZTURNIER_KEIN_NETZ=1")
    # Hoffnungsrunde im geführten Ablauf: Dialog, Zurücknehmen, Korrektur, Zusammenführen.
    add_test(NAME hoffnungsrunde_ablauf COMMAND tanzturnier --selbsttest)
    set_tests_properties(hoffnungsrunde_ablauf PROPERTIES TIMEOUT 120
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;TANZTURNIER_SELBSTTEST_TEIL=hoffnungsrunde;TANZTURNIER_KEIN_NETZ=1")
    # HeatDraw: laufendes Testturnier über den Dialog an den Nachbau, Netzausfall, Ausschalten.
    add_test(NAME heatdraw_versand COMMAND tanzturnier --selbsttest)
    set_tests_properties(heatdraw_versand PROPERTIES TIMEOUT 120
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;TANZTURNIER_SELBSTTEST_TEIL=heatdraw;TANZTURNIER_KEIN_NETZ=1")
    # Verband TAF: Wahl am Turnier, Masken, geführter Ablauf bis zum Ergebnis, nichts zu melden.
    add_test(NAME taf_ablauf COMMAND tanzturnier --selbsttest)
    set_tests_properties(taf_ablauf PROPERTIES TIMEOUT 120
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;TANZTURNIER_SELBSTTEST_TEIL=taf;TANZTURNIER_KEIN_NETZ=1")
    # Ganze Turnierabläufe: ein Turnier von der Meldung bis zum Abschluss, nach jedem Schritt alle Ausgaben verglichen (docs/bauen.md).
    foreach(ablauf dtv-einzel dtv-kombiniert wdsf-einzel dtv-formation wdsf-formation)
        string(REPLACE "-" "_" name ${ablauf})
        add_test(NAME ablauf_${name} COMMAND tanzturnier --selbsttest)
        set_tests_properties(ablauf_${name} PROPERTIES TIMEOUT 120
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;TANZTURNIER_SELBSTTEST_TEIL=ablauf-${ablauf};TANZTURNIER_KEIN_NETZ=1")
    endforeach()
    foreach(teil bild takt video omt browser sdi)
        add_test(NAME video_signale_${teil} COMMAND tanzturnier --video-signale ${teil})
        set_tests_properties(video_signale_${teil} PROPERTIES TIMEOUT 120
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;LD_LIBRARY_PATH=${CMAKE_CURRENT_BINARY_DIR}/attrappen;TZ_DECKLINK_WEG=${CMAKE_CURRENT_BINARY_DIR}/attrappen/weg;TZ_OMT_ATTRAPPE=1")
    endforeach()
    if(TARGET Qt6::Multimedia)
        set_property(TEST video_signale_video APPEND PROPERTY ENVIRONMENT
            "TZ_HINTERGRUNDVIDEO=${CMAKE_CURRENT_SOURCE_DIR}/behave/daten/hintergrund.mp4")
    endif()
endif()

# Skript des Wertungsrichter-Geräts (Nachsenden, Sprachen), wenn Node da ist.
find_program(TANZTURNIER_NODE node)
if(TANZTURNIER_NODE)
    add_test(NAME leitung_tablet COMMAND ${TANZTURNIER_NODE} "${CMAKE_CURRENT_SOURCE_DIR}/leitung-tablet.mjs")
    add_test(NAME digi_live COMMAND ${TANZTURNIER_NODE} "${CMAKE_CURRENT_SOURCE_DIR}/digi-live.mjs")
    add_test(NAME webseiten_sprache COMMAND ${TANZTURNIER_NODE} "${CMAKE_CURRENT_SOURCE_DIR}/webseiten-sprache.mjs")
    add_test(NAME app_texte COMMAND ${TANZTURNIER_NODE} "${CMAKE_CURRENT_SOURCE_DIR}/app-texte.mjs")
endif()

# Windows-Installer: Verhalten bei laufendem Programm, wenn makensis und wine da sind. Sonst prüft es nur paket.yml.
find_program(TANZTURNIER_MAKENSIS makensis)
find_program(TANZTURNIER_WINE wine)
find_package(Python3 COMPONENTS Interpreter QUIET)
if(LINUX AND TANZTURNIER_MAKENSIS AND TANZTURNIER_WINE AND Python3_EXECUTABLE)
    add_test(NAME windows_installer COMMAND ${Python3_EXECUTABLE} "${CMAKE_CURRENT_SOURCE_DIR}/windows-installer.py")
    set_tests_properties(windows_installer PROPERTIES TIMEOUT 300
        ENVIRONMENT "MAKENSIS=${TANZTURNIER_MAKENSIS};WINE=${TANZTURNIER_WINE};PYTHONDONTWRITEBYTECODE=1")
endif()

# Prüfung der Codegröße (werkzeuge/codegroesse.py); der Test selbst braucht kein clang-tidy.
if(Python3_EXECUTABLE)
    add_test(NAME codegroesse COMMAND ${Python3_EXECUTABLE} "${CMAKE_CURRENT_SOURCE_DIR}/codegroesse.py")
    set_tests_properties(codegroesse PROPERTIES ENVIRONMENT "PYTHONDONTWRITEBYTECODE=1")
    if(UNIX)
        add_test(NAME ios_testen COMMAND ${Python3_EXECUTABLE} "${CMAKE_CURRENT_SOURCE_DIR}/ios-testen.py")
        set_tests_properties(ios_testen PROPERTIES TIMEOUT 300 ENVIRONMENT "PYTHONDONTWRITEBYTECODE=1")
    endif()
endif()

# Pushen nach main bei mehreren Sitzungen (werkzeuge/nach-main.sh), an einem eigenen kleinen Repository.
if(UNIX)
    add_test(NAME nach_main COMMAND bash "${CMAKE_CURRENT_SOURCE_DIR}/nach-main.sh")
    set_tests_properties(nach_main PROPERTIES TIMEOUT 120)
endif()

# Anforderungen an die Videoausgabe als Behave-Szenarien (tests/behave/README.md).
# Braucht Python mit behave, Pillow und numpy; ein eigenes Python nennt man mit
# -DTZ_BEHAVE_PYTHON=/pfad/python. Fehlt etwas, sagt CMake das und lässt sie weg.
if(LINUX AND TARGET tanzturnier)
    set(TZ_BEHAVE_PYTHON "" CACHE FILEPATH "Python mit behave, Pillow und numpy für tests/behave")
    set(behave_python "${TZ_BEHAVE_PYTHON}")
    if(NOT behave_python)
        find_package(Python3 COMPONENTS Interpreter QUIET)
        set(behave_python "${Python3_EXECUTABLE}")
    endif()
    set(behave_fehlt 1)
    if(behave_python)
        execute_process(COMMAND "${behave_python}" -W ignore -c "import behave, PIL, numpy"
            RESULT_VARIABLE behave_fehlt OUTPUT_QUIET ERROR_QUIET)
    endif()
    if(behave_fehlt)
        message(WARNING "Behave-Szenarien der Videoausgabe laufen NICHT in ctest: Python mit behave, Pillow und numpy fehlt (tests/behave/README.md)")
    else()
        file(GLOB behave_dateien CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/behave/features/*.feature")
        foreach(datei ${behave_dateien})
            get_filename_component(name "${datei}" NAME_WE)
            add_test(NAME behave_video_${name}
                COMMAND "${behave_python}" -W ignore -m behave --no-color -f progress3 "${datei}"
                WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/behave")
            set_tests_properties(behave_video_${name} PROPERTIES TIMEOUT 300
                SKIP_REGULAR_EXPRESSION "\n0 scenarios passed, 0 failed" # nur am Gerät: übersprungen, nicht bestanden
                ENVIRONMENT "TZ_OHNE_VIDEO=$<NOT:$<TARGET_EXISTS:Qt6::Multimedia>>;QT_QPA_PLATFORM=offscreen;PYTHONDONTWRITEBYTECODE=1;TANZTURNIER=$<TARGET_FILE:tanzturnier>;TZ_ATTRAPPEN=${CMAKE_CURRENT_BINARY_DIR}/attrappen")
        endforeach()
        # Misst ausgefallene Bilder in Echtzeit: Neben anderen Tests fehlen sonst Bilder, ohne dass etwas kaputt ist.
        set_tests_properties(behave_video_08-signalweg PROPERTIES RUN_SERIAL TRUE)

        # Zertifizierung DTV und WDSF gegen die nachgebauten Schnittstellen; die digitale Wertung im echten Browser.
        execute_process(COMMAND "${behave_python}" -W ignore -c "import playwright"
            RESULT_VARIABLE playwright_fehlt OUTPUT_QUIET ERROR_QUIET)
        if(playwright_fehlt)
            message(WARNING "Behave-Szenarien der Zertifizierung laufen NICHT in ctest: playwright fehlt (tests/behave/zertifizierung/README.md)")
        else()
            add_test(NAME behave_zertifizierung_vollstaendig
                COMMAND "${behave_python}" -W ignore "${CMAKE_CURRENT_SOURCE_DIR}/behave/zertifizierung/vollstaendig.py")
            set_tests_properties(behave_zertifizierung_vollstaendig PROPERTIES ENVIRONMENT "PYTHONDONTWRITEBYTECODE=1")
            foreach(verband dtv dtv14 esv15 wdsf ablauf) # ablauf: Rundenfolge, gehört zu keinem Katalog
                file(GLOB behave_dateien CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/behave/zertifizierung/${verband}/*.feature")
                foreach(datei ${behave_dateien})
                    get_filename_component(name "${datei}" NAME_WE)
                    add_test(NAME behave_zertifizierung_${verband}_${name}
                        COMMAND "${behave_python}" -W ignore -m behave --no-color -f progress3 "${datei}"
                        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/behave")
                    set_tests_properties(behave_zertifizierung_${verband}_${name} PROPERTIES TIMEOUT 300
                        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;PYTHONDONTWRITEBYTECODE=1;TANZTURNIER=$<TARGET_FILE:tanzturnier>;ESV_TESTSERVER=$<TARGET_FILE:esv_testserver>;WDSF_TESTSERVER=$<TARGET_FILE:wdsf_testserver>")
                endforeach()
            endforeach()

            # Störfälle einer großen Veranstaltung mit mehreren Rechnern (docs/grossturnier-szenario.md).
            file(GLOB behave_dateien CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/behave/grossturnier/*.feature")
            foreach(datei ${behave_dateien})
                get_filename_component(name "${datei}" NAME_WE)
                add_test(NAME behave_grossturnier_${name}
                    COMMAND "${behave_python}" -W ignore -m behave --no-color -f progress3 "${datei}"
                    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/behave")
                set_tests_properties(behave_grossturnier_${name} PROPERTIES TIMEOUT 900 # G9 spielt alle Turniere durch
                    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;PYTHONDONTWRITEBYTECODE=1;TANZTURNIER=$<TARGET_FILE:tanzturnier>")
            endforeach()

            # Saalmonitor und Tablet der Turnierleitung im echten Browser gegen den Testserver.
            if(TARGET monitor_testserver)
                foreach(name saalmonitor turnierleitung)
                    add_test(NAME behave_webseiten_${name}
                        COMMAND "${behave_python}" -W ignore -m behave --no-color -f progress3 "webseiten/${name}.feature"
                        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/behave")
                    set_tests_properties(behave_webseiten_${name} PROPERTIES TIMEOUT 300
                        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;PYTHONDONTWRITEBYTECODE=1;TANZTURNIER=$<TARGET_FILE:tanzturnier>;MONITOR_TESTSERVER=$<TARGET_FILE:monitor_testserver>")
                endforeach()
            endif()
            # Wertung im Browser: Größe der Zahlentasten, Hinweise ohne Verbindung.
            if(TARGET digi_testserver)
                add_test(NAME behave_webseiten_digi
                    COMMAND "${behave_python}" -W ignore -m behave --no-color -f progress3 "webseiten/digi.feature"
                    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/behave")
                set_tests_properties(behave_webseiten_digi PROPERTIES TIMEOUT 300
                    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;PYTHONDONTWRITEBYTECODE=1;TANZTURNIER=$<TARGET_FILE:tanzturnier>;DIGI_TESTSERVER=$<TARGET_FILE:digi_testserver>")
            endif()
        endif()
    endif()
endif()

# Tests zu AJS 3.0 mit „WDSF 2027“ im Stand vor AJS 24 (tests/testregelwerk.h)
foreach(t tst_ajs tst_ajsabweichung tst_vergleichslauf tst_verfahren tst_html tst_tvexport tst_esv tst_testmodus)
    target_compile_definitions(${t} PRIVATE TZ_WDSF_REVISION8="${PROJECT_SOURCE_DIR}/tests/daten/regelwerke/wdsf-2027-revision8")
endforeach()
