# Updates (ADR-30, docs/updates.md): Verzeichnis prüfen, herunterladen, einspielen.
include(${PROJECT_SOURCE_DIR}/cmake/OpenSSL.cmake)
# Nur die Paketskripte schalten das Einspielen ein: Ein Entwicklungsbau soll
# seinen Bauordner nie durch ein Paket ersetzen.
option(TANZTURNIER_PAKET "Bau für ein Paket aus paket/ (Update aus dem Programm heraus)" OFF)

add_library(update STATIC update.h update.cpp installation.cpp)
target_include_directories(update PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(update PUBLIC Qt6::Core Qt6::Network PRIVATE OpenSSL::Crypto)
if(TANZTURNIER_PAKET)
    target_compile_definitions(update PRIVATE TANZTURNIER_PAKET)
endif()

# Updates im lokalen Netz teilen (ADR-33). Getrennt, damit paketablage ohne src/netz auskommt.
add_library(updatespiegel STATIC spiegel.h spiegel.cpp updateholer.h updateholer.cpp)
target_link_libraries(updatespiegel PUBLIC update PRIVATE netz)

# Pakete hochladen und als Update freigeben; von den Paketskripten aufgerufen, kommt in kein Paket.
add_executable(paketablage ablage/main.cpp)
target_link_libraries(paketablage PRIVATE update)
target_compile_definitions(paketablage PRIVATE TZ_QUELLE="${PROJECT_SOURCE_DIR}")
if(TANZTURNIER_GEAENDERT) # cmake/Version.cmake
    target_compile_definitions(paketablage PRIVATE TZ_GEAENDERT)
endif()

if(BUILD_TESTING)
    add_executable(tst_update tst_update.cpp)
    target_link_libraries(tst_update PRIVATE update OpenSSL::Crypto Qt6::Test)
    target_compile_definitions(tst_update PRIVATE TZ_QUELLE="${PROJECT_SOURCE_DIR}")
    add_test(NAME tst_update COMMAND tst_update)

    add_executable(tst_updatespiegel tst_updatespiegel.cpp)
    target_link_libraries(tst_updatespiegel PRIVATE updatespiegel OpenSSL::Crypto Qt6::Test)
    add_test(NAME tst_updatespiegel COMMAND tst_updatespiegel)
endif()
