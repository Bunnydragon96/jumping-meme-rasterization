#!/bin/sh
# Punto de entrada de la imagen de Docker.
# El modo sale de la variable BRINCO_MODO (la fija cada servicio de
# docker-compose.yml) o del primer argumento:
#   web     [opciones]  abre el programa en una pantalla virtual y la publica en el navegador
#                       (http://localhost:6080); no hace falta ningun servidor X en el equipo
#   video   [opciones]  exporta los cuadros y crea /salida/brinco_<personaje>.mp4 a 30 FPS
#   ventana [opciones]  abre la ventana en un servidor X del equipo (variable DISPLAY)
#   sin modo            los argumentos pasan tal cual al programa (--benchmark, --export, --help...)
# El personaje del video se elige con la variable PERSONAJE (brinco o voltio).
set -e

modo="${BRINCO_MODO:-}"
case "$1" in
  web|video|ventana) modo="$1"; shift ;;
esac

case "$modo" in
  web)
    # Pantalla virtual vertical: la ventana de Brinco (9:16) la llena casi por completo.
    export DISPLAY=:99
    pantalla="${BRINCO_PANTALLA:-600x1080}"
    puerto="${BRINCO_PUERTO:-6080}"
    rm -f /tmp/.X99-lock /tmp/.X11-unix/X99
    Xvfb "$DISPLAY" -screen 0 "${pantalla}x24" -nolisten tcp >/tmp/xvfb.log 2>&1 &
    pids="$!"
    n=0
    while [ ! -S /tmp/.X11-unix/X99 ] && [ "$n" -lt 50 ]; do sleep 0.1; n=$((n + 1)); done
    # x11vnc solo escucha dentro del contenedor; websockify lo convierte a WebSocket
    # y sirve la pagina de noVNC (index.html redirige a vnc.html con la conexion automatica).
    x11vnc -display "$DISPLAY" -forever -shared -nopw -localhost -rfbport 5900 -wait 10 -defer 10 -quiet -o /tmp/x11vnc.log >/dev/null 2>&1 &
    pids="$pids $!"
    websockify --web /usr/share/novnc "$puerto" localhost:5900 >/dev/null 2>&1 &
    pids="$pids $!"
    echo "Brinco listo: abre la experiencia interactiva en http://localhost:${BRINCO_PUERTO_PUBLICO:-$puerto}"
    echo "Esc cierra el programa y el contenedor; Ctrl+C aqui tambien."
    brinco "$@" || true
    kill $pids 2>/dev/null || true
    ;;
  video)
    cuadros=$(mktemp -d)
    brinco --export "$cuadros" --personaje "$PERSONAJE" "$@"
    salida="/salida/brinco_${PERSONAJE}.mp4"
    primero=$(ls "$cuadros" | head -n 1 | tr -cd '0-9' | sed 's/^0*//')
    echo "Creando $salida con ffmpeg..."
    ffmpeg -y -loglevel error -framerate 30 -start_number "${primero:-0}" -i "$cuadros/cuadro_%05d.bmp" \
      -c:v libx264 -pix_fmt yuv420p -r 30 "$salida"
    rm -rf "$cuadros"
    echo "Listo: $salida"
    ;;
  ventana)
    if [ -z "$DISPLAY" ]; then
      echo "No hay servidor X (variable DISPLAY vacia). Vea el manual del usuario, seccion 7.5." >&2
      exit 1
    fi
    exec brinco "$@"
    ;;
  *)
    # Sin modo ni argumentos: mostrar la ayuda en lugar de intentar abrir una ventana.
    [ $# -eq 0 ] && set -- --help
    exec brinco "$@"
    ;;
esac
