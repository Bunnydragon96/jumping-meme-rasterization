# Imagen de Docker de Brinco (COMP 4046).
# Etapa 1 compila el programa; etapa 2 contiene solo el ejecutable, los
# modelos .obj y ffmpeg para crear el video. Uso: ver docker-compose.yml y
# docs/MANUAL_USUARIO.md, seccion "Ejecutar con Docker".

# ---------------------------------------------------------------- compilacion
FROM ubuntu:24.04 AS build
RUN apt-get update \
 && apt-get install -y --no-install-recommends build-essential cmake libsdl2-dev \
 && rm -rf /var/lib/apt/lists/*
WORKDIR /src
COPY CMakeLists.txt ./
COPY src ./src
COPY tools ./tools
COPY assets ./assets
# SDL2 viene del sistema (libsdl2-dev), asi que no se descarga nada.
RUN cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBRINCO_FETCH_SDL=OFF -DCMAKE_INSTALL_PREFIX=/opt/brinco \
 && cmake --build build --parallel \
 && cmake --install build

# ---------------------------------------------------------------- ejecucion
FROM ubuntu:24.04
RUN apt-get update \
 && apt-get install -y --no-install-recommends libsdl2-2.0-0 ffmpeg xvfb x11vnc novnc websockify \
 && rm -rf /var/lib/apt/lists/*
# Pantalla virtual (Xvfb) + VNC (x11vnc) + cliente web (noVNC): la ventana de Brinco se ve en
# el navegador sin servidor X en el equipo. index.html abre vnc.html y se conecta solo.
RUN printf '%s\n' '<!DOCTYPE html><meta charset="utf-8"><title>Brinco</title>' \
      '<meta http-equiv="refresh" content="0; url=vnc.html?autoconnect=1&amp;resize=scale">' \
      > /usr/share/novnc/index.html
COPY --from=build /opt/brinco /opt/brinco
COPY docker/brinco-docker.sh /usr/local/bin/brinco-docker
# sed quita los \r por si el repositorio se descargo con finales de linea de Windows (CRLF).
RUN sed -i 's/\r$//' /usr/local/bin/brinco-docker && chmod +x /usr/local/bin/brinco-docker
ENV PATH=/opt/brinco/bin:$PATH \
    BRINCO_ASSETS=/opt/brinco/share/brinco/assets \
    PERSONAJE=brinco
WORKDIR /salida
ENTRYPOINT ["brinco-docker"]
