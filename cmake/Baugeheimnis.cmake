# Geheimnisse, die beim Bau hineinkommen: Umgebungsvariable <name> oder gleichnamige
# Zeile in .env im Projektordner (nicht im Repository, siehe .gitignore); die Umgebung
# geht vor. Nie mit -D (stünde sonst in CMakeCache.txt), bei GitHub nur als Secret.

# tz_lies_baugeheimnis(<name> <wert> <herkunft>): setzt beide Variablen beim Aufrufer,
# leer = nicht gesetzt. In .env gehen `export`, Anführungszeichen und #-Kommentare.
function(tz_lies_baugeheimnis name wert herkunft)
    if(DEFINED ${name} OR DEFINED CACHE{${name}})
        message(FATAL_ERROR "${name} nur als Umgebungsvariable setzen, nicht mit -D. "
                            "Aus dem Cache entfernen: cmake -U ${name} …")
    endif()
    set(g "$ENV{${name}}")
    set(woher "Umgebung")
    set(env "${PROJECT_SOURCE_DIR}/.env")
    if(EXISTS "${env}")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${env}") # Änderung → neu konfigurieren
    endif()
    if(NOT g AND EXISTS "${env}")
        file(STRINGS "${env}" zeilen REGEX "^[ \t]*(export[ \t]+)?${name}[ \t]*=")
        foreach(z IN LISTS zeilen)
            # Nicht mit "^[^=]*=" ersetzen: CMake setzt ^ nach jedem Treffer neu an, auch der Wert darf = enthalten
            string(FIND "${z}" "=" i)
            math(EXPR i "${i} + 1")
            string(SUBSTRING "${z}" ${i} -1 z)
            string(STRIP "${z}" z)
            string(REGEX REPLACE "[ \t]+#.*$" "" z "${z}")
            string(REGEX REPLACE "^[\"']|[\"'][ \t\r]*$" "" z "${z}")
            set(g "${z}") # die letzte Zeile gilt
        endforeach()
        set(woher ".env")
    endif()
    string(REGEX REPLACE "[ \t\r\n]" "" g "${g}")
    set(${wert} "${g}" PARENT_SCOPE)
    set(${herkunft} "${woher}" PARENT_SCOPE)
endfunction()

# tz_verdecke_hex(<hex> <bytes>): Hexziffern als überdeckte Zahlenfolge für ein C-Feld,
# damit der Wert nicht im Klartext in der Programmdatei steht. Kein Schutz vor gezieltem
# Auslesen. Zurück: b ^ ((i * 167 + 89) & 0xff).
function(tz_verdecke_hex hex bytes)
    set(aus "")
    set(i 0)
    string(LENGTH "${hex}" n)
    if(n GREATER 0)
        math(EXPR ende "${n} - 2")
        foreach(q RANGE 0 ${ende} 2)
            string(SUBSTRING "${hex}" ${q} 2 hh)
            math(EXPR v "0x${hh} ^ ((${i} * 167 + 89) % 256)")
            string(APPEND aus "${v},")
            math(EXPR i "${i} + 1")
        endforeach()
    endif()
    set(${bytes} "${aus}" PARENT_SCOPE)
endfunction()
