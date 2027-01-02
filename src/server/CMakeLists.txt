include(${PROJECT_SOURCE_DIR}/cmake/OpenSSL.cmake) # summenschutz.cpp, digifilm.cpp (AES-256-GCM)
add_library(server STATIC summenschutz.h summenschutz.cpp digifilm.h digifilm.cpp webserver.h webserver.cpp monitorfolge.h monitorfolge.cpp
    oeffentlichesergebnis.h oeffentlichesergebnis.cpp
    checkinterminal.h checkinterminal.cpp leitungszugang.h leitungszugang.cpp leitungsdaten.h leitungsdaten.cpp
    zeitplananzeige.h zeitplananzeige.cpp antwortsprache.h antwortsprache.cpp
    digidienst.h digidienst.cpp digidaten.h digihilfen.h digiregeln.h digiregeln.cpp digitexte.h digitexte.cpp
    digibogen.h digibogen.cpp digiauftrag.h digiauftrag.cpp digieingabe.h digieingabe.cpp digiablage.cpp digiprotokoll.h digiprotokoll.cpp digiabgleich.cpp digihandstand.h digihandstand.cpp
    digianzeige.h digianzeige.cpp digifreigabe.h digifreigabe.cpp
    digizustand.h digizustand.cpp digizugang.h digizugang.cpp
    digisuche.h digisuche.cpp digiverbindungen.h digiverbindungen.cpp
    qr/qrcode.h qr/qrcode.cpp)
target_include_directories(server PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(server PUBLIC flugschreiber kern texte daten http netz Qt6::Core Qt6::Network Qt6::WebSockets
    PRIVATE OpenSSL::Crypto)
tz_vorkompiliert(server STD CORE NETZ)

# Weboberfläche für Tablets und Monitore, vollständig eingebettet (offline).
qt_add_resources(server web
    PREFIX "/web"
    BASE "${CMAKE_CURRENT_SOURCE_DIR}/web"
    FILES web/index.html web/monitor.html web/tablet.html web/zeitplan.html web/zeitplan.js web/checkin.html web/checkin.css web/checkin.js web/app.css web/app.js
          web/digi/digi.html web/digi/digi.css web/digi/digi.js
          web/digi/verwaltung.html web/digi/verwaltung.js)
# Flaggen des Sprachknopfs, dieselben Bilder wie im Programm.
qt_add_resources(server webflaggen
    PREFIX "/web/flaggen"
    BASE "${PROJECT_SOURCE_DIR}/src/app/assets/flaggen/land"
    FILES "${PROJECT_SOURCE_DIR}/src/app/assets/flaggen/land/GER.png"
          "${PROJECT_SOURCE_DIR}/src/app/assets/flaggen/land/GBR.png")

if(BUILD_TESTING)
    add_executable(tst_server tst_server.cpp)
    target_link_libraries(tst_server PRIVATE server Qt6::Test Qt6::Network Qt6::WebSockets)
    target_include_directories(tst_server PRIVATE ${PROJECT_SOURCE_DIR}/tests) # testregelwerk.h
    target_compile_definitions(tst_server PRIVATE TZ_REGELWERK_ORDNER="${PROJECT_SOURCE_DIR}/regelwerk")
    add_test(NAME tst_server COMMAND tst_server)

    # Saalmonitor (Rotation): Bildschirmfolge und /api/monitor.
    add_executable(tst_monitor tst_monitor.cpp)
    target_link_libraries(tst_monitor PRIVATE server Qt6::Test Qt6::Network)
    add_test(NAME tst_monitor COMMAND tst_monitor)

    # Zeitplan-Displays, Saalmonitor-Bild „Zeitplan“ und Meldungen vom Tablet.
    add_executable(tst_zeitplananzeige tst_zeitplananzeige.cpp)
    target_link_libraries(tst_zeitplananzeige PRIVATE server Qt6::Test Qt6::Network)
    add_test(NAME tst_zeitplananzeige COMMAND tst_zeitplananzeige)

    # Tablet der Turnierleitung: Zugriffsschutz und Leitungsdaten.
    add_executable(tst_leitung tst_leitung.cpp)
    target_link_libraries(tst_leitung PRIVATE server Qt6::Test Qt6::Network)
    add_test(NAME tst_leitung COMMAND tst_leitung)

    # Self-Service-Check-in: Suche, Verweis an den Schalter, Kopplung und Buchung.
    add_executable(tst_terminal tst_terminal.cpp)
    target_link_libraries(tst_terminal PRIVATE server Qt6::Test Qt6::Network)
    add_test(NAME tst_terminal COMMAND tst_terminal)

    add_executable(tst_qrcode qr/tst_qrcode.cpp)
    target_link_libraries(tst_qrcode PRIVATE server Qt6::Test)
    add_test(NAME tst_qrcode COMMAND tst_qrcode)

    add_executable(tst_digi tst_digi.cpp)
    target_link_libraries(tst_digi PRIVATE server Qt6::Test Qt6::Network Qt6::WebSockets OpenSSL::Crypto)
    add_test(NAME tst_digi COMMAND tst_digi)

    # Entscheidungen und Gerätedaten des Digi-Diensts ohne Netz.
    add_executable(tst_digidienst tst_digidienst.cpp)
    target_link_libraries(tst_digidienst PRIVATE server Qt6::Test Qt6::Network)
    target_compile_definitions(tst_digidienst PRIVATE TZ_REGELWERK_ORDNER="${PROJECT_SOURCE_DIR}/regelwerk")
    add_test(NAME tst_digidienst COMMAND tst_digidienst)

    # Suche der Digi-App im Netz (Bonjour).
    add_executable(tst_digisuche tst_digisuche.cpp)
    target_link_libraries(tst_digisuche PRIVATE server Qt6::Test Qt6::Network)
    add_test(NAME tst_digisuche COMMAND tst_digisuche)

    # Ständige Verbindungen zu den Digis: PIN-Frage, Schein, Bindung, Lebenszeichen.
    add_executable(tst_digiverbindungen tst_digiverbindungen.cpp)
    target_link_libraries(tst_digiverbindungen PRIVATE server Qt6::Test Qt6::Network Qt6::WebSockets)
    add_test(NAME tst_digiverbindungen COMMAND tst_digiverbindungen)

    add_executable(tst_digiajs tst_digiajs.cpp)
    target_link_libraries(tst_digiajs PRIVATE server Qt6::Test Qt6::Network)
    add_test(NAME tst_digiajs COMMAND tst_digiajs)

    # Dauerhafte Digi-Ablage, Neustart-Rundgang und Protokollkette (R4, R17).
    add_executable(tst_digiablage tst_digiablage.cpp)
    target_link_libraries(tst_digiablage PRIVATE server Qt6::Test OpenSSL::Crypto)
    # D3-1: Wachhalten bei freigegebenen Digis.
    target_sources(tst_digiablage PRIVATE ../app/wachhalten.cpp)
    if(APPLE)
        target_link_libraries(tst_digiablage PRIVATE "-framework IOKit" "-framework CoreFoundation" objc)
    endif()
    add_test(NAME tst_digiablage COMMAND tst_digiablage)

    # Kleiner Testserver mit erfundener Veranstaltung für Browser-Prüfungen
    # (Bildschirmfotos); wird nicht installiert.
    add_executable(digi_testserver digi_testserver.cpp)
    target_link_libraries(digi_testserver PRIVATE server)

    # Testserver mit erfundener Veranstaltung für Bildschirmfotos des Saalmonitors.
    add_executable(monitor_testserver monitor_testserver.cpp)
    target_link_libraries(monitor_testserver PRIVATE server)
endif()
