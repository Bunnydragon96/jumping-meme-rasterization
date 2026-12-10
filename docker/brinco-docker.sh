#!/bin/sh
# Punto de entrada de la imagen de Docker.
# El modo sale de la variable BRINCO_MODO (la fija cada servicio de
# docker-compose.yml) o del primer argumento:
#   video   [opciones]  exporta los cuadros y crea /salida/brinco_<personaje>.mp4 a 30 FPS
#   ventana [opciones]  abre la ventana (requiere un servidor X; ver el manual del usuario)
#   sin modo            los argumentos pasan tal cual al programa (--benchmark, --export, --help...)
# El personaje se elige con la variable PERSONAJE (brinco o voltio).
set -e

modo="${BRINCO_MODO:-}"
case "$1" in
  video|ventana) modo="$1"; shift ;;
esac

case "$modo" in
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
      echo "No hay servidor X (variable DISPLAY vacia). Vea el manual del usuario, seccion 7.4." >&2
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
