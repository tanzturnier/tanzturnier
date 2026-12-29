# Lizenzschlüssel (docs/lizenzschluessel.md, ADR-28). 25 Zeichen, geprüft ohne
# Internet mit einem Geheimnis, das beim Bau hineinkommt: Umgebungsvariable
# TANZTURNIER_LIZENZ_GEHEIMNIS (64 Hexziffern aus dem Lizenzgenerator; mehrere
# beim Wechsel mit Komma) oder Datei .env im Projektordner. Nie ins Repository, nie mit -D (stünde sonst in
# CMakeCache.txt), bei GitHub nur als Secret. Ohne Geheimnis nimmt der Bau keine Lizenz an.

include("${CMAKE_CURRENT_LIST_DIR}/../../cmake/Baugeheimnis.cmake")
tz_lies_baugeheimnis(TANZTURNIER_LIZENZ_GEHEIMNIS _tz_g _tz_herkunft)
string(TOLOWER "${_tz_g}" _tz_g)
set(_tz_anzahl 0)
set(_tz_zeichen "")
set(_tz_hex "")
if(_tz_g)
    string(REPLACE "," ";" _tz_liste "${_tz_g}")
    foreach(_k IN LISTS _tz_liste)
        string(LENGTH "${_k}" _n)
        if(NOT _n EQUAL 64 OR NOT _k MATCHES "^[0-9a-f]+$")
            # Den Wert nicht ausgeben: er ist geheim.
            message(FATAL_ERROR "TANZTURNIER_LIZENZ_GEHEIMNIS (${_tz_herkunft}): 64 Hexziffern je Geheimnis erwartet (lizenzgenerator geheimnis).")
        endif()
        string(SHA256 _p "${_k}")
        string(SUBSTRING "${_p}" 0 8 _p)
        list(APPEND _tz_zeichen "${_p}")
        string(APPEND _tz_hex "${_k}")
        math(EXPR _tz_anzahl "${_tz_anzahl} + 1")
    endforeach()
    list(JOIN _tz_zeichen ", " _tz_zeichen)
    message(STATUS "Lizenzen: Geheimnis eingebaut (aus ${_tz_herkunft}), Prüfzeichen ${_tz_zeichen}")
else()
    message(STATUS "Lizenzen: kein Geheimnis (TANZTURNIER_LIZENZ_GEHEIMNIS) – dieser Bau nimmt keine Lizenz an")
endif()
tz_verdecke_hex("${_tz_hex}" _tz_bytes)
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/lizenzgeheimnis.inc" @ONLY CONTENT
     "// Von src/lizenz/CMakeLists.txt erzeugt. Nicht weitergeben.\nstatic const unsigned char kGeheim[] = {${_tz_bytes}0};\nstatic constexpr int kGeheimAnzahl = ${_tz_anzahl};\n")

add_library(lizenz STATIC lizenz.h lizenz.cpp lizenzablage.h lizenzablage.cpp)
target_include_directories(lizenz PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(lizenz PUBLIC Qt6::Core)
target_include_directories(lizenz PRIVATE ${CMAKE_CURRENT_BINARY_DIR})

if(BUILD_TESTING)
    add_executable(tst_lizenz tst_lizenz.cpp)
    target_link_libraries(tst_lizenz PRIVATE lizenz Qt6::Test)
    add_test(NAME tst_lizenz COMMAND tst_lizenz)
endif()
