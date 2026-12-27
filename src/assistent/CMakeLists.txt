# KI-Assistent über MCP (ADR-37, docs/assistent.md): Protokoll, Brückenprozess und
# Zugang zum laufenden Programm. Kennt weder Veranstaltung noch Werkzeuge.
add_library(assistent STATIC schema.h schema.cpp mcpserver.h mcpserver.cpp ort.h ort.cpp
    zugang.h zugang.cpp bruecke.h bruecke.cpp tomleintrag.h tomleintrag.cpp)
target_include_directories(assistent PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(assistent PUBLIC Qt6::Core Qt6::Network)

if(BUILD_TESTING)
    add_executable(tst_assistent tst_assistent.cpp)
    target_link_libraries(tst_assistent PRIVATE assistent Qt6::Test)
    target_compile_definitions(tst_assistent PRIVATE TZ_APP="${PROJECT_SOURCE_DIR}/src/app")
    add_test(NAME tst_assistent COMMAND tst_assistent)
endif()
