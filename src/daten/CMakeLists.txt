add_library(daten STATIC speicher.h speicher.cpp dateisperre.h dateisperre.cpp sicherung.h sicherung.cpp regelwerkdatei.h regelwerkdatei.cpp
    layoutdatei.h layoutdatei.cpp wdsfpruefsumme.h wdsfpruefsumme.cpp
    chairkennwort.h chairkennwort.cpp
    ligadatei.h ligadatei.cpp
    seriendatei.h seriendatei.cpp)
target_include_directories(daten PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(daten PUBLIC kern Qt6::Core)
