set(TANZTURNIER_ICON_ICNS "${CMAKE_CURRENT_SOURCE_DIR}/assets/tanzturnier.icns")
set(TANZTURNIER_ICON_RC "${CMAKE_CURRENT_SOURCE_DIR}/assets/tanzturnier.rc")
set_source_files_properties(${TANZTURNIER_ICON_ICNS} PROPERTIES
    MACOSX_PACKAGE_LOCATION Resources
)

# Zentrale Farbtabelle der Oberfläche (Hell/Dunkel), auch für die Dialogtests.
add_library(systemfarben STATIC fenstergroesse.h fenstergroesse.cpp freiesfenster.h freiesfenster.cpp umbruchzeile.h umbruchzeile.cpp gestaltung.h kopfband.h kopfband.cpp radsperre.h radsperre.cpp spaltenbreiten.h spaltenbreiten.cpp systemfarben.h systemfarben.cpp systemmeldung.h systemmeldung.cpp)
target_include_directories(systemfarben PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(systemfarben PUBLIC flugschreiber Qt6::Widgets)

# Sprache der Oberfläche und Kern-Namen für die Anzeige, auch für die Dialogtests. Ohne Widgets; das Menü dazu: sprachmenue.cpp.
add_library(sprache STATIC sprache.h sprache.cpp anzeigenamen.h anzeigenamen.cpp)
target_include_directories(sprache PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(sprache PUBLIC kern texte Qt6::Core)

# Texte der Videoeinblendungen mit ihren Flaggen und das Rechnen an Vorlagen, ohne Zeichnen und Fenster; auch für die Tests.
add_library(videoszene STATIC videoszene.h videoszene_intern.h videoszene.cpp videoszene_teile.cpp
    videoszene_ergebnis.cpp videoszene_stand.cpp videoszene_einteilung.cpp flaggen.h flaggen.cpp
    videovorlage.h videogestaltung.h videoplatzhalter.cpp videoelementlayout.cpp videolayout.h videolayout.cpp)
target_include_directories(videoszene PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(videoszene PUBLIC kern esv sprache Qt6::Gui)

# Nativer Fensterrahmen je System (nativ/nativrahmen.h). Swift braucht Ninja oder Xcode.
if(APPLE)
    enable_language(Swift)
    add_library(rahmenmac STATIC nativ/rahmen_mac.swift nativ/formular_mac.swift nativ/menue_mac.swift)
    set_target_properties(rahmenmac PROPERTIES Swift_LANGUAGE_VERSION 5 AUTOMOC OFF)
    target_link_libraries(rahmenmac PUBLIC "-framework AppKit" "-framework SwiftUI")
    set(TANZTURNIER_RAHMEN nativ/rahmen_mac.cpp nativ/formular_mac.cpp)
elseif(MSVC)
    include(${PROJECT_SOURCE_DIR}/cmake/WinUI.cmake)
    set(TANZTURNIER_RAHMEN nativ/winui.h nativ/winui.cpp nativ/rahmen_win.cpp nativ/formular_win.cpp
        ${WINUI_MANIFEST})
else()
    set(TANZTURNIER_RAHMEN nativ/nativrahmen.cpp nativ/nativformular.cpp)
endif()

qt_add_executable(tanzturnier MACOSX_BUNDLE WIN32
    main.cpp
    nativ/nativrahmen.h
    nativ/nativformular.h
    nativ/formspiegel.h
    nativ/formspiegel.cpp
    ${TANZTURNIER_RAHMEN}
    hauptfenster.h
    hauptfenster.cpp
    hilfemenue.h
    hilfemenue.cpp
    hilfefenster.h
    hilfefenster.cpp
    ausgaben.h
    ausgaben.cpp
    checkinbetrieb.h
    checkinbetrieb.cpp
    digianbindung.h
    digianbindung.cpp
    netzuebernahme.h
    netzuebernahme.cpp
    ansichtssperre.h
    ansichtssperre.cpp
    arbeitsseiten.h
    arbeitsseiten.cpp
    fensterrahmen.h
    fensterrahmen.cpp
    netzansicht.h
    netzansicht.cpp
    netzwege.h
    netzwege.cpp
    nuransicht.h
    nuransicht.cpp
    speicherziel.h
    speicherziel.cpp
    serverbetrieb.h
    serverbetrieb.cpp
    veranstaltungsregelwerk.h
    veranstaltungsregelwerk.cpp
    videobetrieb.h
    videobetrieb.cpp
    sicherungsanzeige.h
    sicherungsanzeige.cpp
    standardmenues.h
    standardmenues.cpp
    turnierfensterliste.h
    turnierfensterliste.cpp
    hauptmenue.h
    hauptmenue.cpp
    befundsprung.h
    befundsprung.cpp
    seitenbereiche.h
    seitenbereiche.cpp
    druckwege.h
    druckwege.cpp
    veranstaltungsdatei.h
    veranstaltungsdatei.cpp
    verbandsaktionen.h
    verbandsaktionen.cpp
    fensterzugang.h
    seitenart.h
    seitenleiste.h
    seitenleiste.cpp
    programmstil.h
    programmstil.cpp
    sprachmenue.h
    sprachmenue.cpp
    seiten.h
    seiten.cpp
    zuteilungsreiter.h zuteilungsreiter.cpp
    paarsperre.h paarsperre.cpp
    expertenmodus.h expertenmodus.cpp
    stammseiten.h
    stammseiten.cpp
    uebersicht.h
    uebersicht.cpp
    runden.h
    runden.cpp
    demo.h
    demo.cpp
    demodaten.h
    demodaten.cpp
    demoturnier.h
    demoturnier.cpp
    demoturnierselbsttest.cpp
    optikfotos.h
    optikfotos.cpp
    tabellenaufbau.h
    tabellenoptik.h
    tabellenoptik.cpp
    ordner.h
    ordner.cpp
    auswahl.h
    auswahl.cpp
    einstellungsseiten.h
    einstellungsseiten.cpp
    zeitachse.h
    zeitachse.cpp
    zeitplanseite.h
    zeitplanseite.cpp
    planfarben.h zeitplanlisten.h zeitplanlisten.cpp regelfenster.h regelfenster.cpp
    zeitplanselbsttest.cpp
    personalplanseite.h
    personalplanseite.cpp
    personalplanselbsttest.cpp
    pruefungsfenster.h
    pruefungsfenster.cpp
    pruefungsselbsttest.cpp
    ligafenster.h
    ligafenster.cpp
    ligaselbsttest.cpp
    serienfenster.h
    serienfenster.cpp
    serienselbsttest.cpp
    beschlussselbsttest.cpp
    ablaufuebersichtselbsttest.cpp
    stammdatenselbsttest.cpp
    ablaufwerkzeugselbsttest.h
    ablaufwerkzeugselbsttest.cpp
    ablauflesenselbsttest.cpp
    ablaufdtveinzelselbsttest.cpp
    ablaufdtvkombiniertselbsttest.cpp
    ablaufwdsfwerkzeugselbsttest.h
    ablaufwdsfwerkzeugselbsttest.cpp
    ablaufwdsfeinzelselbsttest.cpp
    ablaufdtvformationselbsttest.cpp
    ablaufformationselbsttest.h
    ablaufformationselbsttest.cpp
    ablaufwdsfformationselbsttest.cpp
    rundenselbsttest.cpp
    ablauffensterselbsttest.cpp
    hoffnungsrundenselbsttest.cpp
    tafselbsttest.cpp
    turnierfenster.h
    turnierfenster.cpp
    druckdialog.h
    druckdialog.cpp
    vorschau.h
    vorschau.cpp
    zettelausdrucke.h
    zettelausdrucke.cpp
    ablaufplanansicht.h ablaufplanansicht.cpp
    ablaufseite.h
    ablaufseite.cpp
    ablaufdialog.h ablaufdialog.cpp wrausfalldialog.h wrausfalldialog.cpp zetteltabelle.h zetteltabelle.cpp
    ausfalldialog.h ausfalldialog.cpp nichtangetretendialog.h nichtangetretendialog.cpp rueckzugdialog.h rueckzugdialog.cpp
    schrittdialog.h schrittdialog.cpp verwarnungdialog.h verwarnungdialog.cpp trickdialog.h trickdialog.cpp
    beschlussdialog.h beschlussdialog.cpp kreuzeumsetzendialog.h kreuzeumsetzendialog.cpp solotaenzedialog.h solotaenzedialog.cpp
    startfolgedialog.h startfolgedialog.cpp wrgruppendialog.h wrgruppendialog.cpp nachmeldedialog.h nachmeldedialog.cpp
    zettelleiste.h
    zettelleiste.cpp
    tanzmaske.h
    tanzmaske.cpp
    entscheidungsdialog.h
    entscheidungsdialog.cpp
    hoffnungsrundedialog.h
    hoffnungsrundedialog.cpp
    druckoptionen.h
    druckoptionen.cpp
    startnummerndialog.h
    startnummerndialog.cpp
    designer.h
    designer.cpp
    designerselbsttest.cpp
    stichrundendialog.h
    kombinationsdialog.h
    ajsdialog.h
    ajsdialog.cpp
    ajsausfallfrage.h
    ajsausfallfrage.cpp
    ajsfestlegungsseite.h
    ajsfestlegungsseite.cpp
    stichrundendialog.cpp
    kombinationsdialog.cpp
    digiseite.cpp
    digiseite.h
    digiuebersicht.cpp
    digiuebersicht.h
    checkin.h
    checkin.cpp
    checkinplatz.h
    checkinplatz.cpp
    checkinselbsttest.cpp
    diagnoseselbsttest.cpp
    assistentselbsttest.cpp
    assistentvorbereitungselbsttest.cpp
    erfassungsselbsttest.cpp
    schutzselbsttest.cpp
    webadresseselbsttest.cpp
    heatdrawselbsttest.cpp
    eingabetabelle.h
    eingabetabelle.cpp
    startgeld.h
    startgeld.cpp
    startgeldzuweisung.h
    startgeldzuweisung.cpp
    exportdialoge.h
    exportdialoge.cpp
    exporthochladen.cpp
    displaysdialog.h
    displaysdialog.cpp
    onlinedialog.h
    onlinedialog.cpp
    esvlizenzen.h
    esvlizenzen.cpp
    chairfreigabe.h
    chairfreigabe.cpp
    aufzeichnungskasten.h
    aufzeichnungskasten.cpp
    esvzugang.h
    esvzugang.cpp
    aufstellungsdialog.h
    aufstellungsdialog.cpp
    esvausfaelle.h
    esvausfaelle.cpp
    esvveranstaltung.h
    esvveranstaltung.cpp
    esvwartebalken.h
    esvwartebalken.cpp
    importbericht.h
    importbericht.cpp
    esvselbsttest.cpp
    wdsfdialog.h
    wdsfdialog.cpp
    zugangsdialog.h
    zugangsdialog.cpp
    wdsfselbsttest.cpp
    wdsfturnier.h
    wdsfturnier.cpp
    wdsfhochladen.h
    wdsfhochladen.cpp
    wdsfoffiziellehochladen.h
    wdsfoffiziellehochladen.cpp
    esvranglistendialog.h
    esvranglistendialog.cpp
    wdsfrangliste.h
    wdsfrangliste.cpp
    wdsflizenzen.h
    wdsflizenzen.cpp
    wdsfveranstaltung.h
    wdsfveranstaltung.cpp
    diagnoseanbindung.h
    diagnoseanbindung.cpp
    problemdialog.h
    problemdialog.cpp
    lizenzendialog.h
    lizenzendialog.cpp
    lizenzdialog.h
    lizenzdialog.cpp
    lizenzselbsttest.cpp
    layoutselbsttest.cpp
    liveexport.h
    liveexport.cpp
    tvliveexport.h
    tvliveexport.cpp
    feedausgabe.h
    feedausgabe.cpp
    feeddialog.h
    feeddialog.cpp
    heatdrawausgabe.h
    heatdrawausgabe.cpp
    heatdrawdialog.h
    heatdrawdialog.cpp
    updateanbindung.h
    updateanbindung.cpp
    sicherungsdialog.h
    sicherungsdialog.cpp
    netzdialoge.h
    netzdialoge.cpp
    netzfenster.h
    netzfenster.cpp
    prueflistedialog.h
    prueflistedialog.cpp
    netzselbsttest.cpp
    videoausgabe.h
    videoautomatik.h
    videoautomatik.cpp
    videoauswahl.h
    videoauswahl.cpp
    videoautomatiklauf.h
    videoautomatiklauf.cpp
    videosendung.h
    videosendung.cpp
    videovorlagenwahl.h
    videovorlagenwahl.cpp
    videofreigaben.h
    videofreigaben.cpp
    videogestaltung.h
    videozeichnen.cpp
    videofenster.cpp
    videogpu.h
    videogpu.cpp
    videosignal.h
    videosignal.cpp
    videopruefstand.cpp
    videolagen.h
    videolagen.cpp
    zertifizierungspruefstand.h zertifizierungspruefstand.cpp
    messlauf.h messlauf.cpp
    videobedienprobe.cpp
    videosignalprobe.cpp
    hintergrundvideo.h
    hintergrundvideo.cpp
    videovorlage.h
    assistentanbindung.cpp
    assistentdiagnose.cpp
    assistentdialog.cpp
    assistenteinrichtung.cpp
    assistenthilfe.cpp
    assistentrechte.cpp
    assistentschutz.cpp
    assistentsperre.cpp
    assistentvorbereitung.cpp
    assistentvorschlag.cpp
    assistentwerkzeuge.cpp
    videoformat.cpp
    grafikordnerdialog.h
    grafikordnerdialog.cpp
    videosaetze.h
    videosaetze.cpp
    videovorlage.cpp
    videobeispiel.cpp
    vorlagenprobe.cpp
    videoeditor.h
    videoeditor.cpp
    videoeditorprobe.cpp
    videosignalzeile.h
    videotasten.h
    videosignalzeile.cpp
    videotasten.cpp
    wachhalten.h
    wachhalten.cpp
    videobrowser.h
    videobrowser.cpp
    videondi.cpp
    videoomt.cpp
    videodecklink.cpp
    videofernsteuerung.h
    videofernsteuerung.cpp
    ${TANZTURNIER_ICON_ICNS}
    ${TANZTURNIER_ICON_RC}
)

set_target_properties(tanzturnier PROPERTIES
    MACOSX_BUNDLE_ICON_FILE "tanzturnier.icns"
    # Sonst trägt Qt „com.yourcompany…“ ein. Nicht mehr ändern: macOS merkt sich daran und an
    # der Signatur, was der Benutzer erlaubt hat (lokales Netz, Schlüsselbund).
    MACOSX_BUNDLE_GUI_IDENTIFIER "de.tanzturnier.tanzturnier"
)
if(WIN32)
    # Zweite Datei im Programmordner: startet tanzturnier.exe --checkin. Laufzeit fest
    # eingebunden, sie soll ohne DLLs daneben starten und notfalls eine Meldung zeigen.
    add_executable(checkinstarter WIN32 checkinstarter_win.cpp ${TANZTURNIER_ICON_RC})
    set_target_properties(checkinstarter PROPERTIES OUTPUT_NAME "Tanzturnier Check-in" AUTOMOC OFF
        MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    target_compile_definitions(checkinstarter PRIVATE UNICODE _UNICODE)
    if(MINGW)
        target_link_options(checkinstarter PRIVATE -municode -static)
    endif()
    add_dependencies(tanzturnier checkinstarter)
endif()
# Mehrplatz Stufe 2a: Kopplung Veranstaltung <-> Netzmodul, ohne Oberfläche
# (eigene Bibliothek, damit tst_netzbetrieb sie ohne Fenster prüfen kann).
add_library(netzbetrieb STATIC netzbetrieb.h netzbetrieb.cpp
    netzablage.h netzablage.cpp netzanzeige.h netzanzeige.cpp netzauftrag.h netzauftrag.cpp netzeinstellungen.h netzeinstellungen.cpp netzhauptrechner.h netzhauptrechner.cpp netzkopfverlauf.h netzkopfverlauf.cpp netzstatus.h netzstatus.cpp
    netzteile.h netzteile.cpp netzvergleich.h netzvergleich.cpp pruefliste.h pruefliste.cpp selbstbereitstellung.h selbstbereitstellung.cpp)
target_include_directories(netzbetrieb PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(netzbetrieb PUBLIC flugschreiber kern daten esv netz Qt6::Core Qt6::Network Qt6::WebSockets)

# Logik hinter Hauptfenster und Ablaufseite, ohne Oberfläche: testbar ohne Fenster.
add_library(ablauflogik STATIC digiabgabe.h digiabgabe.cpp esvnachlauf.h esvnachlauf.cpp netzabgleich.h netzabgleich.cpp regelstandabgleich.h regelstandabgleich.cpp seitenleistenstand.h seitenleistenstand.cpp seitensperre.h seitensperre.cpp
    turnierfilter.h turnierfilter.cpp turniertitel.h turniertitel.cpp webstand.h webstand.cpp)
target_include_directories(ablauflogik PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(ablauflogik PUBLIC kern daten server texte sprache Qt6::Core)
# Anteil des Hauptfensters: gezeigte Seite wiederfinden, Fenstertitel
target_sources(ablauflogik PRIVATE seitenwahl.h seitenwahl.cpp fenstertitel.h fenstertitel.cpp)
# Anteil der Ablaufseite
target_sources(ablauflogik PRIVATE namenstext.h namenstext.cpp papierstand.h papierstand.cpp zettelpruefung.h zettelpruefung.cpp
    auslosungstext.h auslosungstext.cpp gerichtstext.h gerichtstext.cpp statuszeile.h statuszeile.cpp
    stichrundentext.h stichrundentext.cpp qualifikationstext.h qualifikationstext.cpp vermerktext.h vermerktext.cpp)
# Anzeige der digitalen Wertung ohne Fenster.
target_sources(ablauflogik PRIVATE digistand.h digistand.cpp)
target_link_libraries(ablauflogik PUBLIC diagnose)
# Anteil des Zeitplans
target_sources(ablauflogik PRIVATE achsenblock.h zeitplantexte.h zeitplantexte.cpp zeitplantabelle.h zeitplantabelle.cpp
    zeitplanachse.h zeitplanachse.cpp zeitplanvorrat.h zeitplanvorrat.cpp zeitplanhinweise.h zeitplanhinweise.cpp
    zeitplanstand.h zeitplanstand.cpp zeitplanablage.h zeitplanablage.cpp planstand.h planstand.cpp)
# Anteil von Turnier, Startliste und Endrunde
target_sources(ablauflogik PRIVATE ergebniszeilen.h ergebniszeilen.cpp endrundentext.h endrundentext.cpp startlistentext.h startlistentext.cpp
    leitungswechsel.h leitungswechsel.cpp turnierkopie.h turnierkopie.cpp turnierangaben.h turnierangaben.cpp
    fassungstext.h fassungstext.cpp zuteilungstext.h zuteilungstext.cpp)
# Anteil des Check-ins: der Entwurf je Paar, Texte und Trefferliste.
target_sources(ablauflogik PRIVATE checkintexte.h checkintexte.cpp paarcheckin.h paarcheckin.cpp)
# Anteil der Seiten „Starter“ und „Wertungsrichter“
target_sources(ablauflogik PRIVATE starterauskunft.h starterauskunft.cpp zweabgleich.h zweabgleich.cpp)
# Anteil der absoluten Wertung (AJS)
target_sources(ablauflogik PRIVATE ajsausfall.h ajsausfall.cpp ajstexte.h ajstexte.cpp ajszettel.h ajszettel.cpp ajsfolgerunde.h ajsfolgerunde.cpp)
# Anteil der Seite „Runden“
target_sources(ablauflogik PRIVATE kreuzrundenstand.h kreuzrundenstand.cpp auslosungseingabe.h auslosungseingabe.cpp)
# Anteil der Eingabemaske „alle Wertungsrichter nebeneinander“
target_sources(ablauflogik PRIVATE maskeninhalt.h maskeninhalt.cpp)

# Anteil der Dialoge: Sperre eines Starters, Hoffnungsrunde, Stichrunde
target_sources(ablauflogik PRIVATE sperrtext.h sperrtext.cpp hoffnungsrundentext.h hoffnungsrundentext.cpp
    stichrundenzettel.h stichrundenzettel.cpp startnummerntext.h startnummerntext.cpp
    ablaufuebersichttext.h ablaufuebersichttext.cpp)

# Anteil der Personalplanung
target_sources(ablauflogik PRIVATE personalplantexte.h personalplantexte.cpp)

# Liste der Unterlagen: eigene Bibliothek, weil sie bei den Ausdrucken nachfragt (druck braucht Qt6::PrintSupport).
add_library(unterlagen STATIC druckauswahl.h druckauswahl.cpp unterlagenliste.h unterlagenliste.cpp)
target_link_libraries(unterlagen PUBLIC ablauflogik druck)

target_link_libraries(tanzturnier PRIVATE assistent diagnose kern daten druck server htmlexport tvexport feedversand heatdrawversand heatdrawattrappe upload online wdsf lizenz updatespiegel esv esvnetz esvattrappe wdsfattrappe netzbetrieb ablauflogik unterlagen sprache systemfarben videoszene Qt6::Widgets Qt6::PrintSupport http
    Qt6::GuiPrivate) # QRhi in videogpu.cpp (ADR-24)
if(TARGET Qt6::Multimedia)
    target_link_libraries(tanzturnier PRIVATE Qt6::Multimedia)
    set_property(SOURCE hintergrundvideo.cpp APPEND PROPERTY COMPILE_DEFINITIONS TANZTURNIER_HINTERGRUNDVIDEO)
endif()
target_sources(tanzturnier PRIVATE kopierdialog.h kopierdialog.cpp)
tz_vorkompiliert(tanzturnier STD CORE NETZ GUI FENSTER)
# windows.h und C++/WinRT vertragen die Qt-Makros (emit, slots) nicht vorneweg.
set_source_files_properties(main.cpp wachhalten.cpp videodecklink.cpp videosignal.cpp
    nativ/winui.cpp nativ/rahmen_win.cpp nativ/formular_win.cpp PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
if(APPLE)
    target_link_libraries(tanzturnier PRIVATE rahmenmac "-framework IOKit" "-framework CoreFoundation" "-framework Foundation" objc) # wachhalten.cpp, DeckLink
    # Mit clang++ binden (swiftc versteht Schalter aus Qt/Homebrew nicht); die
    # Swift-Bibliotheken liegen im SDK, zur Laufzeit in /usr/lib/swift.
    set_target_properties(tanzturnier PROPERTIES LINKER_LANGUAGE CXX)
    execute_process(COMMAND xcrun --sdk macosx --show-sdk-path OUTPUT_VARIABLE TZ_SDK OUTPUT_STRIP_TRAILING_WHITESPACE)
    execute_process(COMMAND xcrun --find swiftc OUTPUT_VARIABLE TZ_SWIFTC OUTPUT_STRIP_TRAILING_WHITESPACE)
    get_filename_component(TZ_SWIFTBIN "${TZ_SWIFTC}" DIRECTORY)
    target_link_directories(tanzturnier PRIVATE "${TZ_SDK}/usr/lib/swift" "${TZ_SWIFTBIN}/../lib/swift/macosx")
    target_link_options(tanzturnier PRIVATE "LINKER:-rpath,/usr/lib/swift")
elseif(MSVC)
    target_link_libraries(tanzturnier PRIVATE winui)
    set_source_files_properties(nativ/rahmen_win.cpp PROPERTIES COMPILE_OPTIONS "/bigobj")
    # WinUI-Laufzeit neben das Programm legen (Start ohne Installation).
    add_custom_command(TARGET tanzturnier POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${WINUI_LAUFZEIT}" "$<TARGET_FILE_DIR:tanzturnier>"
        VERBATIM)
    install(DIRECTORY "${WINUI_LAUFZEIT}/" DESTINATION bin)
endif()
# Nur an main.cpp: Die Nummer wechselt mit jedem Commit, am ganzen Ziel würde sonst alles neu übersetzt.
set_property(SOURCE main.cpp APPEND PROPERTY COMPILE_DEFINITIONS TANZTURNIER_VERSION="${PROJECT_VERSION}")

if(BUILD_TESTING)
    add_executable(tst_netzbetrieb tst_netzbetrieb.cpp)
    target_link_libraries(tst_netzbetrieb PRIVATE netzbetrieb Qt6::Test)
    add_test(NAME tst_netzbetrieb COMMAND tst_netzbetrieb)
    add_executable(tst_pruefliste tst_pruefliste.cpp)
    target_link_libraries(tst_pruefliste PRIVATE netzbetrieb Qt6::Test)
    add_test(NAME tst_pruefliste COMMAND tst_pruefliste)
    # Dessen Teile ohne Netz: Ausschnitte, Anzeige, Dateien, Vergleich.
    add_executable(tst_netzteile tst_netzteile.cpp)
    target_link_libraries(tst_netzteile PRIVATE netzbetrieb Qt6::Test)
    add_test(NAME tst_netzteile COMMAND tst_netzteile)
    # Logik ohne Oberfläche (ablauflogik); englische Texte liegen in sprache.
    foreach(t tst_digiabgabe tst_esvnachlauf tst_netzabgleich tst_regelstandabgleich tst_seitenleistenstand tst_seitensperre tst_seitenwahl tst_turnierfilter tst_turniertitel tst_webstand)
        add_executable(${t} ${t}.cpp)
        target_include_directories(${t} PRIVATE ${PROJECT_SOURCE_DIR}/tests)
        target_link_libraries(${t} PRIVATE ablauflogik Qt6::Test)
        target_compile_definitions(${t} PRIVATE TZ_REGELWERK_ORDNER="${PROJECT_SOURCE_DIR}/regelwerk"
            TZ_REVISION8="${PROJECT_SOURCE_DIR}/tests/daten/regelwerke/wdsf-2027-revision8/wdsf-2027.json")
        add_test(NAME ${t} COMMAND ${t})
    endforeach()
    # Logik der Ablaufseite (ablauflogik), ohne Fenster.
    foreach(t tst_zettelpruefung tst_unterlagenliste tst_auslosungstext tst_gerichtstext tst_seitentexte tst_dialogtexte)
        add_executable(${t} ${t}.cpp)
        target_include_directories(${t} PRIVATE ${PROJECT_SOURCE_DIR}/tests)
        target_link_libraries(${t} PRIVATE ablauflogik Qt6::Test)
        target_compile_definitions(${t} PRIVATE TZ_REGELWERK_ORDNER="${PROJECT_SOURCE_DIR}/regelwerk")
        add_test(NAME ${t} COMMAND ${t})
        set_tests_properties(${t} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    endforeach()
    target_link_libraries(tst_unterlagenliste PRIVATE unterlagen)
    # Die Dialoge zum Turnierablauf einzeln, ohne Ablaufseite.
    add_executable(tst_ablaufdialoge tst_ablaufdialoge.cpp ablaufdialog.h ablaufdialog.cpp
        ausfalldialog.h ausfalldialog.cpp nichtangetretendialog.h nichtangetretendialog.cpp rueckzugdialog.h rueckzugdialog.cpp
        schrittdialog.h schrittdialog.cpp verwarnungdialog.h verwarnungdialog.cpp trickdialog.h trickdialog.cpp
        solotaenzedialog.h solotaenzedialog.cpp startfolgedialog.h startfolgedialog.cpp nachmeldedialog.h nachmeldedialog.cpp)
    target_include_directories(tst_ablaufdialoge PRIVATE ${PROJECT_SOURCE_DIR}/tests)
    target_link_libraries(tst_ablaufdialoge PRIVATE ablauflogik esvnetz server Qt6::Widgets Qt6::Test)
    target_compile_definitions(tst_ablaufdialoge PRIVATE TZ_REGELWERK_ORDNER="${PROJECT_SOURCE_DIR}/regelwerk")
    add_test(NAME tst_ablaufdialoge COMMAND tst_ablaufdialoge)
    set_tests_properties(tst_ablaufdialoge PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    foreach(t tst_digistand)
        add_executable(${t} ${t}.cpp)
        target_link_libraries(${t} PRIVATE ablauflogik Qt6::Test)
        add_test(NAME ${t} COMMAND ${t})
    endforeach()
    # Was Zeitplan und Turnierseiten zeigen und ablegen, ohne Oberfläche.
    foreach(t tst_zeitplanseite tst_turnierseiten tst_checkinseiten tst_stammseiten tst_ajslogik tst_rundenseiten tst_maskeninhalt tst_personalplantexte)
        add_executable(${t} ${t}.cpp)
        target_include_directories(${t} PRIVATE ${PROJECT_SOURCE_DIR}/tests)
        target_link_libraries(${t} PRIVATE ablauflogik Qt6::Test)
        target_compile_definitions(${t} PRIVATE TZ_REGELWERK_ORDNER="${PROJECT_SOURCE_DIR}/regelwerk")
        add_test(NAME ${t} COMMAND ${t})
    endforeach()
    # Auskunft auf der Befehlszeile, auch ohne Bildschirm.
    add_executable(tst_aufruf tst_aufruf.cpp)
    target_link_libraries(tst_aufruf PRIVATE Qt6::Core Qt6::Test)
    target_compile_definitions(tst_aufruf PRIVATE TZ_PROGRAMM="$<TARGET_FILE:tanzturnier>" TZ_VERSION="${PROJECT_VERSION}")
    add_dependencies(tst_aufruf tanzturnier)
    add_test(NAME tst_aufruf COMMAND tst_aufruf)
    # Große Veranstaltung: Kein Schritt darf die Oberfläche lange anhalten (misst Zeiten, deshalb allein).
    add_test(NAME messlauf COMMAND tanzturnier --messlauf)
    set_tests_properties(messlauf PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" RUN_SERIAL TRUE TIMEOUT 240)
    # Übersicht der Abläufe: beide Senioren-Cups mit Namen, Spalte „Danach“ ganz zu lesen.
    add_test(NAME app_ablaufuebersicht COMMAND tanzturnier --selbsttest)
    set_tests_properties(app_ablaufuebersicht PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;TANZTURNIER_SELBSTTEST_TEIL=ablaufuebersicht")
    # Webserver-Adresse in der Statuszeile öffnet die Seite im Browser.
    add_test(NAME app_webadresse COMMAND tanzturnier --selbsttest)
    set_tests_properties(app_webadresse PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;TANZTURNIER_SELBSTTEST_TEIL=webadresse")
    # Serienwertung der Senioren-Cups: Fenster, Dateien, Abschluss doppelt, Druck.
    add_test(NAME app_serienwertung COMMAND tanzturnier --selbsttest)
    set_tests_properties(app_serienwertung PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;TANZTURNIER_SELBSTTEST_TEIL=serienwertung")
    # Fenster passen auf den Bildschirm, Dialoge wachsen, wenn später Text dazukommt.
    # Alle größeren Fenster auf 1280 x 720 Punkten, je Schriftgröße und Sprache (layoutselbsttest.cpp). Maße gelten für den Qt-Stil.
    if(UNIX AND NOT APPLE)
        foreach(_fall "96 de" "110 de" "144 en")
            separate_arguments(_fall)
            list(GET _fall 0 _dpi)
            list(GET _fall 1 _sprache)
            # Ersatzbildschirm mit dieser Schriftgröße; QT_FONT_DPI wirkt auf „offscreen“ nicht.
            set(_schirm "${CMAKE_CURRENT_BINARY_DIR}/bildschirm-${_dpi}.json")
            file(WRITE "${_schirm}" "{\"screens\": [{\"name\": \"Probe\", \"x\": 0, \"y\": 0, \"width\": 1280, \"height\": 720, \"logicalDpi\": ${_dpi}}]}\n")
            add_test(NAME app_layout_${_dpi} COMMAND tanzturnier --selbsttest)
            set_tests_properties(app_layout_${_dpi} PROPERTIES ENVIRONMENT
                "QT_QPA_PLATFORM=offscreen:configfile=${_schirm};QT_ENABLE_HIGHDPI_SCALING=0;TANZTURNIER_SELBSTTEST_TEIL=layout;TANZTURNIER_SPRACHE=${_sprache}")
        endforeach()
    endif()

    add_executable(tst_fenstergroesse tst_fenstergroesse.cpp)
    target_link_libraries(tst_fenstergroesse PRIVATE systemfarben Qt6::Widgets Qt6::Test)
    add_test(NAME tst_fenstergroesse COMMAND tst_fenstergroesse)
    set_tests_properties(tst_fenstergroesse PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    # Turnierfenster und Hauptfenster lassen sich frei wechseln, der Abbau bleibt beim Hauptfenster.
    add_executable(tst_spaltenbreiten tst_spaltenbreiten.cpp)
    target_link_libraries(tst_spaltenbreiten PRIVATE systemfarben Qt6::Widgets Qt6::Test)
    add_test(NAME tst_spaltenbreiten COMMAND tst_spaltenbreiten)
    set_tests_properties(tst_spaltenbreiten PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

    # Mausrad über Feldern in Listen und rollenden Seiten.
    add_executable(tst_radsperre tst_radsperre.cpp)
    target_link_libraries(tst_radsperre PRIVATE systemfarben Qt6::Widgets Qt6::Test)
    add_test(NAME tst_radsperre COMMAND tst_radsperre)
    set_tests_properties(tst_radsperre PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

    add_executable(tst_freiesfenster tst_freiesfenster.cpp)
    target_link_libraries(tst_freiesfenster PRIVATE systemfarben Qt6::Widgets Qt6::Test)
    add_test(NAME tst_freiesfenster COMMAND tst_freiesfenster)
    set_tests_properties(tst_freiesfenster PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    # Balken beim Warten auf die ESV: voll genau beim Abbruch.
    add_executable(tst_esvwartebalken tst_esvwartebalken.cpp esvwartebalken.h esvwartebalken.cpp)
    target_include_directories(tst_esvwartebalken PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/src)
    target_link_libraries(tst_esvwartebalken PRIVATE esvnetz sprache systemfarben Qt6::Widgets Qt6::Test)
    add_test(NAME tst_esvwartebalken COMMAND tst_esvwartebalken)
    set_tests_properties(tst_esvwartebalken PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    # Bericht nach einer Übernahme aus ESV oder WDSF: kurz, Einzelheiten zugeklappt.
    add_executable(tst_importbericht tst_importbericht.cpp importbericht.h importbericht.cpp)
    target_include_directories(tst_importbericht PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/src)
    target_link_libraries(tst_importbericht PRIVATE Qt6::Widgets Qt6::Test)
    add_test(NAME tst_importbericht COMMAND tst_importbericht)
    set_tests_properties(tst_importbericht PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    # AJS-Erfassungsmaske: Tippfolge, die früher abstürzte (Item nach Neuaufbau benutzt).
    add_executable(tst_ajsdialog tst_ajsdialog.cpp ajsdialog.h ajsdialog.cpp ajsausfallfrage.h ajsausfallfrage.cpp ajsfestlegungsseite.h ajsfestlegungsseite.cpp eingabetabelle.h eingabetabelle.cpp entscheidungsdialog.h entscheidungsdialog.cpp)
    target_include_directories(tst_ajsdialog PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/src)
    target_link_libraries(tst_ajsdialog PRIVATE ablauflogik kern daten sprache systemfarben Qt6::Widgets Qt6::Test)
    target_compile_definitions(tst_ajsdialog PRIVATE TZ_REGELWERK_ORDNER="${PROJECT_SOURCE_DIR}/regelwerk")
    add_test(NAME tst_ajsdialog COMMAND tst_ajsdialog)
    set_tests_properties(tst_ajsdialog PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    # Startgelder festlegen: Filter, Vormerken, Rückfragen, Sperren, Zurücknehmen.
    add_executable(tst_startgeldzuweisung tst_startgeldzuweisung.cpp startgeldzuweisung.h startgeldzuweisung.cpp)
    target_include_directories(tst_startgeldzuweisung PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/src)
    target_link_libraries(tst_startgeldzuweisung PRIVATE kern daten sprache systemfarben Qt6::Widgets Qt6::Test)
    add_test(NAME tst_startgeldzuweisung COMMAND tst_startgeldzuweisung)
    set_tests_properties(tst_startgeldzuweisung PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    # Dialog „Sicherungen“: liest nur die gewählte Datei.
    add_executable(tst_sicherungsdialog tst_sicherungsdialog.cpp sicherungsdialog.h sicherungsdialog.cpp)
    target_include_directories(tst_sicherungsdialog PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/src)
    target_link_libraries(tst_sicherungsdialog PRIVATE kern daten sprache systemfarben Qt6::Widgets Qt6::Test)
    add_test(NAME tst_sicherungsdialog COMMAND tst_sicherungsdialog)
    set_tests_properties(tst_sicherungsdialog PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    # Automatischer Webseiten-Export: zurückgenommenes Ergebnis, geöffnete Kopie.
    add_executable(tst_liveexport tst_liveexport.cpp liveexport.h liveexport.cpp)
    target_include_directories(tst_liveexport PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/src)
    target_link_libraries(tst_liveexport PRIVATE kern daten htmlexport upload sprache Qt6::Widgets Qt6::Test)
    add_test(NAME tst_liveexport COMMAND tst_liveexport)
    set_tests_properties(tst_liveexport PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    # Automatischer TV-/Grafik-Export: Korrektur, Kopie, ausgefallener Ordner.
    add_executable(tst_tvliveexport tst_tvliveexport.cpp tvliveexport.h tvliveexport.cpp)
    target_include_directories(tst_tvliveexport PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/src)
    target_link_libraries(tst_tvliveexport PRIVATE kern daten tvexport Qt6::Core Qt6::Test)
    add_test(NAME tst_tvliveexport COMMAND tst_tvliveexport)
    # Ergebnisdaten: Zähler vor den Dateien, Kopie, belegter Ordner, Dialog.
    add_executable(tst_feedausgabe tst_feedausgabe.cpp feedausgabe.h feedausgabe.cpp feeddialog.h feeddialog.cpp)
    target_include_directories(tst_feedausgabe PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/src)
    target_link_libraries(tst_feedausgabe PRIVATE kern daten feedversand feedempfaenger upload sprache systemfarben Qt6::Widgets Qt6::Test)
    add_test(NAME tst_feedausgabe COMMAND tst_feedausgabe)
    set_tests_properties(tst_feedausgabe PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    # HeatDraw: Schalter, Kopie, Neustart, Dialog, gegen die Attrappe.
    add_executable(tst_heatdrawausgabe tst_heatdrawausgabe.cpp heatdrawausgabe.h heatdrawausgabe.cpp heatdrawdialog.h heatdrawdialog.cpp)
    target_include_directories(tst_heatdrawausgabe PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/tests)
    target_link_libraries(tst_heatdrawausgabe PRIVATE kern daten heatdrawversand heatdrawattrappe sprache systemfarben Qt6::Widgets Qt6::Test)
    add_test(NAME tst_heatdrawausgabe COMMAND tst_heatdrawausgabe)
    set_tests_properties(tst_heatdrawausgabe PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    # Kombinierte Turniere: alle Ausgaben mit Plätzen gegeneinander, samt Texten der Videoausgabe.
    add_executable(tst_endstand tst_endstand.cpp videoautomatik.cpp)
    target_include_directories(tst_endstand PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/src)
    target_link_libraries(tst_endstand PRIVATE kern daten druck esv feed htmlexport tvexport sprache videoszene Qt6::Widgets Qt6::Test)
    target_compile_definitions(tst_endstand PRIVATE TZ_REGELWERK_ORDNER="${PROJECT_SOURCE_DIR}/regelwerk")
    add_test(NAME tst_endstand COMMAND tst_endstand)
    set_tests_properties(tst_endstand PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    # Texte der Einblendungen: Herkunft, Funktion, Ort und die Punkte eines Tanzes.
    add_executable(tst_videotexte tst_videotexte.cpp)
    target_include_directories(tst_videotexte PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/src)
    target_link_libraries(tst_videotexte PRIVATE kern daten videoszene Qt6::Test)
    target_compile_definitions(tst_videotexte PRIVATE TZ_REGELWERK_ORDNER="${PROJECT_SOURCE_DIR}/regelwerk")
    add_test(NAME tst_videotexte COMMAND tst_videotexte)
    set_tests_properties(tst_videotexte PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    # Alle Felder der Einblendungen gegen tests/daten/videoszenen.txt; neu schreiben mit TANZTURNIER_VIDEOSZENEN_NEU=1.
    add_executable(tst_videoszenen tst_videoszenen.cpp tst_szenenabzug.h)
    target_include_directories(tst_videoszenen PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/src)
    target_link_libraries(tst_videoszenen PRIVATE kern daten videoszene Qt6::Test)
    target_compile_definitions(tst_videoszenen PRIVATE TZ_TESTDATEN="${PROJECT_SOURCE_DIR}/tests/daten"
        TZ_REGELWERK_ORDNER="${PROJECT_SOURCE_DIR}/regelwerk")
    add_test(NAME tst_videoszenen COMMAND tst_videoszenen)
    set_tests_properties(tst_videoszenen PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    # Lagen des Video-Prüfstands gegen tests/daten/videolagen.txt; neu schreiben mit TANZTURNIER_VIDEOLAGEN_NEU=1.
    add_executable(tst_videolagen tst_videolagen.cpp videolagen.h videolagen.cpp demodaten.h demodaten.cpp)
    target_include_directories(tst_videolagen PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/src)
    target_link_libraries(tst_videolagen PRIVATE kern daten Qt6::Test)
    target_compile_definitions(tst_videolagen PRIVATE TZ_TESTDATEN="${PROJECT_SOURCE_DIR}/tests/daten"
        TZ_REGELWERK_ORDNER="${PROJECT_SOURCE_DIR}/regelwerk")
    add_test(NAME tst_videolagen COMMAND tst_videolagen)
    add_executable(tst_videofreigaben tst_videofreigaben.cpp videofreigaben.h videofreigaben.cpp videolagen.h videolagen.cpp demodaten.h demodaten.cpp)
    target_include_directories(tst_videofreigaben PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/src)
    target_link_libraries(tst_videofreigaben PRIVATE kern daten videoszene Qt6::Test)
    target_compile_definitions(tst_videofreigaben PRIVATE TZ_REGELWERK_ORDNER="${PROJECT_SOURCE_DIR}/regelwerk")
    add_test(NAME tst_videofreigaben COMMAND tst_videofreigaben)
    add_executable(tst_videoauswahl tst_videoauswahl.cpp videoauswahl.h videoauswahl.cpp videovorlagenwahl.h videovorlagenwahl.cpp videolagen.h videolagen.cpp demodaten.h demodaten.cpp)
    target_include_directories(tst_videoauswahl PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/src)
    target_link_libraries(tst_videoauswahl PRIVATE kern daten videoszene Qt6::Test)
    target_compile_definitions(tst_videoauswahl PRIVATE TZ_REGELWERK_ORDNER="${PROJECT_SOURCE_DIR}/regelwerk")
    add_test(NAME tst_videoauswahl COMMAND tst_videoauswahl)
    add_executable(tst_videosendung tst_videosendung.cpp videosendung.h videosendung.cpp videoautomatik.h videoautomatiklauf.h videoautomatiklauf.cpp videolagen.h videolagen.cpp demodaten.h demodaten.cpp)
    target_include_directories(tst_videosendung PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/src)
    target_link_libraries(tst_videosendung PRIVATE kern daten videoszene Qt6::Test)
    target_compile_definitions(tst_videosendung PRIVATE TZ_REGELWERK_ORDNER="${PROJECT_SOURCE_DIR}/regelwerk")
    add_test(NAME tst_videosendung COMMAND tst_videosendung)
    add_executable(tst_videolayout tst_videolayout.cpp)
    target_link_libraries(tst_videolayout PRIVATE videoszene Qt6::Test)
    add_test(NAME tst_videolayout COMMAND tst_videolayout)
    add_executable(tst_videoplatzhalter tst_videoplatzhalter.cpp)
    target_link_libraries(tst_videoplatzhalter PRIVATE videoszene Qt6::Test)
    add_test(NAME tst_videoplatzhalter COMMAND tst_videoplatzhalter)
    # Layouts aus Elementen und Beispielszenen gegen tests/daten/videovorlagen.txt; neu schreiben mit TANZTURNIER_VIDEOVORLAGEN_NEU=1.
    add_executable(tst_videobeispiel tst_videobeispiel.cpp tst_szenenabzug.h videobeispiel.cpp demodaten.h demodaten.cpp)
    target_include_directories(tst_videobeispiel PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/src)
    target_link_libraries(tst_videobeispiel PRIVATE kern daten videoszene Qt6::Test)
    target_compile_definitions(tst_videobeispiel PRIVATE TZ_TESTDATEN="${PROJECT_SOURCE_DIR}/tests/daten"
        TZ_REGELWERK_ORDNER="${PROJECT_SOURCE_DIR}/regelwerk")
    add_test(NAME tst_videobeispiel COMMAND tst_videobeispiel)
    # Veranstaltungsordner: Unterordner je Veranstaltung, Einordnen alter Bestände.
    add_executable(tst_ordner tst_ordner.cpp ordner.h ordner.cpp)
    target_include_directories(tst_ordner PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/src)
    target_link_libraries(tst_ordner PRIVATE kern daten Qt6::Core Qt6::Test)
    add_test(NAME tst_ordner COMMAND tst_ordner)
    # Datei der Veranstaltung: entprelltes Speichern, fremde Änderung, Sperre, Speicherfehler.
    add_executable(tst_veranstaltungsdatei tst_veranstaltungsdatei.cpp veranstaltungsdatei.h veranstaltungsdatei.cpp ordner.h ordner.cpp)
    target_include_directories(tst_veranstaltungsdatei PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/src)
    target_link_libraries(tst_veranstaltungsdatei PRIVATE kern daten diagnose server sprache systemfarben Qt6::Widgets Qt6::Test)
    add_test(NAME tst_veranstaltungsdatei COMMAND tst_veranstaltungsdatei)
    set_tests_properties(tst_veranstaltungsdatei PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    # Entscheidungsdialog der Turnierleitung (Regel-Engine Schritt 8).
    add_executable(tst_entscheidungsdialog tst_entscheidungsdialog.cpp entscheidungsdialog.h entscheidungsdialog.cpp)
    target_include_directories(tst_entscheidungsdialog PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/src)
    target_link_libraries(tst_entscheidungsdialog PRIVATE kern daten sprache systemfarben Qt6::Widgets Qt6::Test)
    target_compile_definitions(tst_entscheidungsdialog PRIVATE TZ_SCHEMA2="${PROJECT_SOURCE_DIR}/tests/daten/regelwerke/schema2"
        TZ_REGELWERK_ORDNER="${PROJECT_SOURCE_DIR}/regelwerk")
    add_test(NAME tst_entscheidungsdialog COMMAND tst_entscheidungsdialog)
    set_tests_properties(tst_entscheidungsdialog PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()

# Mitgelieferte Regelwerke als Ressource (":/regelwerk/*.json"), schreibgeschützt und maßgeblich
qt_add_resources(tanzturnier "regelwerk"
    PREFIX "/regelwerk"
    BASE "${CMAKE_SOURCE_DIR}/regelwerk"
    FILES "${CMAKE_SOURCE_DIR}/regelwerk/dtv-tso-2026.json" "${CMAKE_SOURCE_DIR}/regelwerk/dtv-tso-2027.json"
          "${CMAKE_SOURCE_DIR}/regelwerk/wdsf-2025.json" "${CMAKE_SOURCE_DIR}/regelwerk/wdsf-2026.json"
          "${CMAKE_SOURCE_DIR}/regelwerk/wdsf-2027.json" "${CMAKE_SOURCE_DIR}/regelwerk/taf-2027.json"
          "${CMAKE_SOURCE_DIR}/regelwerk/dtv-aufstieg.json" # Startbuch-Grenzen im Check-in
)

# Anwenderdokumentation für den KI-Assistenten; welche Abschnitte, steht in assistenthilfe.cpp.
set(_hilfe_dateien)
foreach(_h hilfe-turniertag eingabemasken digitale-wertung digi-app zeitplan personalplanung veranstaltung-pruefen drucklisten
           tablet-turnierleitung saalmonitor videoausgabe testmodus diagnose assistent)
    list(APPEND _hilfe_dateien "${PROJECT_SOURCE_DIR}/docs/${_h}.md")
endforeach()
qt_add_resources(tanzturnier "hilfe"
    PREFIX "/hilfe"
    BASE "${PROJECT_SOURCE_DIR}/docs"
    FILES ${_hilfe_dateien}
)

# Lizenzhinweise fremder Bestandteile (lizenzen/inhalt.tsv, docs/lizenzen-dritter.md):
# eingebettet für „Hilfe → Lizenzen Dritter …“ und als Ordner „Lizenzen“ im Paket.
set(_liz_quelle "${PROJECT_SOURCE_DIR}/lizenzen")
set(_liz_ziel "${CMAKE_CURRENT_BINARY_DIR}/lizenzhinweise") # nicht der Ordner neben dem Programm
file(REMOVE_RECURSE "${_liz_ziel}")
file(STRINGS "${_liz_quelle}/inhalt.tsv" _liz_zeilen ENCODING UTF-8)
set(_liz_dateien "${_liz_ziel}/inhalt.tsv")
set(_liz_liesmich "Lizenzen der Bestandteile von Tanzturnier\n\nTanzturnier steht unter der EUPL 1.2. Es enthält Bestandteile anderer Projekte\nunter deren Lizenzen; die Texte liegen in diesem Ordner. Was auf welcher\nPlattform mitgeliefert wird, steht jeweils hinter der Lizenz.\n\n")
configure_file("${_liz_quelle}/inhalt.tsv" "${_liz_ziel}/inhalt.tsv" COPYONLY)
foreach(_z IN LISTS _liz_zeilen)
    if(_z MATCHES "^#" OR _z STREQUAL "")
        continue()
    endif()
    string(REPLACE "\t" ";" _f "${_z}")
    list(GET _f 0 _datei)
    list(GET _f 1 _was)
    list(GET _f 2 _lizenz)
    list(GET _f 3 _wo)
    set(_von "${_liz_quelle}/${_datei}")
    if(_datei STREQUAL "Tanzturnier-EUPL-1.2.txt")
        set(_von "${PROJECT_SOURCE_DIR}/LICENSE")
    elseif(_datei STREQUAL "inter-ofl.txt")
        set(_von "${CMAKE_CURRENT_SOURCE_DIR}/assets/schrift/OFL.txt")
    elseif(_datei STREQUAL "barlow-ofl.txt")
        set(_von "${CMAKE_CURRENT_SOURCE_DIR}/assets/schrift/OFL-Barlow.txt")
    elseif(_datei STREQUAL "decklink.txt")
        set(_von "${PROJECT_SOURCE_DIR}/src/extern/decklink/LIZENZ.txt")
    elseif(_datei STREQUAL "windowsappsdk-license.txt")
        set(_von "${WINUI_SDK}/license.txt") # nur unter Windows vorhanden
    elseif(_datei STREQUAL "windowsappsdk-notice.txt")
        set(_von "${WINUI_SDK}/NOTICE.txt")
    endif()
    if(NOT EXISTS "${_von}")
        if(NOT _wo STREQUAL "Windows")
            message(FATAL_ERROR "Lizenzhinweis fehlt: ${_von} (lizenzen/inhalt.tsv)")
        endif()
        continue()
    endif()
    configure_file("${_von}" "${_liz_ziel}/${_datei}" COPYONLY)
    list(APPEND _liz_dateien "${_liz_ziel}/${_datei}")
    string(APPEND _liz_liesmich "${_datei}\n    ${_was}\n    ${_lizenz}; ${_wo}\n")
endforeach()
file(WRITE "${_liz_ziel}/LIESMICH.txt" "${_liz_liesmich}")
qt_add_resources(tanzturnier "lizenzen"
    PREFIX "/lizenzen"
    BASE "${_liz_ziel}"
    FILES ${_liz_dateien}
)
if(APPLE)
    add_custom_command(TARGET tanzturnier POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${_liz_ziel}" "$<TARGET_BUNDLE_CONTENT_DIR:tanzturnier>/Resources/Lizenzen"
        COMMAND ${CMAKE_COMMAND} -E rm -f "$<TARGET_BUNDLE_CONTENT_DIR:tanzturnier>/Resources/Lizenzen/inhalt.tsv"
        VERBATIM)
else()
    add_custom_command(TARGET tanzturnier POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${_liz_ziel}" "$<TARGET_FILE_DIR:tanzturnier>/Lizenzen"
        COMMAND ${CMAKE_COMMAND} -E rm -f "$<TARGET_FILE_DIR:tanzturnier>/Lizenzen/inhalt.tsv"
        VERBATIM)
    install(DIRECTORY "${_liz_ziel}/" DESTINATION Lizenzen PATTERN "inhalt.tsv" EXCLUDE)
endif()

# Programmlogo für Fenster, Dock und Paketierung.
qt_add_resources(tanzturnier "branding"
    PREFIX "/branding"
    BASE "${CMAKE_CURRENT_SOURCE_DIR}/assets"
    FILES "${CMAKE_CURRENT_SOURCE_DIR}/assets/tanzturnier-logo.png"
)

# Shader der Videoausgabe über die Grafikkarte (Quelltext und Erzeugung: assets/video/README.md)
qt_add_resources(tanzturnier "videoshader"
    PREFIX "/video"
    BASE "${CMAKE_CURRENT_SOURCE_DIR}/assets/video"
    FILES "${CMAKE_CURRENT_SOURCE_DIR}/assets/video/anzeige.vert.qsb"
          "${CMAKE_CURRENT_SOURCE_DIR}/assets/video/anzeige.frag.qsb"
)

# Seiten der Videoausgabe: Browserquelle und Bedienseite
qt_add_resources(tanzturnier "videoweb"
    PREFIX "/videoweb"
    BASE "${CMAKE_CURRENT_SOURCE_DIR}/web"
    FILES "${CMAKE_CURRENT_SOURCE_DIR}/web/quelle.html"
          "${CMAKE_CURRENT_SOURCE_DIR}/web/bedienen.html"
)

# Schrift der Videoeinblendungen (Herkunft und Lizenz: assets/schrift/README.md)
qt_add_resources(tanzturnier "videoschrift"
    PREFIX "/schrift"
    BASE "${CMAKE_CURRENT_SOURCE_DIR}/assets/schrift"
    FILES "${CMAKE_CURRENT_SOURCE_DIR}/assets/schrift/Inter-Regular.otf"
          "${CMAKE_CURRENT_SOURCE_DIR}/assets/schrift/Inter-Bold.otf"
          "${CMAKE_CURRENT_SOURCE_DIR}/assets/schrift/OFL.txt"
          # Schrift der mitgelieferten Grafiksätze
          "${CMAKE_CURRENT_SOURCE_DIR}/assets/schrift/BarlowSemiCondensed-Regular.ttf"
          "${CMAKE_CURRENT_SOURCE_DIR}/assets/schrift/BarlowSemiCondensed-SemiBold.ttf"
          "${CMAKE_CURRENT_SOURCE_DIR}/assets/schrift/BarlowSemiCondensed-Bold.ttf"
          "${CMAKE_CURRENT_SOURCE_DIR}/assets/schrift/BarlowExtraCondensed-Regular.ttf"
          "${CMAKE_CURRENT_SOURCE_DIR}/assets/schrift/OFL-Barlow.txt"
)

# Grafiksätze der Verbände als mitgelieferte Videovorlagen (assets/videosaetze/README.md)
file(GLOB TANZTURNIER_VIDEOSAETZE CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/assets/videosaetze/*/*.json"
     "${CMAKE_CURRENT_SOURCE_DIR}/assets/videosaetze/*/*.png" "${CMAKE_CURRENT_SOURCE_DIR}/assets/videosaetze/*/*.jpg")
qt_add_resources(tanzturnier "videosaetze"
    PREFIX "/videosaetze"
    BASE "${CMAKE_CURRENT_SOURCE_DIR}/assets/videosaetze"
    OPTIONS -no-compress # PNG und JPEG sind schon gepackt
    FILES ${TANZTURNIER_VIDEOSAETZE}
)

# Flaggen der Videoeinblendungen (Herkunft: assets/flaggen/README.md)
file(GLOB TANZTURNIER_FLAGGEN CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/assets/flaggen/*/*.png")
qt_add_resources(tanzturnier "flaggen"
    PREFIX "/flaggen"
    BASE "${CMAKE_CURRENT_SOURCE_DIR}/assets/flaggen"
    FILES ${TANZTURNIER_FLAGGEN}
)

# Deutsche Qt-Übersetzung (Standardknöpfe „Schließen“, „Abbrechen“, Kontextmenüs …)
# als Ressource ":/i18n/qtbase_de.qm" einbetten. So braucht kein Paket (macdeployqt,
# windeployqt --no-translations, Linux-Skript) den Übersetzungsordner mitzuliefern.
# main.cpp lädt die Ressource zuerst und fällt sonst auf QLibraryInfo::TranslationsPath zurück.
set(TANZTURNIER_QTBASE_DE "${QT6_INSTALL_PREFIX}/${QT6_INSTALL_TRANSLATIONS}/qtbase_de.qm")
if(EXISTS "${TANZTURNIER_QTBASE_DE}")
    message(STATUS "Qt-Übersetzung eingebettet: ${TANZTURNIER_QTBASE_DE}")
    set_source_files_properties("${TANZTURNIER_QTBASE_DE}" PROPERTIES QT_RESOURCE_ALIAS "qtbase_de.qm")
    qt_add_resources(tanzturnier "qtuebersetzung"
        PREFIX "/i18n"
        FILES "${TANZTURNIER_QTBASE_DE}"
    )
else()
    message(WARNING "qtbase_de.qm nicht gefunden (${TANZTURNIER_QTBASE_DE}); Qt-Standardknöpfe bleiben englisch, "
                    "sofern die Übersetzung nicht zur Laufzeit im Qt-Ordner liegt.")
endif()

# Übersetzungen der Oberfläche (docs/mehrsprachigkeit.md): uebersetzungen/*.ts.
# Eingebaut werden sie in src/texte; hier sammelt lupdate die Texte ein.
set(TANZTURNIER_TS "${CMAKE_CURRENT_SOURCE_DIR}/uebersetzungen/tanzturnier_en.ts")
find_package(Qt6LinguistTools ${Qt6_VERSION} QUIET)
if(Qt6LinguistTools_FOUND)
    # Quellen mit Texten der Oberfläche; Demo und Selbsttests nicht.
    file(GLOB TANZTURNIER_TEXTQUELLEN CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/*.h" "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp" "${PROJECT_SOURCE_DIR}/src/texte/kernvorlagen.inc"
        "${PROJECT_SOURCE_DIR}/src/online/*.h" "${PROJECT_SOURCE_DIR}/src/online/*.cpp"
        "${PROJECT_SOURCE_DIR}/src/heatdraw/heatdrawsender.h" "${PROJECT_SOURCE_DIR}/src/heatdraw/heatdrawsender.cpp"
        "${PROJECT_SOURCE_DIR}/src/feed/feedsender.h" "${PROJECT_SOURCE_DIR}/src/feed/feedsender.cpp"
        "${PROJECT_SOURCE_DIR}/src/update/*.h" "${PROJECT_SOURCE_DIR}/src/update/*.cpp"
        "${PROJECT_SOURCE_DIR}/src/assistent/zugang.h" "${PROJECT_SOURCE_DIR}/src/assistent/zugang.cpp"
        "${PROJECT_SOURCE_DIR}/src/diagnose/berichtsender.h" "${PROJECT_SOURCE_DIR}/src/diagnose/berichtsender.cpp"
        "${PROJECT_SOURCE_DIR}/src/diagnose/verbindungsbefund.h" "${PROJECT_SOURCE_DIR}/src/diagnose/verbindungsbefund.cpp"
        "${PROJECT_SOURCE_DIR}/src/wdsf/wdsfclient.h" "${PROJECT_SOURCE_DIR}/src/wdsf/wdsfclient.cpp"
        "${PROJECT_SOURCE_DIR}/src/wdsf/wdsfimport.h" "${PROJECT_SOURCE_DIR}/src/wdsf/wdsfimport.cpp" "${PROJECT_SOURCE_DIR}/src/wdsf/wdsfergebnisse.cpp" "${PROJECT_SOURCE_DIR}/src/wdsf/wdsfrangliste.cpp" "${PROJECT_SOURCE_DIR}/src/wdsf/wdsfbestand.cpp" "${PROJECT_SOURCE_DIR}/src/wdsf/wdsfupload.h" "${PROJECT_SOURCE_DIR}/src/wdsf/wdsfupload.cpp" "${PROJECT_SOURCE_DIR}/src/wdsf/wdsfoffizielle.h" "${PROJECT_SOURCE_DIR}/src/wdsf/wdsfoffizielle.cpp"
        "${PROJECT_SOURCE_DIR}/src/esv/esvclient.h" "${PROJECT_SOURCE_DIR}/src/esv/esvclient.cpp"
        "${PROJECT_SOURCE_DIR}/src/esv/esvimport.h" "${PROJECT_SOURCE_DIR}/src/esv/esvimport.cpp"
        "${PROJECT_SOURCE_DIR}/src/esv/esvrangliste.cpp"
        "${PROJECT_SOURCE_DIR}/src/esv/zweimport.h" "${PROJECT_SOURCE_DIR}/src/esv/zweimport.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/nativ/*.h" "${CMAKE_CURRENT_SOURCE_DIR}/nativ/*.cpp")
    list(FILTER TANZTURNIER_TEXTQUELLEN EXCLUDE REGEX "/(demo|optikfotos|videosignalprobe|videoeditorprobe|tst_[a-z]*|[a-z]*selbsttest)\\.(h|cpp)$")
    list(JOIN TANZTURNIER_TEXTQUELLEN "\n" TANZTURNIER_TEXTLISTE)
    set(TANZTURNIER_TEXTDATEI "${CMAKE_CURRENT_BINARY_DIR}/textquellen.lst")
    file(GENERATE OUTPUT "${TANZTURNIER_TEXTDATEI}" CONTENT "${TANZTURNIER_TEXTLISTE}\n")
    set(TANZTURNIER_LUPDATE Qt6::lupdate -locations none -no-obsolete -source-language de_DE -target-language en_GB
        "@${TANZTURNIER_TEXTDATEI}" -ts)
    # Neue und geänderte Texte in die .ts übernehmen: cmake --build … --target uebersetzungen
    add_custom_target(uebersetzungen COMMAND ${TANZTURNIER_LUPDATE} "${TANZTURNIER_TS}" VERBATIM)

    if(BUILD_TESTING)
        add_executable(tst_sprache tst_sprache.cpp)
        target_link_libraries(tst_sprache PRIVATE sprache Qt6::Test)
        target_compile_definitions(tst_sprache PRIVATE TZ_TS="${TANZTURNIER_TS}" TZ_QUELLEN="${PROJECT_SOURCE_DIR}/src")
        add_test(NAME tst_sprache COMMAND tst_sprache)
        set_tests_properties(tst_sprache PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
        # Klassen ohne Q_OBJECT suchen ihre Texte zur Laufzeit unter dem Namen der
        # Basisklasse und bleiben unübersetzt; lupdate meldet sie.
        add_test(NAME uebersetzungskontexte
            COMMAND ${TANZTURNIER_LUPDATE} "${CMAKE_CURRENT_BINARY_DIR}/kontexte_en.ts")
        set_tests_properties(uebersetzungskontexte PROPERTIES
            FAIL_REGULAR_EXPRESSION "Class '[^']*::[^']*' lacks Q_OBJECT;unknown namespace")
    endif()
endif()

if(WIN32)
    target_link_libraries(tanzturnier PRIVATE winmm) # Zeitgeber des Bildgebers, videosignal.cpp
endif()
