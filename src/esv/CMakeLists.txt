# ESV-Ergebnisdatei (DTV-ESV-Schnittstelle, nur Erzeugen, kein Versand).
add_library(esv STATIC
    esv.h
    ergebnis.cpp
    zuordnung.h
    zuordnung.cpp
    versand.h
)
target_include_directories(esv PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(esv PUBLIC kern Qt6::Core)
