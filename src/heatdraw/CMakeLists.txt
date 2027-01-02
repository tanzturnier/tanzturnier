# Live-Dienst HeatDraw (docs/heatdraw.md). `heatdraw`: die eigenen Daten als Dokumente der Schnittstelle, ohne Netz.
add_library(heatdraw STATIC heatdrawcodes.h heatdrawcodes.cpp heatdrawdokumente.h heatdrawdokumente.cpp heatdrawabbildung.h heatdrawzeitplan.cpp
            heatdrawoffizielle.h heatdrawoffizielle.cpp)
target_include_directories(heatdraw PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(heatdraw PUBLIC feed kern Qt6::Core)

# Versand, nur Qt Network. Das Token des Programms kommt beim Bau aus TANZTURNIER_HEATDRAW_TOKEN (Umgebung oder .env).
# Ohne es baut alles; das Programm zeigt dann, dass es nicht senden kann.
include("${CMAKE_CURRENT_LIST_DIR}/../../cmake/Baugeheimnis.cmake")
tz_lies_baugeheimnis(TANZTURNIER_HEATDRAW_TOKEN _tz_token _tz_herkunft)
if(_tz_token)
    if(NOT _tz_token MATCHES "^[A-Za-z0-9._~+/=-]+$")
        # Den Wert nicht ausgeben: er ist geheim.
        message(FATAL_ERROR "TANZTURNIER_HEATDRAW_TOKEN (${_tz_herkunft}): enthält Zeichen, die in einem Token nicht vorkommen dürfen.")
    endif()
    string(LENGTH "${_tz_token}" _tz_laenge)
    string(HEX "${_tz_token}" _tz_hex)
    message(STATUS "HeatDraw: Token eingebaut (aus ${_tz_herkunft}, ${_tz_laenge} Zeichen)")
else()
    set(_tz_laenge 0)
    set(_tz_hex "")
    message(STATUS "HeatDraw: kein Token (TANZTURNIER_HEATDRAW_TOKEN) – das Programm kann nicht senden")
endif()
tz_verdecke_hex("${_tz_hex}" _tz_bytes)
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/heatdrawtoken.inc" @ONLY CONTENT
     "// Von src/heatdraw/CMakeLists.txt erzeugt. Nicht weitergeben.\nstatic const unsigned char kToken[] = {${_tz_bytes}0};\nstatic constexpr int kTokenLaenge = ${_tz_laenge};\n")
add_library(heatdrawversand STATIC heatdrawstand.h heatdrawstand.cpp heatdrawsender.h heatdrawsender.cpp heatdrawtoken.h heatdrawtoken.cpp)
target_include_directories(heatdrawversand PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
target_link_libraries(heatdrawversand PUBLIC heatdraw Qt6::Core Qt6::Network)

# Nachbau des Servers; auch der Selbsttest des Programms sendet dorthin.
add_library(heatdrawattrappe STATIC heatdrawschema.h heatdrawschema.cpp heatdrawattrappe.h heatdrawattrappe.cpp)
target_link_libraries(heatdrawattrappe PUBLIC http)
