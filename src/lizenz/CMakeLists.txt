# Lizenzschlüssel (docs/lizenzschluessel.md, ADR-28). 25 Zeichen, geprüft ohne
# Internet mit einem Geheimnis, das beim Bau hineinkommt: Umgebungsvariable
# TANZTURNIER_LIZENZ_GEHEIMNIS (64 Hexziffern aus dem Lizenzgenerator; mehrere
# beim Wechsel mit Komma) oder Datei .env im Projektordner. Nie ins Repository, nie mit -D (stünde sonst in
# CMakeCache.txt), bei GitHub nur als Secret. Ohne Geheimnis nimmt der Bau keine Lizenz an.
include(${PROJECT_SOURCE_DIR}/cmake/OpenSSL.cmake)

if(DEFINED TANZTURNIER_LIZENZ_GEHEIMNIS OR DEFINED CACHE{TANZTURNIER_LIZENZ_GEHEIMNIS})
    message(FATAL_ERROR "TANZTURNIER_LIZENZ_GEHEIMNIS nur als Umgebungsvariable setzen, nicht mit -D. "
                        "Aus dem Cache entfernen: cmake -U TANZTURNIER_LIZENZ_GEHEIMNIS …")
endif()
set(_tz_g "$ENV{TANZTURNIER_LIZENZ_GEHEIMNIS}")
set(_tz_herkunft "Umgebung")
# Sonst aus .env im Projektordner (nicht im Repository, siehe .gitignore), Zeile
# TANZTURNIER_LIZENZ_GEHEIMNIS=… ; `export`, Anführungszeichen und #-Kommentare gehen.
set(_tz_env "${PROJECT_SOURCE_DIR}/.env")
if(EXISTS "${_tz_env}")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_tz_env}") # Änderung → neu konfigurieren
endif()
if(NOT _tz_g AND EXISTS "${_tz_env}")
    file(STRINGS "${_tz_env}" _tz_zeilen REGEX "^[ \t]*(export[ \t]+)?TANZTURNIER_LIZENZ_GEHEIMNIS[ \t]*=")
    foreach(_z IN LISTS _tz_zeilen)
        string(REGEX REPLACE "^[^=]*=[ \t]*" "" _z "${_z}")
        string(REGEX REPLACE "[ \t]+#.*$" "" _z "${_z}")
        string(REGEX REPLACE "^[\"']|[\"'][ \t\r]*$" "" _z "${_z}")
        set(_tz_g "${_z}") # die letzte Zeile gilt
    endforeach()
    set(_tz_herkunft ".env")
endif()
string(REGEX REPLACE "[ \t\r\n]" "" _tz_g "${_tz_g}")
string(TOLOWER "${_tz_g}" _tz_g)
set(_tz_bytes "")
set(_tz_anzahl 0)
set(_tz_zeichen "")
set(_tz_i 0)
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
        foreach(_q RANGE 0 62 2)
            string(SUBSTRING "${_k}" ${_q} 2 _hh)
            math(EXPR _m "(${_tz_i} * 167 + 89) % 256")
            math(EXPR _v "0x${_hh} ^ ${_m}")
            string(APPEND _tz_bytes "${_v},")
            math(EXPR _tz_i "${_tz_i} + 1")
        endforeach()
        math(EXPR _tz_anzahl "${_tz_anzahl} + 1")
    endforeach()
    list(JOIN _tz_zeichen ", " _tz_zeichen)
    message(STATUS "Lizenzen: Geheimnis eingebaut (aus ${_tz_herkunft}), Prüfzeichen ${_tz_zeichen}")
else()
    message(STATUS "Lizenzen: kein Geheimnis (TANZTURNIER_LIZENZ_GEHEIMNIS) – dieser Bau nimmt keine Lizenz an")
endif()
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/lizenzgeheimnis.inc" @ONLY CONTENT
     "// Von src/lizenz/CMakeLists.txt erzeugt. Nicht weitergeben.\nstatic const unsigned char kGeheim[] = {${_tz_bytes}0};\nstatic constexpr int kGeheimAnzahl = ${_tz_anzahl};\n")

add_library(lizenz STATIC lizenz.h lizenz.cpp lizenzablage.h lizenzablage.cpp)
target_include_directories(lizenz PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(lizenz PUBLIC Qt6::Core)
target_include_directories(lizenz PRIVATE ${CMAKE_CURRENT_BINARY_DIR})

# Ausstellen: Geheimnis verwahren und Verzeichnis führen; nur Generator und Tests.
add_library(lizenzausgabe STATIC ausgabe.h ausgabe.cpp)
target_link_libraries(lizenzausgabe PUBLIC lizenz PRIVATE OpenSSL::Crypto)

# Lizenzgenerator: Fenster und Befehlszeile. Wird nicht installiert.
add_executable(lizenzgenerator MACOSX_BUNDLE generator/main.cpp generator/generatorfenster.h generator/generatorfenster.cpp)
target_link_libraries(lizenzgenerator PRIVATE lizenzausgabe Qt6::Widgets)

if(BUILD_TESTING)
    add_executable(tst_lizenz tst_lizenz.cpp)
    target_link_libraries(tst_lizenz PRIVATE lizenzausgabe Qt6::Test)
    add_test(NAME tst_lizenz COMMAND tst_lizenz)
endif()
