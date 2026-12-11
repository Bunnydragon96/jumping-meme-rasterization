# Manual del usuario

Este manual explica cómo usar Brinco una vez que el programa está compilado. Si todavía no tiene el ejecutable, siga primero el [manual del administrador](MANUAL_ADMINISTRADOR.md).

## 1. Qué hace el programa

Brinco muestra una animación 3D de 21 segundos que se repite de forma continua. La animación siempre corre a 30 cuadros por segundo. Usted puede pausarla en cualquier momento y, mientras está en pausa, mover la cámara alrededor del personaje para verlo desde cualquier ángulo.

## 2. Cómo abrir el programa

| Sistema | Comando desde la carpeta del proyecto |
| --- | --- |
| macOS | `./build/brinco` |
| Windows 11 | `.\build\Release\brinco.exe` |

También puede abrir el ejecutable con doble clic desde Finder o el Explorador de archivos. Se abre una ventana vertical (formato 9:16, como un video de teléfono) con la pantalla de selección de personaje. La ventana se puede agrandar; la imagen mantiene su proporción y se añaden franjas negras si hace falta.

Junto al ejecutable debe estar la carpeta `assets`, que contiene los modelos 3D (`.obj`). La compilación la copia allí sola. Si mueve el ejecutable a otro lugar, mueva también esa carpeta, o indique dónde está con `--assets CARPETA`.

### Elegir el personaje

![Pantalla de selección: Brinco y Voltio](img/seleccion_personajes.jpg)

Hay dos personajes: **Brinco**, un coquí con pañuelo, y **Voltio**, un robot con antena. Al abrir el programa, la cámara gira alrededor del personaje seleccionado.

| Tecla | Acción |
| --- | --- |
| Flecha izquierda o A | Personaje anterior |
| Flecha derecha o D | Personaje siguiente |
| Enter o Espacio | Comenzar la animación con ese personaje |
| E (durante la animación) | Volver a la pantalla de selección |

Para saltar la pantalla de selección, abra el programa con `--personaje brinco` o `--personaje voltio`.

## 3. La pantalla

![Pausa, vista de normales y vista de tiles](img/pausa_y_vistas.jpg)

| Elemento | Dónde está | Qué muestra |
| --- | --- | --- |
| Panel de rendimiento | Arriba a la izquierda | Cuadros por segundo reales y el límite (30), tiempo de render por cuadro, hilos en uso, objetos y triángulos dibujados, y el tiempo de cada etapa con una barra |
| Barra de tiempo | Abajo | Personaje, avance de la animación (0 a 21 segundos) y velocidad de reproducción |
| Letrero PAUSA | Centro superior | Aparece cuando la animación está detenida, con un recordatorio de los controles de cámara |
| Nombre de la vista | Arriba a la derecha | Aparece cuando hay una vista de depuración activa |

El panel se oculta y se muestra con la tecla Tab.

## 4. Controles

### Reproducción

| Tecla | Acción |
| --- | --- |
| Espacio | Pausar o continuar |
| R | Reiniciar la animación desde el principio |
| E | Volver a la pantalla de selección de personaje |
| N | Avanzar un solo cuadro (solo en pausa) |
| - (guion) | Reproducir más lento: 1x, 0.5x, 0.25x |
| = (igual) | Reproducir más rápido: hasta 2x |

### Cámara (solo en pausa)

| Tecla | Acción |
| --- | --- |
| Flecha izquierda o A | Girar la cámara hacia la izquierda alrededor del personaje |
| Flecha derecha o D | Girar hacia la derecha |
| Flecha arriba o W | Subir la cámara |
| Flecha abajo o S | Bajar la cámara |
| Z | Acercar |
| X | Alejar |
| C | Volver a la cámara original de la escena |

Al continuar la animación con Espacio, la cámara regresa suavemente a su recorrido original. La cámara nunca atraviesa el suelo ni el mar.

### Visualización

| Tecla | Acción |
| --- | --- |
| 1 | Imagen final |
| 2 | Vista de normales (cada color indica hacia dónde mira la superficie) |
| 3 | Vista de profundidad (más claro significa más cerca) |
| 4 | Vista de tiles: cada color indica qué hilo dibujó esa región de la pantalla |
| Tab | Mostrar u ocultar el panel de rendimiento |
| H o F1 | Mostrar u ocultar la ayuda con todos los controles |
| F o F11 | Pantalla completa |
| P | Guardar una captura de pantalla como `captura_001.bmp` en la carpeta actual |

### Rendimiento

| Tecla | Acción |
| --- | --- |
| T | Usar un hilo más (al pasar del máximo vuelve a 1) |
| Mayús + T | Usar un hilo menos |
| K | Activar o desactivar el descarte de objetos fuera de la cámara (culling) |

### Salir

Presione Esc o cierre la ventana. Al salir, el programa imprime en la terminal un resumen del rendimiento de la sesión.

## 5. Tareas comunes

### Ver al personaje desde todos los ángulos

1. Espere al momento que le interese y presione Espacio.
2. Mantenga presionada la flecha izquierda o derecha para rodear al personaje.
3. Use las flechas arriba y abajo para cambiar la altura, y Z o X para acercarse o alejarse.
4. Presione C si quiere volver al encuadre original, o Espacio para continuar.

### Revisar un movimiento cuadro por cuadro

1. Presione Espacio para pausar.
2. Presione N repetidamente. Cada pulsación avanza un cuadro (1/30 de segundo).

### Guardar una imagen

Presione P. El archivo `captura_NNN.bmp` se crea en la carpeta desde la que abrió el programa. Si no quiere el panel en la imagen, ocúltelo antes con Tab.

### Observar el efecto del paralelismo

1. Presione 4 para activar la vista de tiles.
2. Presione T varias veces. Verá cambiar la cantidad de colores (uno por hilo) y el tiempo de la etapa Rasterizado en el panel.

## 6. Crear un video de la animación

El programa puede guardar todos los cuadros como imágenes, sin abrir la ventana:

```bash
./build/brinco --export cuadros
```

Esto crea la carpeta `cuadros` con 630 imágenes (`cuadro_00000.bmp` a `cuadro_00629.bmp`), que corresponden a 21 segundos a 30 cuadros por segundo. Al terminar, el programa muestra el comando de ffmpeg para unirlas en un video MP4 de 30 FPS:

```bash
ffmpeg -framerate 30 -start_number 0 -i "cuadros/cuadro_%05d.bmp" -c:v libx264 -pix_fmt yuv420p -r 30 brinco.mp4
```

Para exportar la animación de Voltio, añada `--personaje voltio`. Para exportar solo una parte, use `--from` y `--to` con los segundos de inicio y fin, por ejemplo `--export cuadros --from 4 --to 14`. Las 630 imágenes ocupan cerca de 1 GB; puede borrar la carpeta después de crear el video.

## 7. Ejecutar con Docker

Docker permite usar Brinco sin instalar un compilador ni SDL2: la imagen ya trae el programa compilado, los modelos, ffmpeg y una pantalla virtual. Con `docker compose up` el programa corre dentro del contenedor y se maneja desde el navegador, con las mismas teclas de la sección 4; también sirve para crear el video o medir el rendimiento. El ejecutable normal (secciones 2 a 5) sigue siendo la forma más fluida de verlo en Windows y macOS.

### 7.1 Requisitos

- Docker Desktop (Windows 11 o macOS) o Docker Engine con el complemento Compose (Linux). Compruebe que funciona con `docker compose version`.
- La carpeta del proyecto (con `Dockerfile` y `docker-compose.yml`).

### 7.2 Crear la imagen (una sola vez)

Desde la carpeta del proyecto:

```bash
docker compose build
```

Esto compila Brinco dentro de un contenedor de Ubuntu 24.04 y crea la imagen `brinco:1.1`. La primera vez tarda unos minutos porque descarga Ubuntu; las siguientes es casi inmediato. Repítalo solo si cambia el código o los modelos.

### 7.3 Abrir el programa y manejarlo desde el navegador

```bash
docker compose up
```

Cuando la terminal muestre `Brinco listo: abre la experiencia interactiva en http://localhost:6080`, abra esa dirección en el navegador. Aparece la pantalla de selección de personaje; haga clic una vez sobre la imagen para que reciba el teclado y use las teclas de la sección 4 (flechas y Enter para elegir, Espacio para pausar, flechas, A, D, W, S, Z y X para mover la cámara en pausa, F para llenar la pantalla virtual). Para cerrar, presione Esc en el programa o Ctrl+C en la terminal.

Cómo funciona: dentro del contenedor, el programa dibuja en una pantalla virtual (Xvfb); x11vnc la comparte y noVNC la muestra en una página web. Por eso no hace falta instalar un servidor X en Windows ni en macOS. El programa calcula la animación a 30 FPS dentro del contenedor, pero la imagen llega al navegador por VNC, que comprime y puede saltar cuadros; para ver la fluidez real use el ejecutable normal o el video.

El puerto 6080 solo se abre en su propio equipo (`127.0.0.1`), no en la red. Si está ocupado, use otro: `PUERTO=8080 docker compose up` en macOS y Linux, o `$env:PUERTO=8080; docker compose up` en PowerShell, y abra <http://localhost:8080>.

### 7.4 Video, perfil de rendimiento y cuadros

Todos los resultados aparecen en la carpeta `salida` del proyecto, que se crea sola.

| Quiero... | Comando | Resultado |
| --- | --- | --- |
| El video con Brinco | `docker compose run --rm video` | `salida/brinco_brinco.mp4` (21 s, 30 FPS, 540 x 960) |
| El video con Voltio | `docker compose run --rm -e PERSONAJE=voltio video` | `salida/brinco_voltio.mp4` |
| El perfil de rendimiento | `docker compose run --rm benchmark` | Tabla en la terminal y `salida/benchmark.csv` |
| Los 630 cuadros sueltos | `docker compose run --rm cuadros` | `salida/cuadros/cuadro_00000.bmp` a `cuadro_00629.bmp` |
| Solo una parte del video | `docker compose run --rm video --from 4 --to 14` | Video de los segundos 4 a 14 |
| Cualquier otra opción | `docker compose run --rm benchmark --help` para verlas y luego, por ejemplo, `docker compose run --rm benchmark --benchmark --threads 2` | Lo que haga esa opción |

`--rm` borra el contenedor al terminar; la imagen y la carpeta `salida` se quedan. El video tarda menos de 20 segundos en una computadora de 4 núcleos.

En Linux, los archivos de `salida` pertenecen al usuario `root`. Si quiere que sean suyos, añada `--user "$(id -u):$(id -g)"` después de `run`.

### 7.5 Ventana nativa desde Docker (opcional)

Si el sistema ya tiene un servidor X, el contenedor puede abrir una ventana propia en lugar de usar el navegador. Es más fluida, pero cada sistema necesita su servidor X. Como la imagen no usa la tarjeta de video, SDL2 dibuja en modo de software.

| Sistema | Pasos |
| --- | --- |
| Linux | `xhost +local:docker` y luego `docker compose run --rm ventana-x11` |
| Windows 11 (WSL 2) | Abra una terminal de Ubuntu en WSL (WSLg ya trae servidor X), entre a la carpeta del proyecto y ejecute `docker compose run --rm ventana-x11` |
| macOS | Instale XQuartz, active en sus preferencias "Permitir conexiones de clientes de red", reinicie XQuartz, ejecute `xhost +localhost` y luego `docker compose run --rm ventana-x11` |

Para empezar directamente con un personaje: `docker compose run --rm ventana-x11 --personaje voltio`.

### 7.6 Sin Docker Compose

Los mismos pasos con `docker` solo:

```bash
docker build -t brinco:1.1 .
docker run --rm -v "$PWD/salida:/salida" brinco:1.1 video
docker run --rm -v "$PWD/salida:/salida" -e PERSONAJE=voltio brinco:1.1 video
docker run --rm -v "$PWD/salida:/salida" brinco:1.1 --benchmark --csv /salida/benchmark.csv
```

En PowerShell de Windows, cambie `$PWD/salida` por `${PWD}/salida`.

## 8. Opciones al abrir el programa

| Opción | Efecto |
| --- | --- |
| `--personaje NOMBRE` | `brinco` o `voltio`; abre la animación directamente con ese personaje |
| `--assets CARPETA` | Indica dónde están los modelos `.obj` si el programa no los encuentra solo |
| `--paused` | Abre la ventana con la animación en pausa |
| `--no-hud` | Abre la ventana sin el panel de rendimiento |
| `--threads N` | Usa N hilos en lugar de todos los disponibles |
| `--width N --height N` | Cambia la resolución de la imagen (por defecto 540 por 960) |
| `--help` | Muestra todas las opciones |

## 9. Problemas frecuentes

| Problema | Solución |
| --- | --- |
| La animación se ve lenta o entrecortada | Verifique en el panel que FPS marque cerca de 30. Si es menor, confirme que el programa se compiló en modo Release (vea el manual del administrador), cierre otras aplicaciones o baje la resolución, por ejemplo `--width 405 --height 720` |
| Las flechas no mueven la cámara | La cámara solo se mueve en pausa. Presione Espacio primero |
| La ventana no cabe en la pantalla | Arrastre el borde para achicarla o presione F para pantalla completa |
| No aparece el panel de rendimiento | Presione Tab (en la pantalla de selección no se muestra) |
| "No se encontro la carpeta 'assets'" | El programa no encuentra los modelos. Ponga la carpeta `assets` junto al ejecutable o ábralo con `--assets RUTA/assets` |
| Docker: "Cannot connect to the Docker daemon" | Abra Docker Desktop y espere a que diga que está en ejecución |
| Docker: `ventana-x11` no abre ("No se pudo iniciar SDL") | Falta el servidor X o el permiso. Revise la sección 7.5, o use `docker compose up` y el navegador (sección 7.3), que no necesita servidor X |
| Docker: <http://localhost:6080> no responde | Espere a que la terminal muestre "Brinco listo: abre la experiencia interactiva en http://localhost:6080". Si el puerto 6080 está ocupado, `docker compose up` falla al arrancar: use otro puerto con la variable `PUERTO` (sección 7.3) |
| Docker: el navegador muestra la imagen pero las teclas no hacen nada | Haga clic una vez sobre la imagen para darle el foco |
| La tecla N no hace nada | Solo funciona en pausa |
| No encuentro la captura de pantalla | Se guarda en la carpeta desde la que se abrió el programa. Si lo abrió con doble clic en macOS, suele ser su carpeta personal |
