# Linux-Bauumgebung für Tanzturnier.
# Debian 13 (trixie) liefert Qt 6.8 inkl. qtwebsockets;
# der Code verlangt Qt >= 6.8 (siehe oberste CMakeLists.txt).
# Hochladen (SFTP/FTPES): libcurl mit libssh2 und OpenSSL; Kennwörter im
# Schlüsselring über libsecret. Ob das libcurl der Distribution SFTP über
# libssh2 kann, prüft CMake (find_package(CURL COMPONENTS SFTP FTPS)) und
# das Programm beim Start des Hochladens (CurlTransport::verfuegbar).
# Das Programm curl braucht paketablage, um das fertige .deb hochzuladen.
FROM debian:trixie-slim

ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
        build-essential cmake ninja-build git curl pkg-config ca-certificates file patchelf \
        qt6-base-dev qt6-base-private-dev qt6-base-dev-tools qt6-tools-dev qt6-l10n-tools qt6-translations-l10n qt6-websockets-dev \
        libgl-dev libxkbcommon-dev libcups2-dev \
        libcurl4-openssl-dev libssh2-1-dev libsecret-1-dev \
        fonts-dejavu-core fonts-liberation \
    && apt-get clean && rm -rf /var/lib/apt/lists/*

# Normaler Benutzer: Tests wie „Speichern in schreibgeschützten Ordner" sind
# als root nicht aussagekräftig (root darf überall schreiben).
RUN useradd -m -u 1000 bauer && mkdir /build && chown bauer /build
USER bauer
ENV QT_QPA_PLATFORM=offscreen HOME=/home/bauer LANG=C.UTF-8
# Quellbaum wird schreibgeschützt nach /src gehängt, gebaut wird in /build.
WORKDIR /build
