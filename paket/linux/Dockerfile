# Linux-Bauumgebung für Tanzturnier.
# Debian 13 (trixie) liefert Qt 6.8 inkl. qtwebsockets und qtmultimedia;
# der Code verlangt Qt >= 6.8 (siehe oberste CMakeLists.txt).
# Hochladen (SFTP/FTPES): libcurl mit libssh2 und OpenSSL; Kennwörter im
# Schlüsselring über libsecret. Ob das libcurl der Distribution SFTP über
# libssh2 kann, prüft CMake (find_package(CURL COMPONENTS SFTP FTPS)) und
# das Programm beim Start des Hochladens (CurlTransport::verfuegbar).
# Das Programm curl braucht paketablage, um die fertigen Pakete hochzuladen.

# OMT-Bibliotheken für alle Pakete (paket/omt). Eigene Stufe, damit clang und das .NET SDK
# nicht im Bauabbild landen.
FROM debian:trixie-slim AS omt
RUN apt-get update && apt-get install -y --no-install-recommends \
        clang g++ git curl ca-certificates zlib1g-dev \
    && rm -rf /var/lib/apt/lists/*
COPY omt /omt
RUN /omt/bauen.sh /opt/omt

FROM debian:trixie-slim

ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
        build-essential cmake ninja-build ccache git curl pkg-config ca-certificates file patchelf \
        qt6-base-dev qt6-base-private-dev qt6-base-dev-tools qt6-tools-dev qt6-l10n-tools qt6-translations-l10n qt6-websockets-dev qt6-multimedia-dev \
        libgl-dev libxkbcommon-dev libcups2-dev \
        libcurl4-openssl-dev libssh2-1-dev libsecret-1-dev \
        fonts-dejavu-core fonts-liberation \
        python3-behave python3-pil python3-numpy nodejs nsis \
    && apt-get clean && rm -rf /var/lib/apt/lists/*

# Für .rpm und AppImage (paket.sh). libsquashfuse steckt im Kopf des AppImage.
RUN apt-get update && apt-get install -y --no-install-recommends \
        rpm squashfs-tools libsquashfuse-dev libzstd-dev \
    && apt-get clean && rm -rf /var/lib/apt/lists/*

# Schlankes libcurl für .rpm und AppImage, aus dem Quelltextpaket von Debian (apt
# prüft die Unterschrift): Fedora und openSUSE bauen ihres ohne libssh2, damit ginge
# das Hochladen per SFTP nicht. Nur OpenSSL, libssh2 und zlib, weil das volle
# libcurl von Debian Kerberos, LDAP und mehr nachzöge. Gleicher SONAME und gleiche
# Symbolversion (CURL_OPENSSL_4) wie das von Debian, gegen das gebaut wird.
RUN sed 's/^Types: deb$/Types: deb-src/' /etc/apt/sources.list.d/debian.sources > /etc/apt/sources.list.d/quellen.sources \
    && apt-get update && mkdir /tmp/curl && cd /tmp/curl && chmod 777 . && apt-get source curl && cd curl-*/ \
    && ./configure --prefix=/opt/curl-schlank --disable-static --enable-versioned-symbols \
        --with-openssl --with-libssh2 --with-zlib --without-libpsl --without-libidn2 --without-brotli --without-zstd \
        --without-nghttp2 --without-nghttp3 --without-ngtcp2 --without-librtmp --without-gssapi \
        --disable-ldap --disable-ldaps --disable-manual --disable-docs \
    && make -j6 -C lib && make -C lib install \
    && rm -rf /tmp/curl /etc/apt/sources.list.d/quellen.sources /var/lib/apt/lists/*

# Schlankes FFmpeg für alle Pakete (Hintergrundvideo, ADR-39), wie libcurl aus dem Quelltextpaket von
# Debian: Dessen eigenes zieht rund 60 Bibliotheken nach, darunter x264 und x265 (GPL), und jede
# Distribution hat eine andere Fassung. Nur Abspielen aus Dateien, ohne GPL-Teile und ohne fremde Bibliotheken.
RUN apt-get update && apt-get install -y --no-install-recommends nasm \
    && sed 's/^Types: deb$/Types: deb-src/' /etc/apt/sources.list.d/debian.sources > /etc/apt/sources.list.d/quellen.sources \
    && apt-get update && mkdir /tmp/ffmpeg && cd /tmp/ffmpeg && chmod 777 . && apt-get source ffmpeg && cd ffmpeg-*/ \
    && ./configure --prefix=/opt/ffmpeg-schlank --enable-shared --disable-static --disable-programs --disable-doc \
        --disable-autodetect --disable-network --disable-avdevice --disable-avfilter --disable-postproc --disable-everything \
        --enable-protocol=file --enable-demuxer=mov,matroska,avi,mpegts,mpegps \
        --enable-decoder=h264,hevc,vp8,vp9,mpeg4,mpeg2video,mjpeg,prores,dnxhd \
        --enable-decoder=aac,mp3,ac3,opus,vorbis,flac,pcm_s16le,pcm_s16be,pcm_s24le \
        --enable-parser=h264,hevc,vp8,vp9,mpeg4video,mpegvideo,mjpeg,dnxhd,aac,mpegaudio,ac3,opus,vorbis,flac \
    && make -j6 && make install && cp COPYING.LGPLv2.1 /opt/ffmpeg-schlank/ \
    && rm -rf /tmp/ffmpeg /etc/apt/sources.list.d/quellen.sources /var/lib/apt/lists/*

COPY --from=omt /opt/omt /opt/omt

# Normaler Benutzer: Tests wie „Speichern in schreibgeschützten Ordner" sind
# als root nicht aussagekräftig (root darf überall schreiben).
RUN useradd -m -u 1000 bauer && mkdir /build && chown bauer /build
USER bauer
ENV QT_QPA_PLATFORM=offscreen HOME=/home/bauer LANG=C.UTF-8
# Quellbaum wird schreibgeschützt nach /src gehängt, gebaut wird in /build.
WORKDIR /build
