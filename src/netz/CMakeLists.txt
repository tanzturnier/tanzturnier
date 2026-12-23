# Mehrplatzbetrieb (Stufe 1): Ankündigung, Rollenautomat, Verbindung
# Arbeitsplatz <-> Hauptrechner, Änderungsprotokoll, Turniersperren.
# Unabhängig von kern/daten: Nutzlasten sind undurchsichtig (QByteArray).
# Konzept: docs/architektur/mehrplatz.md
# OpenSSL libcrypto erzeugt Schlüsselpaar und selbstsigniertes Zertifikat je
# Rechner (Qt kann das nicht). Pflicht: Die Verschlüsselung ist eine
# Nutzerentscheidung (2026-12-19); ein stilles unverschlüsseltes Bauen gibt es
# nicht. Unter macOS wird ein Homebrew-OpenSSL gefunden, ohne Pfad im Projekt.
if(APPLE AND NOT OPENSSL_ROOT_DIR AND NOT DEFINED ENV{OPENSSL_ROOT_DIR})
    find_program(TZ_BREW brew)
    if(TZ_BREW)
        execute_process(COMMAND ${TZ_BREW} --prefix openssl@3
                        OUTPUT_VARIABLE TZ_BREW_OPENSSL OUTPUT_STRIP_TRAILING_WHITESPACE
                        RESULT_VARIABLE TZ_BREW_ERGEBNIS ERROR_QUIET)
        if(TZ_BREW_ERGEBNIS EQUAL 0 AND EXISTS "${TZ_BREW_OPENSSL}")
            set(OPENSSL_ROOT_DIR "${TZ_BREW_OPENSSL}")
        endif()
    endif()
endif()
find_package(OpenSSL 3.0 COMPONENTS Crypto)
if(NOT OpenSSL_FOUND)
    message(FATAL_ERROR
        "OpenSSL 3 (libcrypto) fehlt – nötig für die verschlüsselte Mehrplatz-Verbindung (src/netz).\n"
        "  macOS:   brew install openssl@3\n"
        "  Debian:  apt install libssl-dev\n"
        "  Windows: OpenSSL 3 installieren (z. B. über den Qt-Installer, Komponente OpenSSL)\n"
        "  und ggf. -DOPENSSL_ROOT_DIR=<pfad> angeben.")
endif()

add_library(netz STATIC
    uhr.h
    identitaet.h identitaet.cpp
    protokoll.h protokoll.cpp
    rollenautomat.h rollenautomat.cpp
    aenderungsprotokoll.h aenderungsprotokoll.cpp
    sperrverwaltung.h sperrverwaltung.cpp
    ampel.h ampel.cpp
    ankuendigung.h ankuendigung.cpp
    verbindung.h verbindung.cpp
    knoten.h knoten.cpp)
target_include_directories(netz PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(netz PUBLIC Qt6::Core Qt6::Network Qt6::WebSockets PRIVATE OpenSSL::Crypto)

if(BUILD_TESTING)
    # Reine Logik ohne Netz (Zustandsmaschine, Sperren, Änderungsfolge, Ampel).
    add_executable(tst_netzlogik tst_netzlogik.cpp)
    target_link_libraries(tst_netzlogik PRIVATE netz Qt6::Test)
    add_test(NAME tst_netzlogik COMMAND tst_netzlogik)

    # Integration auf localhost (WebSocket, Port 0 = vom System vergeben).
    add_executable(tst_netzverbindung tst_netzverbindung.cpp)
    target_link_libraries(tst_netzverbindung PRIVATE netz Qt6::Test)
    # -maxwarnings 0: TLS-Diagnosezeilen nicht nach 2000 Warnungen abschneiden.
    add_test(NAME tst_netzverbindung COMMAND tst_netzverbindung -maxwarnings 0)

    # Echte UDP-Ankündigung (Multicast/Broadcast); überspringt, wenn das
    # Netz der Umgebung das nicht zulässt.
    add_executable(tst_netzudp tst_netzudp.cpp)
    target_link_libraries(tst_netzudp PRIVATE netz Qt6::Test)
    add_test(NAME tst_netzudp COMMAND tst_netzudp)
endif()
