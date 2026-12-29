# Ergebnisdaten als JSON-Dateien für Grafik und Medien (docs/live-ergebnisdaten.md).
# Nur Fachkern und Qt Core (kein Gui): geschrieben wird in einem Arbeits-Thread.
add_library(feed STATIC feed.h feed.cpp feedstand.h feedstand.cpp odf.h odf.cpp)
target_include_directories(feed PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(feed PUBLIC kern Qt6::Core)
