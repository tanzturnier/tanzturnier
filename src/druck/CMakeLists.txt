# Druck von Listen (Start-, Ergebnisliste, Wertungstabelle) auf Drucker oder PDF.
add_library(druck STATIC druck.h intern.h listen.cpp veranstaltungslisten.cpp zeichnen.cpp
    unterlagen.cpp urkunden.cpp digilisten.h digilisten.cpp checkinliste.cpp uebersetzung.cpp
    moderationslisten.cpp kombinationslisten.cpp startgeldlisten.cpp wertungslisten.cpp abweichungslisten.cpp
    layout.cpp ablaufplan.cpp ligatabelle.cpp serienwertung.cpp startbuchliste.cpp)
target_include_directories(druck PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(druck PUBLIC kern daten texte Qt6::Gui Qt6::PrintSupport)
tz_vorkompiliert(druck STD CORE GUI)

if(BUILD_TESTING)
    add_executable(tst_druck tst_druck.cpp)
    target_link_libraries(tst_druck PRIVATE druck daten Qt6::Test)
    target_compile_definitions(tst_druck PRIVATE TZ_REGELWERK_ORDNER="${PROJECT_SOURCE_DIR}/regelwerk"
        TZ_TESTDATEN="${PROJECT_SOURCE_DIR}/tests/daten")
    target_include_directories(tst_druck PRIVATE ${PROJECT_SOURCE_DIR}/tests)
    add_test(NAME tst_druck COMMAND tst_druck)
    # Meldungen kombinierter Turniere auf allen Wegen: Kern, ESV-Liste und -Datei, Startliste, Turnierbericht.
    add_executable(tst_kombimeldungen tst_kombimeldungen.cpp)
    target_link_libraries(tst_kombimeldungen PRIVATE druck esvnetz daten Qt6::Test)
    target_compile_definitions(tst_kombimeldungen PRIVATE TZ_REGELWERK_ORDNER="${PROJECT_SOURCE_DIR}/regelwerk")
    target_include_directories(tst_kombimeldungen PRIVATE ${PROJECT_SOURCE_DIR}/tests)
    add_test(NAME tst_kombimeldungen COMMAND tst_kombimeldungen)
    # Designer-Layouts (Urkunden, Startnummern): Datei, Platzhalter, Standardlayout, PDF.
    add_executable(tst_layout tst_layout.cpp)
    target_link_libraries(tst_layout PRIVATE druck daten Qt6::Test)
    target_compile_definitions(tst_layout PRIVATE TZ_REGELWERK_ORDNER="${PROJECT_SOURCE_DIR}/regelwerk")
    target_include_directories(tst_layout PRIVATE ${PROJECT_SOURCE_DIR}/tests)
    add_test(NAME tst_layout COMMAND tst_layout)
    # WR-PIN-Liste und Protokoll der digitalen Wertung (R4, R17); der Test
    # nimmt den echten QR-Erzeuger aus `server`, die Bibliothek `druck` nicht.
    add_executable(tst_digilisten tst_digilisten.cpp)
    target_link_libraries(tst_digilisten PRIVATE druck server Qt6::Test)
    add_test(NAME tst_digilisten COMMAND tst_digilisten)
    # Unter Windows bringt die Plattform "offscreen" keine Schriften mit (Textmasse falsch): dort die normale Plattform.
    if(WIN32)
        set(TZ_TEST_PLATTFORM "")
    else()
        set(TZ_TEST_PLATTFORM "QT_QPA_PLATFORM=offscreen;")
    endif()
    set_tests_properties(tst_digilisten PROPERTIES ENVIRONMENT "${TZ_TEST_PLATTFORM}TZ_UNBENUTZT=1")
    set_tests_properties(tst_kombimeldungen PROPERTIES ENVIRONMENT "${TZ_TEST_PLATTFORM}TZ_UNBENUTZT=1")
    set_tests_properties(tst_layout PROPERTIES ENVIRONMENT "${TZ_TEST_PLATTFORM}TZ_DRUCK_BEISPIEL=${CMAKE_BINARY_DIR}")
    # TZ_DRUCK_BEISPIEL: Verzeichnis, in das der Test Beispiel-PDFs legt.
    set_tests_properties(tst_druck PROPERTIES ENVIRONMENT
        "${TZ_TEST_PLATTFORM}TZ_DRUCK_BEISPIEL=${CMAKE_BINARY_DIR}")
endif()
