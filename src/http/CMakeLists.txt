# Eingebauter HTTP-Server, nur Qt Network (ADR-27; ersetzt Qt HTTP Server,
# das es ohne kommerzielle Lizenz nur unter GPL 3 gibt).
add_library(http STATIC httpserver.h httpserver.cpp httpverbindung.h anfragekopf.h anfragekopf.cpp)
target_include_directories(http PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(http PUBLIC Qt6::Core Qt6::Network)

if(BUILD_TESTING)
    add_executable(tst_http tst_http.cpp)
    target_link_libraries(tst_http PRIVATE http Qt6::Test)
    add_test(NAME tst_http COMMAND tst_http)
endif()
