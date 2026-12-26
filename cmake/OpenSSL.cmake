# OpenSSL 3 (libcrypto) für src/netz (verschlüsselte Mehrplatz-Verbindung) und
# src/update (Unterschrift der Updates); auch der Lizenzgenerator bindet diese Datei ein. Pflicht: Die Verschlüsselung ist eine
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
        "OpenSSL 3 (libcrypto) fehlt – nötig für die verschlüsselte Mehrplatz-Verbindung (src/netz) und Updates (src/update).\n"
        "  macOS:   brew install openssl@3\n"
        "  Debian:  apt install libssl-dev\n"
        "  Windows: OpenSSL 3 installieren (z. B. über den Qt-Installer, Komponente OpenSSL)\n"
        "  und ggf. -DOPENSSL_ROOT_DIR=<pfad> angeben.")
endif()
