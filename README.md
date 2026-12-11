# Brinco: animación 3D por rasterización en CPU

Proyecto final de COMP 4046 (Gráficas por Computadora), Universidad de Puerto Rico en Mayagüez.
Autor: Johnel Cunningham Rivera.

Brinco es una animación 3D de 21 segundos dibujada por un rasterizador escrito desde cero en C++17. El programa no usa OpenGL, Direct3D, Metal ni la tarjeta gráfica: cada píxel se calcula en la CPU con las técnicas del curso (transformaciones, recorte, funciones de arista, z-buffer, interpolación con corrección de perspectiva e iluminación por píxel). La animación corre a 30 cuadros por segundo, se puede pausar en cualquier momento y, en pausa, la cámara puede orbitar alrededor del personaje con el teclado.

![Secuencia de la animación](docs/img/secuencia.jpg)

## La animación

Al abrir el programa se elige el personaje: **Brinco**, un coquí con pañuelo, o **Voltio**, un robot con antena. El personaje recorre una meseta sobre su tabla flotante, salta por una rampa al borde del risco, hace cinco trucos durante la caída mientras cruza tres aros flotantes, cae al mar y se aleja navegando hacia un faro. La idea de la secuencia (recorrido, salto, trucos en el aire, caída al agua) está inspirada en un video de TikTok; el personaje, la escena, los modelos y los efectos son diseños propios.

Todos los objetos son modelos predefinidos: 58 archivos `.obj` en `assets/models/` (38 del escenario y 10 piezas por personaje). El programa los carga al iniciar y arma la escena colocando 225 copias, cada una con su propia traslación, rotación y escala. Hay 14 tipos de objeto distintos: la meseta de lanzamiento, el camino de piedra con rampa, el arco con banderines, palmas, arbustos con flores, rocas, ruinas, islotes flotantes, aros, nubes, peñones, veleros, boyas y un faro, además del mar y de los personajes con su tabla.

![Selección de personaje](docs/img/seleccion_personajes.jpg)

## Inicio rápido

Requisitos: CMake 3.16 o más reciente, un compilador de C++17 y conexión a internet la primera vez (CMake descarga SDL2 automáticamente).

macOS (Terminal):

```bash
cmake -S . -B build
cmake --build build
./build/brinco
```

Windows 11, sin compilar: en GitHub abra la pestaña **Actions**, entre a la última ejecución de "Compilacion multiplataforma" que terminó bien y descargue el artefacto `brinco-windows-x64`. Descomprímalo y haga doble clic en `brinco.exe`. No necesita instalar nada más.

Windows 11, compilando (PowerShell, con Visual Studio 2022):

```powershell
cmake -S . -B build
cmake --build build --config Release
.\build\Release\brinco.exe
```

### Ver el programa en el navegador con Docker

No hace falta compilador, SDL2 ni servidor X: el programa corre dentro de un contenedor y usted lo maneja desde el navegador.

1. Instale Docker Desktop (Windows 11 o macOS) o Docker Engine con Compose (Linux), **ábralo** y espere a que diga que está en ejecución.
2. Abra una terminal **dentro de la carpeta del proyecto** (la que contiene `docker-compose.yml`). En Windows: en el Explorador de archivos entre a la carpeta, haga clic derecho en un espacio vacío y elija "Abrir en Terminal".
3. Cree la imagen. Se hace una sola vez y tarda unos minutos la primera vez porque descarga Ubuntu 24.04:

   ```bash
   docker compose build
   ```

4. Arranque el programa y **deje esa terminal abierta**:

   ```bash
   docker compose up
   ```

   Cuando la terminal muestre este mensaje, siga al paso 5:

   ```text
   Brinco listo: abre la experiencia interactiva en http://localhost:6080
   ```
5. Abra su navegador (Chrome, Edge, Firefox o Safari) y escriba en la barra de direcciones <http://localhost:6080>. Aparece la pantalla "Elige tu personaje".
6. Haga clic una vez sobre la imagen, para que reciba el teclado, y use las teclas de la tabla de abajo: flechas y Enter para elegir, Espacio para pausar.
7. Para cerrar, presione Esc en el programa o Ctrl+C en la terminal.

Si <http://localhost:6080> no abre, revise que Docker Desktop esté en ejecución y que la terminal ya haya mostrado `Brinco listo: abre la experiencia interactiva en http://localhost:6080`. Si el puerto 6080 está ocupado, use otro: `$env:PUERTO=8080; docker compose up` en PowerShell, o `PUERTO=8080 docker compose up` en macOS y Linux, y abra `http://localhost:8080`.

Otras cosas que se pueden hacer con el mismo `docker compose` (los resultados quedan en la carpeta `salida/`, que se crea sola):

```bash
docker compose run --rm video                        # video de Brinco en salida/brinco_brinco.mp4
docker compose run --rm -e PERSONAJE=voltio video    # video de Voltio en salida/brinco_voltio.mp4
docker compose run --rm benchmark                    # perfil de rendimiento en salida/benchmark.csv
```

Los pasos detallados de instalación están en el [manual del administrador](docs/MANUAL_ADMINISTRADOR.md) y los de Docker en el [manual del usuario](docs/MANUAL_USUARIO.md#7-ejecutar-con-docker).

## Controles principales

| Tecla | Acción |
| --- | --- |
| Flechas y Enter | Elegir personaje en la pantalla inicial |
| E | Volver a la selección de personaje |
| Espacio | Pausar o continuar la animación |
| Flechas o A, D, W, S | Orbitar la cámara alrededor del personaje (solo en pausa) |
| Z, X | Acercar y alejar la cámara (solo en pausa) |
| C | Volver a la cámara original |
| H | Mostrar la ayuda con todos los controles |
| Esc | Salir |

La lista completa está en el [manual del usuario](docs/MANUAL_USUARIO.md).

## Modos de ejecución

| Comando | Qué hace |
| --- | --- |
| `brinco` | Ventana interactiva a 30 FPS, empieza en la selección de personaje |
| `brinco --personaje voltio` | Ventana directamente con Voltio (también sirve con `--export` y `--benchmark`) |
| `brinco --benchmark` | Mide el rendimiento con 1, 2, 4... hilos y guarda `benchmark.csv` |
| `brinco --export cuadros` | Guarda los 630 cuadros como imágenes BMP para crear un video a 30 FPS |
| `brinco --help` | Muestra todas las opciones |

## Organización del proyecto

```
brinco-rasterizer/
├── CMakeLists.txt          Compilación para macOS y Windows
├── Dockerfile              Imagen de Docker (compila y empaca el programa)
├── docker-compose.yml      Servicios: brinco (navegador), video, benchmark, cuadros y ventana-x11
├── README.md               Este archivo
├── CLAUDE.md               Bitácora de progreso del proyecto
├── docs/
│   ├── MANUAL_USUARIO.md          Cómo usar el programa
│   ├── MANUAL_ADMINISTRADOR.md    Instalación, compilación, configuración y mantenimiento
│   ├── ARQUITECTURA.md            Documentación técnica del código
│   ├── RENDIMIENTO.md             Perfil de rendimiento y paralelismo
│   └── benchmark_ejemplo.csv      Resultados de ejemplo del benchmark
├── assets/models/          Los 58 modelos .obj (escenario, personajes, sombra)
├── tools/modelgen/         Herramienta con la que se crearon los modelos
├── docker/                 Punto de entrada de la imagen de Docker
└── src/
    ├── main.cpp            Opciones de línea de comandos
    ├── core/               Matemática, grupo de hilos y perfilador
    ├── render/             Rasterizador, sombreado, partículas, HUD, imágenes y lector OBJ
    ├── scene/              Personajes, mundo, biblioteca de modelos, partículas, cámara y escena
    ├── anim/               Línea de tiempo: trayectoria, poses, trucos y cámara
    └── app/                Motor, ventana (SDL2), benchmark y exportación
```

Cada carpeta depende solo de las que están arriba de ella en esta lista: `core` no depende de nada, `render` usa `core`, `scene` y `anim` usan `render`, y `app` une todo.

## Bibliotecas

| Biblioteca | Uso | Compatibilidad |
| --- | --- | --- |
| Biblioteca estándar de C++17 | Todo el rasterizador, hilos (`std::thread`), temporizadores | macOS y Windows 11 |
| SDL2 2.32.8 | Abrir la ventana, leer el teclado y copiar la imagen final a la pantalla | macOS y Windows 11 |

SDL2 no dibuja la escena. Solo recibe el arreglo de píxeles ya calculado por el rasterizador y lo muestra.

## Originalidad y licencias

Este proyecto no incluye modelos, texturas, imágenes, audio ni código de terceros, con la única excepción de la biblioteca SDL2, que se distribuye bajo la licencia zlib y permite su uso libre. Todos los modelos de `assets/models/` se diseñaron para este proyecto con la herramienta `tools/modelgen`, a partir de formas básicas (cajas, esferas, cilindros, toros). Los personajes Brinco y Voltio y la escena son diseños originales y no reproducen personajes, escenarios, logotipos ni música de ningún videojuego o video. El video de TikTok que inspiró la idea no forma parte del proyecto y no debe incluirse en la entrega.

## Documentación

1. [Manual del usuario](docs/MANUAL_USUARIO.md)
2. [Manual del administrador](docs/MANUAL_ADMINISTRADOR.md)
3. [Arquitectura y técnicas](docs/ARQUITECTURA.md)
4. [Perfil de rendimiento y paralelismo](docs/RENDIMIENTO.md)
5. [Manual del desarrollador](docs/MANUAL_DESARROLLADOR.md): cómo se crearon los modelos, cómo se transformaron con traslación, rotación y escala, cómo se arma la escena, luz, sombras, reflejos y optimizaciones, con el porqué de cada decisión
