# Meldungen des Kerns auf Englisch, für Oberfläche, Server und Druck
# (docs/mehrsprachigkeit.md). Nur Qt Core; die Sprache wählt der Aufrufer.
add_library(texte STATIC kernsaetze.h kernsaetze.cpp kernvorlagen.inc)
target_include_directories(texte PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(texte PUBLIC kern Qt6::Core)

# Übersetzungen: src/app/uebersetzungen/*.ts → ":/i18n/*.qm", auch für die
# Oberfläche. lrelease/lupdate kommen aus Qt Linguist (Qt-Installer: dabei;
# Debian: qt6-tools-dev, qt6-l10n-tools). Ohne sie bleibt das Programm deutsch.
find_package(Qt6LinguistTools ${Qt6_VERSION} QUIET)
if(Qt6LinguistTools_FOUND)
    qt_add_lrelease(TS_FILES "${PROJECT_SOURCE_DIR}/src/app/uebersetzungen/tanzturnier_en.ts"
        QM_FILES_OUTPUT_VARIABLE TANZTURNIER_QM)
    set_source_files_properties(${TANZTURNIER_QM} PROPERTIES QT_RESOURCE_ALIAS "tanzturnier_en.qm")
    qt_add_resources(texte "uebersetzungen" PREFIX "/i18n" FILES ${TANZTURNIER_QM})
else()
    message(WARNING "Qt Linguist (lrelease) nicht gefunden; Oberfläche und Meldungen gibt es nur auf Deutsch.")
endif()
