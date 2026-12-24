# TV-/Grafik-Export: CSV-/XML-Dateien für eine Fernseh-Grafik, Format der
# bestehenden Altprogramm-Schnittstelle nachgebaut. Nur Fachkern und Qt Core
# (kein Gui), damit auch ein Arbeits-Thread oder ein Werkzeug exportieren kann.
add_library(tvexport STATIC tvexport.h tvexport.cpp)
target_include_directories(tvexport PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(tvexport PUBLIC kern Qt6::Core)
