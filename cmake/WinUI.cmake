# WinUI 3 (Windows App SDK) ohne Visual-Studio-Paketverwaltung, „self-contained“:
# Die Laufzeit liegt neben dem Programm, auf dem Zielrechner ist nichts zu
# installieren. Lädt die NuGet-Pakete, erzeugt die C++/WinRT-Köpfe und das
# Manifest mit den WinRT-Klassen (gleiches Verfahren wie
# Microsoft.WindowsAppSDK.SelfContained.targets).
#
# Ergebnis: Ziel `winui` (Köpfe, Bibliotheken), WINUI_LAUFZEIT (Ordner zum
# Mitliefern), WINUI_MANIFEST.

set(WINUI_VERSION 1.7.250606001)
set(WINUI_BASIS "${CMAKE_BINARY_DIR}/winui")

if(CMAKE_CXX_COMPILER_ARCHITECTURE_ID STREQUAL "ARM64")
    set(WINUI_ARCH arm64)
else()
    set(WINUI_ARCH x64)
endif()

function(winui_paket name version pruefsumme)
    set(ziel "${WINUI_BASIS}/${name}")
    if(EXISTS "${ziel}/fertig")
        return()
    endif()
    message(STATUS "WinUI: lade ${name} ${version}")
    file(DOWNLOAD "https://api.nuget.org/v3-flatcontainer/${name}/${version}/${name}.${version}.nupkg"
         "${WINUI_BASIS}/${name}.zip" EXPECTED_HASH SHA256=${pruefsumme} TLS_VERIFY ON)
    file(ARCHIVE_EXTRACT INPUT "${WINUI_BASIS}/${name}.zip" DESTINATION "${ziel}")
    file(REMOVE "${WINUI_BASIS}/${name}.zip")
    file(TOUCH "${ziel}/fertig")
endfunction()

winui_paket(microsoft.windowsappsdk ${WINUI_VERSION} b5c1ce9ec903a0a4246fe1847a1d86b7bbb37c677879b7520e4caaff6cd7d2be)
winui_paket(microsoft.windows.cppwinrt 2.0.240405.15 e889007b5d9235931e7340ddf737d2c346eebdd23c619f1f4f2426a2aae47180)
winui_paket(microsoft.web.webview2 1.0.2903.40 ef128016dd1e51c59178c827ed5b8aa3322c57afa8675d930f8109505542ad74)

set(WINUI_SDK "${WINUI_BASIS}/microsoft.windowsappsdk")
set(WINUI_KOEPFE "${WINUI_BASIS}/koepfe")
set(WINUI_LAUFZEIT "${WINUI_BASIS}/laufzeit-${WINUI_ARCH}")
set(WINUI_MANIFEST "${WINUI_BASIS}/winui-${WINUI_ARCH}.manifest")

if(NOT EXISTS "${WINUI_KOEPFE}/winrt/Microsoft.UI.Xaml.Controls.h")
    message(STATUS "WinUI: erzeuge C++/WinRT-Köpfe")
    execute_process(
        COMMAND "${WINUI_BASIS}/microsoft.windows.cppwinrt/bin/cppwinrt.exe"
                -in sdk -in "${WINUI_SDK}/lib/uap10.0" -in "${WINUI_SDK}/lib/uap10.0.18362"
                -in "${WINUI_BASIS}/microsoft.web.webview2/lib/Microsoft.Web.WebView2.Core.winmd"
                -out "${WINUI_KOEPFE}"
        RESULT_VARIABLE rc OUTPUT_VARIABLE aus ERROR_VARIABLE aus)
    if(rc)
        file(REMOVE_RECURSE "${WINUI_KOEPFE}")
        message(FATAL_ERROR "cppwinrt fehlgeschlagen (${rc}): ${aus}")
    endif()
endif()

if(NOT EXISTS "${WINUI_MANIFEST}")
    set(roh "${WINUI_BASIS}/msix-${WINUI_ARCH}")
    file(ARCHIVE_EXTRACT INPUT "${WINUI_SDK}/tools/MSIX/win10-${WINUI_ARCH}/Microsoft.WindowsAppRuntime.1.7.msix"
         DESTINATION "${roh}")
    # Manifest: je DLL die aktivierbaren Klassen aus dem AppxManifest.
    file(READ "${roh}/AppxManifest.xml" appx)
    string(REPLACE ";" "," appx "${appx}")
    string(REGEX MATCHALL "<Path>[^<]+</Path>|ActivatableClassId=\"[^\"]+\"" teile "${appx}")
    set(xml "<?xml version='1.0' encoding='utf-8' standalone='yes'?>\n<assembly manifestVersion='1.0' xmlns:asmv3='urn:schemas-microsoft-com:asm.v3' xmlns:winrtv1='urn:schemas-microsoft-com:winrt.v1' xmlns='urn:schemas-microsoft-com:asm.v1'>\n")
    set(offen FALSE)
    set(dll "")
    foreach(t IN LISTS teile)
        if(t MATCHES "^<Path>([^<]+)</Path>$")
            if(offen)
                string(APPEND xml "  </asmv3:file>\n")
                set(offen FALSE)
            endif()
            set(dll "${CMAKE_MATCH_1}") # erst schreiben, wenn eine Klasse folgt (nicht bei ProxyStub)
        elseif(t MATCHES "\"([^\"]+)\"")
            set(klasse "${CMAKE_MATCH_1}")
            if(NOT offen AND dll MATCHES "[.]dll$")
                string(APPEND xml "  <asmv3:file name='${dll}'>\n")
                set(offen TRUE)
            endif()
            if(offen)
                string(APPEND xml "    <winrtv1:activatableClass name='${klasse}' threadingModel='both'/>\n")
            endif()
        endif()
    endforeach()
    if(offen)
        string(APPEND xml "  </asmv3:file>\n")
    endif()
    string(APPEND xml "</assembly>\n")

    # Mitzuliefern: DLLs, Sprachdateien, Ressourcen; ohne Verwaltungsteile des MSIX.
    file(GLOB_RECURSE dateien RELATIVE "${roh}" "${roh}/*.dll" "${roh}/*.mui" "${roh}/*.pri" "${roh}/*.xbf"
         "${roh}/*.png" "${roh}/*.xaml")
    foreach(d IN LISTS dateien)
        if(NOT d STREQUAL "resources.pri")
            get_filename_component(ordner "${d}" DIRECTORY)
            file(COPY "${roh}/${d}" DESTINATION "${WINUI_LAUFZEIT}/${ordner}")
        endif()
    endforeach()
    # Das Programm hat keine eigenen XAML-Ressourcen: Die der Steuerelemente
    # dienen als Ressourcendatei der Anwendung.
    file(COPY_FILE "${roh}/Microsoft.UI.Xaml.Controls.pri" "${WINUI_LAUFZEIT}/resources.pri")
    file(REMOVE_RECURSE "${roh}")
    file(WRITE "${WINUI_MANIFEST}" "${xml}")
endif()

add_library(winui INTERFACE)
target_include_directories(winui SYSTEM INTERFACE "${WINUI_KOEPFE}" "${WINUI_SDK}/include")
target_link_libraries(winui INTERFACE
    "${WINUI_SDK}/lib/native/win10-${WINUI_ARCH}/Microsoft.UI.Dispatching.lib" windowsapp dwmapi)
