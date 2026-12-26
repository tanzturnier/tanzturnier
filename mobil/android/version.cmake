# Gibt die Versionsnummer des Commits aus (cmake -P, im Projektordner aufrufen).
cmake_minimum_required(VERSION 3.21)
set(TANZTURNIER_PAKET ON) # ohne lesbaren Commit abbrechen statt die Uhrzeit zu nehmen
include(${CMAKE_CURRENT_LIST_DIR}/../../cmake/Version.cmake)
message("VERSION=${TANZTURNIER_ZEITVERSION}")
