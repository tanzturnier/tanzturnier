# WDSF-API v2 (docs/schnittstelle-wdsf.md Abschnitt 7). Nur Qt
# Network, keine Oberfläche; das Token reicht die App herein.
add_library(wdsf STATIC wdsftypen.h wdsfjson.h wdsfjson.cpp wdsfclient.h wdsfclient.cpp wdsfaufzeichnung.h wdsfaufzeichnung.cpp wdsfimport.h wdsfimport.cpp wdsfergebnisse.cpp wdsfrangliste.cpp wdsfbestand.h wdsfbestand.cpp wdsfupload.h wdsfupload.cpp wdsfoffizielle.h wdsfoffizielle.cpp)
target_include_directories(wdsf PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(wdsf PUBLIC abgleich kern Qt6::Core Qt6::Network PRIVATE daten)
tz_vorkompiliert(wdsf STD CORE NETZ)

# Nachbau der API; auch der Selbsttest des Programms meldet dorthin (Abläufe).
add_library(wdsfattrappe STATIC wdsfattrappe.h wdsfattrappe.cpp)
target_link_libraries(wdsfattrappe PUBLIC http)

if(BUILD_TESTING)
    # Nachbau und Abfragen von der Kommandozeile; werden nicht installiert.
    add_executable(wdsf_testserver wdsf_testserver.cpp)
    target_link_libraries(wdsf_testserver PRIVATE wdsfattrappe)
    add_executable(wdsf_abfrage wdsf_abfrage.cpp)
    target_link_libraries(wdsf_abfrage PRIVATE wdsf daten)
    target_compile_definitions(wdsf_abfrage PRIVATE TZ_REGELWERK_ORDNER="${PROJECT_SOURCE_DIR}/regelwerk")
    add_executable(tst_wdsf tst_wdsf.cpp)
    target_link_libraries(tst_wdsf PRIVATE wdsf wdsfattrappe daten Qt6::Test)
    target_include_directories(tst_wdsf PRIVATE "${PROJECT_SOURCE_DIR}/tests") # testregelwerk.h
    target_compile_definitions(tst_wdsf PRIVATE TZ_REGELWERK_ORDNER="${PROJECT_SOURCE_DIR}/regelwerk")
    add_test(NAME tst_wdsf COMMAND tst_wdsf)
    add_executable(tst_wdsfumbau tst_wdsfumbau.cpp)
    target_link_libraries(tst_wdsfumbau PRIVATE wdsf daten Qt6::Test)
    target_include_directories(tst_wdsfumbau PRIVATE "${PROJECT_SOURCE_DIR}/tests") # testregelwerk.h
    target_compile_definitions(tst_wdsfumbau PRIVATE TZ_REGELWERK_ORDNER="${PROJECT_SOURCE_DIR}/regelwerk")
    add_test(NAME tst_wdsfumbau COMMAND tst_wdsfumbau)
endif()
