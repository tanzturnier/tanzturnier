cmake_minimum_required(VERSION 3.21)
# Versionsnummer = Zeitpunkt des Git-Commits (MEZ), Schema JJ.MMTT.HHMM.
# Die Paketskripte konfigurieren vor jedem Bau neu; ein reines "cmake --build"
# behaelt die Nummer des letzten Konfigurierens.
include(cmake/Version.cmake)
project(Tanzturnier VERSION ${TANZTURNIER_ZEITVERSION} LANGUAGES CXX)
message(STATUS "Tanzturnier-Version: ${PROJECT_VERSION}")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)

if(MSVC)
    # /utf-8: Quelltext mit Umlauten; /permissive-: strikter Standard wie GCC/Clang;
    # NOMINMAX/_USE_MATH_DEFINES: keine min/max-Makros aus windows.h, M_PI verfügbar.
    add_compile_options(/W4 /utf-8 /permissive- /Zc:__cplusplus)
    # Gleicher Name in einem inneren Block (C4456-C4459): -Wall -Wextra von GCC und
    # Clang melden das nicht; gleicher Maßstab auf allen Systemen.
    add_compile_options(/wd4456 /wd4457 /wd4458 /wd4459)
    add_compile_definitions(NOMINMAX _USE_MATH_DEFINES WIN32_LEAN_AND_MEAN)
else()
    # Nur C++ (und Moc-Erzeugtes): der Swift-Compiler kennt diese Schalter nicht.
    add_compile_options($<$<COMPILE_LANGUAGE:CXX>:-Wall> $<$<COMPILE_LANGUAGE:CXX>:-Wextra> $<$<COMPILE_LANGUAGE:CXX>:-Wpedantic>)
    # Strukturen wachsen „additiv“ um Felder mit Vorgabewert; Code, der nur die
    # vorderen Felder belegt ({art, paare}), ist so gewollt. GCC schweigt dazu,
    # Clang (macOS) warnte an jeder solchen Stelle.
    add_compile_options($<$<COMPILE_LANGUAGE:CXX>:-Wno-missing-field-initializers>)
    # CMake wiederholt statische Bibliotheken auf der Linkerzeile, weil GNU ld sie
    # in Abhängigkeitsfolge braucht. Der Linker von Xcode 15+ meldet das bei jedem
    # Programm („ignoring duplicate libraries“); harmlos, deshalb abgeschaltet.
    # (CMP0156 würde es lösen, Qt setzt die Richtlinie aber für seine Befehle zurück.)
    if(APPLE)
        include(CheckLinkerFlag)
        check_linker_flag(CXX "-Wl,-no_warn_duplicate_libraries" TZ_LD_OHNE_DOPPELWARNUNG)
        if(TZ_LD_OHNE_DOPPELWARNUNG)
            add_link_options("-Wl,-no_warn_duplicate_libraries")
        endif()
    endif()
endif()

# Paketbau: Zeilennummern für den Stapel in Absturzberichten. Die Paketskripte trennen sie
# vom Programm ab und heben sie je Version auf (docs/diagnose.md „Stapel auflösen“).
if(TANZTURNIER_PAKET)
    if(MSVC)
        add_compile_options($<$<CONFIG:Release>:/Zi> $<$<CONFIG:Release>:/FS>)
        # Ohne die beiden OPT schaltet /DEBUG das Weglassen ungenutzter Teile ab.
        add_link_options($<$<CONFIG:Release>:/DEBUG> $<$<CONFIG:Release>:/OPT:REF> $<$<CONFIG:Release>:/OPT:ICF> $<$<CONFIG:Release>:/INCREMENTAL:NO>)
    else()
        add_compile_options($<$<COMPILE_LANGUAGE:CXX>:-g1>)
    endif()
endif()

find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Widgets PrintSupport Network WebSockets Test)
# QRhi (Videoausgabe über die Grafikkarte, ADR-24) liegt in den privaten Headern von
# Qt Gui. Bis Qt 6.9 kommt das Ziel mit Gui, ab 6.10 ist es ein eigenes Paket.
if(NOT TARGET Qt6::GuiPrivate)
    set(QT_NO_PRIVATE_MODULE_WARNING ON) # bewusst, die Pakete bringen ihr Qt mit
    find_package(Qt6GuiPrivate ${Qt6_VERSION} EXACT QUIET)
endif()
if(NOT TARGET Qt6::GuiPrivate)
    message(FATAL_ERROR "Private Header von Qt Gui fehlen (Debian/Ubuntu: qt6-base-private-dev), siehe docs/bauen.md")
endif()

# Hintergrundvideo der Einblendungen (ADR-39). Zum Entwickeln entbehrlich, in Paketen Pflicht.
if(TANZTURNIER_PAKET)
    find_package(Qt6Multimedia ${Qt6_VERSION} REQUIRED)
else()
    find_package(Qt6Multimedia ${Qt6_VERSION} QUIET)
    if(NOT Qt6Multimedia_FOUND)
        message(STATUS "Qt Multimedia fehlt: Die Videoausgabe spielt kein Hintergrundvideo ab (docs/bauen.md)")
    endif()
endif()

# Schichten, von innen nach außen. Abhängigkeiten zeigen nur nach innen:
#   kern    – Fachlogik, reines C++ ohne Qt
#   daten   – Speichern/Laden des eigenen Formats (Qt Core)
#   diagnose – Flugschreiber, Fehlerberichte, Wächter (Qt Core, Qt Network, OpenSSL)
#   http    – kleiner HTTP-Server (Qt Network)
#   lizenz  – Lizenzschlüssel prüfen (Qt Core); ausgestellt werden sie im Repository lizenzgenerator
#   update  – Updates prüfen, laden, einspielen (Qt Network, OpenSSL)
#   assistent – KI-Assistent über MCP: Protokoll, Brücke, Zugang (Qt Network), ADR-37
#   server  – HTTP/WebSocket für Tablets und Monitore (Qt Network)
#   wdsf    – WDSF-API v2, lesen und Ergebnisse hochladen (Qt Network)
#   esv     – ESV-Dateien erzeugen (Qt Core); esvnetz: ESV-Schnittstelle 2.0 (Qt Network)
#   app     – Fenster für Turnierbüro und Check-in (Qt Widgets)
# include(CTest) vor den Unterverzeichnissen, damit BUILD_TESTING und
# enable_testing() auch für die Tests in src/druck und src/server gelten.
include(CTest)
include(cmake/VorkompilierteKoepfe.cmake)

add_subdirectory(src/kern)
add_subdirectory(src/texte)
add_subdirectory(src/diagnose)
add_subdirectory(src/daten)
add_subdirectory(src/druck)
add_subdirectory(src/http)
add_subdirectory(src/server)
add_subdirectory(src/netz)
add_subdirectory(src/online)
add_subdirectory(src/abgleich)
add_subdirectory(src/wdsf)
add_subdirectory(src/lizenz)
add_subdirectory(src/update)
add_subdirectory(src/assistent)
add_subdirectory(src/app)
add_subdirectory(src/esv)
# HTML-Ergebnisexport (statische Seiten, nur Qt Core)
add_subdirectory(src/html)
# TV-/Grafik-Export (CSV/XML für die Fernseh-Grafik, bestehendes Dateiformat der Sendergrafik)
add_subdirectory(src/tvexport)
# Ergebnisdaten als JSON für Grafik und Medien (docs/live-ergebnisdaten.md)
add_subdirectory(src/feed)
# Live-Dienst für Tänzer und Publikum (docs/heatdraw.md), baut auf den Ergebnisdaten auf
add_subdirectory(src/heatdraw)
# Hochladen des Exports per SFTP/FTPES (libcurl, optional; src/upload/CMakeLists.txt)
add_subdirectory(src/upload)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

# Installation (cmake --install): wird von paket/*/ genutzt.
install(TARGETS tanzturnier
    RUNTIME DESTINATION bin
    BUNDLE DESTINATION .)
