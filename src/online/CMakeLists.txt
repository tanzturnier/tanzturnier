# Zeitplan an das Online-Tool schicken (Phase 2, docs/online-tool.md). Nur
# Qt Network, keine Oberfläche; Einstellungen und Zugangsschlüssel reicht die
# App herein.
add_library(online STATIC onlineplan.h onlineplan.cpp onlinesender.h onlinesender.cpp)
target_include_directories(online PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(online PUBLIC kern server Qt6::Core Qt6::Network)

if(BUILD_TESTING)
    # Empfänger zum Ausprobieren ohne das echte Online-Tool; wird nicht installiert.
    add_library(onlineempfaenger STATIC onlineempfaenger.h onlineempfaenger.cpp)
    target_link_libraries(onlineempfaenger PUBLIC Qt6::Core Qt6::Network Qt6::HttpServer)
    add_executable(online_testserver online_testserver.cpp)
    target_link_libraries(online_testserver PRIVATE onlineempfaenger)
    add_executable(tst_online tst_online.cpp)
    target_link_libraries(tst_online PRIVATE online daten onlineempfaenger Qt6::Test)
    add_test(NAME tst_online COMMAND tst_online)
endif()
