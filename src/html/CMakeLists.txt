# HTML-Ergebnisexport: statische Ergebnisseiten für den Webserver des Vereins.
# Nur Fachkern und Qt Core (kein Gui), damit auch ein Server oder ein
# Kommandozeilenwerkzeug exportieren kann.
add_library(htmlexport STATIC htmlexport.h htmlexport.cpp
    seitenbau.h seitenbau.cpp
    seitenlogik.h seitenlogik.cpp
    textfassung.h textfassung.cpp
    seiten.h turnierseite.cpp kreuzrundenseite.cpp wertungenseite.cpp endrundenseite.cpp paareseite.cpp)
target_include_directories(htmlexport PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(htmlexport PUBLIC kern Qt6::Core)
