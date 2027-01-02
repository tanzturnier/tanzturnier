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

# ESV-Schnittstelle im Netz: lesen und senden, Fassung 2.0
# (docs/schnittstelle-esv.md Abschnitt 9). Nur Qt Network, keine Oberfläche;
# Zugangsdaten reicht die App herein.
# Der Kennschlüssel des Programms kommt beim Bau aus TANZTURNIER_ESV_TOKEN (Umgebung oder .env).
# Ohne ihn baut alles, er wird dann im Zugangsdialog eingetragen.
include("${CMAKE_CURRENT_LIST_DIR}/../../cmake/Baugeheimnis.cmake")
tz_lies_baugeheimnis(TANZTURNIER_ESV_TOKEN _tz_token _tz_herkunft)
string(REGEX REPLACE "^Token=" "" _tz_token "${_tz_token}") # versehentlich mit aus dem Kopf kopiert
if(_tz_token)
    if(NOT _tz_token MATCHES "^[A-Za-z0-9._~+/=:@!$%&*(){}|<>^,?#-]+$")
        # Den Wert nicht ausgeben: er ist geheim.
        message(FATAL_ERROR "TANZTURNIER_ESV_TOKEN (${_tz_herkunft}): enthält Zeichen, die in einem Kennschlüssel nicht vorkommen dürfen.")
    endif()
    string(LENGTH "${_tz_token}" _tz_laenge)
    string(HEX "${_tz_token}" _tz_hex)
    message(STATUS "ESV: Kennschlüssel eingebaut (aus ${_tz_herkunft}, ${_tz_laenge} Zeichen)")
else()
    set(_tz_laenge 0)
    set(_tz_hex "")
    message(STATUS "ESV: kein Kennschlüssel (TANZTURNIER_ESV_TOKEN) – er wird im Programm eingetragen")
endif()
tz_verdecke_hex("${_tz_hex}" _tz_bytes)
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/esvtoken.inc" @ONLY CONTENT
     "// Von src/esv/CMakeLists.txt erzeugt. Nicht weitergeben.\nstatic const unsigned char kToken[] = {${_tz_bytes}0};\nstatic constexpr int kTokenLaenge = ${_tz_laenge};\n")
add_library(esvnetz STATIC esvtypen.h esvjson.h esvjson.cpp esvclient.h esvclient.cpp esvtoken.h esvtoken.cpp esvimport.h esvimport.cpp esvrangliste.h esvrangliste.cpp zweimport.h zweimport.cpp esvbestand.h esvbestand.cpp esvaufzeichnung.h esvaufzeichnung.cpp)
target_include_directories(esvnetz PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_include_directories(esvnetz PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
target_link_libraries(esvnetz PUBLIC esv kern Qt6::Core Qt6::Network)

# Nachbau der Schnittstelle; auch der Selbsttest des Programms meldet dorthin (Abläufe).
add_library(esvattrappe STATIC esvattrappe.h esvattrappe.cpp)
target_link_libraries(esvattrappe PUBLIC http)

if(BUILD_TESTING)
    # Nachbau und Abfragen von der Kommandozeile; werden nicht installiert.
    add_executable(esv_testserver esv_testserver.cpp)
    target_link_libraries(esv_testserver PRIVATE esvattrappe)
    add_executable(esv_abfrage esv_abfrage.cpp)
    target_link_libraries(esv_abfrage PRIVATE esvnetz)
    add_executable(tst_esvclient tst_esvclient.cpp)
    target_link_libraries(tst_esvclient PRIVATE esvnetz esvattrappe Qt6::Test)
    add_test(NAME tst_esvclient COMMAND tst_esvclient)
    # Ganze Berichte der Übernahme
    add_executable(tst_esvumbau tst_esvumbau.cpp)
    target_include_directories(tst_esvumbau PRIVATE ${CMAKE_SOURCE_DIR}/tests)
    target_compile_definitions(tst_esvumbau PRIVATE TZ_REGELWERK_ORDNER="${CMAKE_SOURCE_DIR}/regelwerk")
    target_link_libraries(tst_esvumbau PRIVATE esvnetz daten Qt6::Test)
    add_test(NAME tst_esvumbau COMMAND tst_esvumbau)
    # Export des ZWE-Portals (*.zwex)
    add_executable(tst_zweimport tst_zweimport.cpp)
    target_link_libraries(tst_zweimport PRIVATE esvnetz Qt6::Test)
    add_test(NAME tst_zweimport COMMAND tst_zweimport)
endif()
