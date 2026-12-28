# ESV-Ergebnisdatei (DTV-ESV-Schnittstelle): Erzeugen der Dateien; Abruf und Versand in esvnetz.
add_library(esv STATIC
    esv.h
    ergebnis.cpp
    zuordnung.h
    zuordnung.cpp
    versand.h
)
target_include_directories(esv PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(esv PUBLIC abgleich kern Qt6::Core)

# ESV-Schnittstelle im Netz: lesen und senden, Fassungen 1.6.2 und 2.0.0-wip
# (docs/schnittstelle-esv.md Abschnitt 9). Nur Qt Network, keine Oberfläche;
# Zugangsdaten und Kennschlüssel reicht die App herein.
add_library(esvnetz STATIC esvtypen.h esvjson.h esvjson.cpp esvclient.h esvclient.cpp esvimport.h esvimport.cpp zweimport.h zweimport.cpp esvbestand.h esvbestand.cpp)
target_include_directories(esvnetz PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(esvnetz PUBLIC esv kern Qt6::Core Qt6::Network)

if(BUILD_TESTING)
    # Nachbau der Schnittstelle und Abfragen von der Kommandozeile; werden nicht installiert.
    add_library(esvattrappe STATIC esvattrappe.h esvattrappe.cpp)
    target_link_libraries(esvattrappe PUBLIC http)
    add_executable(esv_testserver esv_testserver.cpp)
    target_link_libraries(esv_testserver PRIVATE esvattrappe)
    add_executable(esv_abfrage esv_abfrage.cpp)
    target_link_libraries(esv_abfrage PRIVATE esvnetz)
    add_executable(tst_esvclient tst_esvclient.cpp)
    target_link_libraries(tst_esvclient PRIVATE esvnetz esvattrappe Qt6::Test)
    add_test(NAME tst_esvclient COMMAND tst_esvclient)
    # Export des ZWE-Portals (*.zwex)
    add_executable(tst_zweimport tst_zweimport.cpp)
    target_link_libraries(tst_zweimport PRIVATE esvnetz Qt6::Test)
    add_test(NAME tst_zweimport COMMAND tst_zweimport)
endif()
