# Ergebnisdaten als JSON-Dateien für Grafik und Medien (docs/live-ergebnisdaten.md).
# Nur Fachkern und Qt Core (kein Gui): geschrieben wird in einem Arbeits-Thread.
add_library(feed STATIC feed.h feed.cpp feedstand.h feedstand.cpp odf.h odf.cpp)
target_include_directories(feed PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(feed PUBLIC kern Qt6::Core)

# Versand an einen Empfänger (HTTP POST). Eigene Bibliothek, damit `feed` ohne Netz auskommt.
add_library(feedversand STATIC feedsender.h feedsender.cpp)
target_link_libraries(feedversand PUBLIC feed Qt6::Network)

if(BUILD_TESTING)
    # Empfänger zum Ausprobieren ohne echte Grafik; wird nicht installiert.
    add_library(feedempfaenger STATIC feedempfaenger.h feedempfaenger.cpp)
    target_link_libraries(feedempfaenger PUBLIC http Qt6::Core)
    add_executable(feed_testserver feed_testserver.cpp)
    target_link_libraries(feed_testserver PRIVATE feedempfaenger)
    add_executable(tst_feedsender tst_feedsender.cpp)
    target_link_libraries(tst_feedsender PRIVATE feedversand feedempfaenger Qt6::Test)
    add_test(NAME tst_feedsender COMMAND tst_feedsender)
endif()
