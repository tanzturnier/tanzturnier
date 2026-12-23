# Hochladen des Webseiten-Exports (SFTP/FTPES). Die Abgleichslogik, der
# Geheimspeicher und die Hostschlüssel-Ablage werden immer gebaut (Tests mit
# Attrappe). Die Übertragung per libcurl nur, wenn ein libcurl mit SFTP
# (libssh2) und FTPS gefunden wird.
#
# TANZTURNIER_UPLOAD: AUTO (Vorgabe: mit libcurl, wenn vorhanden, sonst ohne
# Hochladen und mit Hinweis), ON (libcurl Pflicht), OFF (nie).
# macOS: das System-libcurl kann kein SFTP; gesucht wird zuerst das curl
# aus Homebrew (keg-only, $(brew --prefix curl)). Eigener Pfad: CURL_ROOT.
set(TANZTURNIER_UPLOAD "AUTO" CACHE STRING "Hochladen per SFTP/FTPES mit libcurl: AUTO, ON oder OFF")
set_property(CACHE TANZTURNIER_UPLOAD PROPERTY STRINGS AUTO ON OFF)

add_library(upload STATIC upload.h upload.cpp zugangsdaten.h zugangsdaten.cpp)
target_include_directories(upload PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(upload PUBLIC htmlexport Qt6::Core)

if(APPLE)
    target_link_libraries(upload PRIVATE "-framework Security" "-framework CoreFoundation")
elseif(WIN32)
    target_link_libraries(upload PRIVATE advapi32)
else()
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(LIBSECRET QUIET IMPORTED_TARGET libsecret-1)
    endif()
    if(LIBSECRET_FOUND)
        target_link_libraries(upload PRIVATE PkgConfig::LIBSECRET)
        target_compile_definitions(upload PRIVATE TANZTURNIER_MIT_LIBSECRET)
        message(STATUS "Hochladen: Kennwörter im Schlüsselring (libsecret ${LIBSECRET_VERSION})")
    else()
        message(STATUS "Hochladen: libsecret-1 nicht gefunden – Kennwörter nur für die laufende Sitzung")
    endif()
endif()

set(_tz_upload_curl OFF)
if(NOT TANZTURNIER_UPLOAD STREQUAL "OFF")
    if(APPLE AND NOT CURL_ROOT AND NOT DEFINED ENV{CURL_ROOT})
        foreach(_p /opt/homebrew/opt/curl /usr/local/opt/curl)
            if(EXISTS "${_p}/include/curl/curl.h")
                set(CURL_ROOT "${_p}")
                break()
            endif()
        endforeach()
    endif()
    if(CURL_ROOT)
        # Vor dem System-libcurl suchen (auch über pkg-config).
        list(PREPEND CMAKE_PREFIX_PATH "${CURL_ROOT}")
    endif()
    find_package(CURL 7.84 QUIET COMPONENTS SFTP FTPS)
    if(CURL_FOUND AND CURL_SFTP_FOUND AND CURL_FTPS_FOUND)
        set(_tz_upload_curl ON)
    else()
        set(_tz_grund "kein libcurl ab 7.84 mit SFTP und FTPS gefunden")
        if(CURL_FOUND)
            set(_tz_grund "libcurl ${CURL_VERSION_STRING} gefunden, aber ohne SFTP oder FTPS (${CURL_INCLUDE_DIRS})")
        endif()
        if(TANZTURNIER_UPLOAD STREQUAL "ON")
            message(FATAL_ERROR "Hochladen: ${_tz_grund}. macOS: brew install curl libssh2; Windows: vcpkg install "
                                "curl[ssh,ssl]; Linux: libcurl4-openssl-dev mit libssh2. Ohne Hochladen bauen: "
                                "-DTANZTURNIER_UPLOAD=OFF")
        endif()
        message(WARNING "Hochladen: ${_tz_grund} – baue OHNE Hochladen (SFTP/FTPES). "
                        "Für das Hochladen libcurl mit libssh2 installieren (docs/bauen.md).")
    endif()
endif()

if(_tz_upload_curl)
    message(STATUS "Hochladen: libcurl ${CURL_VERSION_STRING} (${CURL_LIBRARIES}) mit SFTP und FTPS")
    target_sources(upload PRIVATE curltransport.h curltransport.cpp)
    target_link_libraries(upload PRIVATE CURL::libcurl)
    target_compile_definitions(upload PUBLIC TANZTURNIER_MIT_UPLOAD)
endif()
set(TANZTURNIER_MIT_UPLOAD ${_tz_upload_curl} PARENT_SCOPE)
