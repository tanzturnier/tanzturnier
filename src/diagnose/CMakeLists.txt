# Fehlerdiagnose aus der Ferne (docs/diagnose.md).
# flugschreiber: nur Qt Core, damit ihn jede Schicht benutzen kann.
add_library(flugschreiber STATIC flugschreiber.h flugschreiber.cpp)
target_include_directories(flugschreiber PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(flugschreiber PUBLIC Qt6::Core)

include(${PROJECT_SOURCE_DIR}/cmake/OpenSSL.cmake)
if(WIN32)
    set(_absturz absturz_win.cpp)
else()
    set(_absturz absturz_unix.cpp)
endif()
add_library(diagnose STATIC zip.h zip.cpp versiegelung.h versiegelung.cpp bericht.h bericht.cpp
    berichtsender.h berichtsender.cpp waechter.h waechter.cpp absturz.h ${_absturz}
    verbindungsbefund.h verbindungsbefund.cpp)
target_link_libraries(diagnose PUBLIC flugschreiber Qt6::Core Qt6::Network PRIVATE OpenSSL::Crypto)
if(WIN32)
    target_link_libraries(diagnose PRIVATE dbghelp wevtapi)
endif()

# Der öffentliche Schlüssel steht im Quelltext, der private nur beim Entwickler.
set(_schluesseldatei "${CMAKE_CURRENT_SOURCE_DIR}/berichtschluessel.txt")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_schluesseldatei}")
file(STRINGS "${_schluesseldatei}" _zeilen REGEX "^[0-9a-fA-F]+$")
set(_schluessel "")
if(_zeilen)
    list(GET _zeilen 0 _schluessel)
    string(LENGTH "${_schluessel}" _laenge)
    if(NOT _laenge EQUAL 64)
        message(FATAL_ERROR "src/diagnose/berichtschluessel.txt: 64 Hexziffern erwartet, gefunden ${_laenge}")
    endif()
else()
    message(WARNING "Fehlerberichte: noch kein Schlüssel in src/diagnose/berichtschluessel.txt. "
                    "Das Programm sendet keine Berichte (docs/diagnose.md, „Einrichten“).")
endif()
set_property(SOURCE bericht.cpp APPEND PROPERTY COMPILE_DEFINITIONS TZ_BERICHTSCHLUESSEL="${_schluessel}")

# Werkzeug des Entwicklers, kommt in kein Paket.
add_executable(berichtleser leser/main.cpp)
target_link_libraries(berichtleser PRIVATE diagnose)
target_compile_definitions(berichtleser PRIVATE TZ_SCHLUESSELDATEI="${_schluesseldatei}")

if(BUILD_TESTING)
    # Programm, das auf Wunsch abstürzt oder hängt (Test des Wächters mit echten Prozessen).
    add_executable(absturzprobe absturzprobe.cpp)
    target_link_libraries(absturzprobe PRIVATE diagnose)
    set_target_properties(absturzprobe PROPERTIES WIN32_EXECUTABLE OFF)
    add_executable(tst_diagnose tst_diagnose.cpp)
    target_link_libraries(tst_diagnose PRIVATE diagnose Qt6::Test)
    target_compile_definitions(tst_diagnose PRIVATE TZ_ABSTURZPROBE="$<TARGET_FILE:absturzprobe>")
    add_dependencies(tst_diagnose absturzprobe)
    add_test(NAME tst_diagnose COMMAND tst_diagnose)
endif()
