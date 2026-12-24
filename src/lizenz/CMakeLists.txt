# Lizenzschlüssel (docs/lizenzschluessel.md, ADR-28). Das Programm enthält nur
# den öffentlichen Schlüssel des Ausstellers und prüft ohne Internet. Er kommt
# beim Bau hinein: -DTANZTURNIER_LIZENZ_OEFFENTLICH=… oder gleichnamige
# Umgebungsvariable; mehrere (Schlüsselwechsel) mit Komma. Der geheime
# Schlüssel gehört NIE in den Bau, ins Repository oder in GitHub-Geheimnisse.
include(${PROJECT_SOURCE_DIR}/cmake/OpenSSL.cmake)

set(_tz_lizenz "${TANZTURNIER_LIZENZ_OEFFENTLICH}")
if(NOT _tz_lizenz)
    set(_tz_lizenz "$ENV{TANZTURNIER_LIZENZ_OEFFENTLICH}")
endif()
string(REPLACE " " "" _tz_lizenz "${_tz_lizenz}")
if(_tz_lizenz)
    string(REPLACE "," ";" _tz_liste "${_tz_lizenz}")
    foreach(_k IN LISTS _tz_liste)
        string(LENGTH "${_k}" _n)
        # 32 Byte als base64url ohne Auffüllung: 43 Zeichen. Den Wert nicht ausgeben,
        # falls hier versehentlich etwas Geheimes steht.
        if(NOT _n EQUAL 43 OR NOT _k MATCHES "^[A-Za-z0-9_-]+$")
            message(FATAL_ERROR "TANZTURNIER_LIZENZ_OEFFENTLICH ist kein öffentlicher Schlüssel des Lizenzgenerators "
                                "(43 Zeichen, „lizenzgenerator oeffentlich“). Nie den geheimen Schlüssel eintragen.")
        endif()
    endforeach()
    message(STATUS "Lizenzen: öffentlicher Schlüssel ${_tz_lizenz}")
else()
    message(STATUS "Lizenzen: kein öffentlicher Schlüssel (TANZTURNIER_LIZENZ_OEFFENTLICH) – dieser Bau nimmt keine Lizenz an")
endif()

add_library(lizenz STATIC lizenz.h lizenz.cpp lizenzablage.h lizenzablage.cpp)
target_include_directories(lizenz PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(lizenz PUBLIC Qt6::Core PRIVATE OpenSSL::Crypto)
set_source_files_properties(lizenzablage.cpp PROPERTIES COMPILE_DEFINITIONS "TZ_LIZENZ_OEFFENTLICH=\"${_tz_lizenz}\"")

# Ausstellen: nur für den Generator und Tests, nie im Turnierprogramm.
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
