# Wiedererkennen von Startern und Offiziellen aus zwei Quellen (ESV und WDSF).
# Ohne Netz und Oberfläche; benutzt von esvnetz und wdsf.
add_library(abgleich STATIC personenabgleich.h personenabgleich.cpp)
target_include_directories(abgleich PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(abgleich PUBLIC kern Qt6::Core)

if(BUILD_TESTING)
    add_executable(tst_esvwdsf tst_esvwdsf.cpp)
    target_link_libraries(tst_esvwdsf PRIVATE esvnetz esvattrappe wdsf daten Qt6::Test)
    target_compile_definitions(tst_esvwdsf PRIVATE TZ_REGELWERK_ORDNER="${PROJECT_SOURCE_DIR}/regelwerk")
    add_test(NAME tst_esvwdsf COMMAND tst_esvwdsf)
endif()
