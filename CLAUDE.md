# CLAUDE.md

Bitácora y guía de trabajo del proyecto final de COMP 4046 (Gráficas por Computadora, UPRM, Prof. Edwin Flórez). Mantener este archivo al día cada vez que se trabaje en el proyecto: actualizar "Estado actual", marcar pendientes y añadir una entrada a la bitácora.

## Qué es el proyecto

Brinco: animación 3D de 21 s dibujada por un rasterizador por software propio en C++17, a 30 FPS, con pausa, cámara orbital en pausa y selección entre dos personajes (Brinco y Voltio). Todos los objetos son modelos `.obj` predefinidos en `assets/models/`. Inspirada en la estructura de un video de TikTok (recorrido, salto, trucos en el aire, caída al agua). Personaje y escena son originales.

## Requisitos acordados

| Origen | Requisito | Estado |
| --- | --- | --- |
| Propuesta | Animación por rasterización con modelos predefinidos de personaje y escena | Cumplido |
| Propuesta | Pausar la animación en cualquier momento | Cumplido (Espacio) |
| Propuesta | Cámara que rota alrededor del personaje con el teclado mientras está en pausa | Cumplido (flechas, A/D/W/S, Z/X) |
| Profesor | Escena con varios objetos, al menos 5 distintos | Cumplido (14 tipos, 225 instancias de 38 modelos) |
| Profesor | Perfil de rendimiento | Cumplido (perfilador, `--benchmark`, `docs/RENDIMIENTO.md`) |
| Profesor | Considerar paralelismo | Cumplido (tiles en paralelo con `std::thread`) |
| Johnel | Bibliotecas de C++ compatibles con macOS y Windows 11 | Cumplido en diseño (C++17 estándar + SDL2); falta probar en ambos sistemas |
| Johnel | Sin riesgo de derechos de autor | Cumplido (modelos originales hechos con `tools/modelgen`; solo SDL2, licencia zlib) |
| Johnel | Programa y video limitados a 30 FPS | Cumplido (`Engine::kTargetFps`) |
| Johnel | Documentación, manual del usuario y manual del administrador | Cumplido (`docs/`) |
| Johnel | Manual del desarrollador: objetos, armado de la escena, rendimiento, luz, sombras, reflejos y por qué | Cumplido (`docs/MANUAL_DESARROLLADOR.md`) |
| Johnel | Que corra en su laptop Windows | Compila en MSVC por CI; `brinco.exe` con runtime estático se descarga de Actions |
| Johnel | Proyecto organizado y fácil de navegar | Cumplido (ver README) |
| Johnel | Objetos predefinidos (no generados al ejecutar), colocados con traslación, rotación y escala | Cumplido (58 `.obj`, `src/scene/world.cpp`, manual del desarrollador sección 3) |
| Johnel | Otro personaje y selección de personajes | Cumplido (Voltio; pantalla de selección, tecla E, `--personaje`) |
| Johnel | Slide de cómo se crearon y transformaron los objetos | Cumplido (presentación de Slides en claude.ai, slides "modelos" y "transformaciones") |
| Johnel | Imagen de Docker y docker compose, pasos en el manual del usuario | Cumplido (`Dockerfile`, `docker-compose.yml`, manual del usuario sección 7) |

## Estado actual (2026-12-10)

Versión 1.1: modelos `.obj`, dos personajes con pantalla de selección y empaque en Docker. Compila sin advertencias con GCC 13 y Clang 18 en Linux. Probados: ventana (selección en un servidor X virtual), benchmark, exportación de ambos personajes, `docker compose build`, video por Docker (630 cuadros a 30 FPS) y ventana por X11 desde el contenedor.

## Pendientes

- [ ] Compilar y ejecutar en la Mac de entrega y anotar el resultado en `docs/MANUAL_ADMINISTRADOR.md`, sección 12.
- [x] Compilar en Windows con MSVC (GitHub Actions, 2026-12-08). Falta abrir la ventana en la laptop Windows 11 de Johnel.
- [ ] Ejecutar `brinco --benchmark --runs 3` en el equipo de entrega y reemplazar las tablas de `docs/RENDIMIENTO.md` (las actuales son de un equipo de 2 núcleos).
- [ ] Exportar el video final a 30 FPS (`docker compose run --rm video`, o `--export` y ffmpeg).
- [ ] Probar la ventana de Docker en Windows (WSLg) y macOS (XQuartz).
- [ ] Redactar el informe del curso si el profesor lo pide (usar la skill latex-report-rum).
- [ ] Opcional: SIMD en el sombreador de agua; dividir mallas grandes en la etapa de geometría.

## Comandos

```bash
cmake -S . -B build && cmake --build build -j          # macOS / Linux
cmake -S . -B build; cmake --build build --config Release   # Windows
./build/brinco                 # ventana a 30 FPS
./build/brinco --benchmark     # perfil de rendimiento, escribe benchmark.csv
./build/brinco --export cuadros   # 630 BMP para el video
cmake -S . -B build-headless -DBRINCO_BUILD_WINDOW=OFF   # sin SDL, para pruebas rápidas
./build/brinco --personaje voltio     # saltar la selección
cmake --build build --target brinco_modelgen && ./build/brinco_modelgen assets/models   # regenerar los .obj
docker compose build && docker compose run --rm video    # video en salida/
```

No hay pruebas automáticas. Para verificar un cambio visual: exportar cuadros y revisarlos, o abrir la ventana.

## Mapa del código

- `assets/models/`: los 58 `.obj` (escenario, personajes/brinco, personajes/voltio, comun/sombra). Los escribe `tools/modelgen` (fuera del programa, con `primitives`).
- `src/core/`: `math.hpp` (Vec3, Mat4, Rng, aproximaciones rápidas), `thread_pool` (parallelFor dinámico), `profiler` (tiempos por etapa), `assets` (búsqueda de la carpeta de modelos).
- `src/render/`: `rasterizer` (geometría, recorte, binning, tiles, visibilidad y sombreado diferido), `shading.hpp` (cielo, superficies, agua), `mesh` y `obj_io` (lector y escritor OBJ), `particle_renderer`, `hud` (fuente 3x5 integrada), `image_io` (BMP).
- `src/anim/timeline`: trayectoria, poses, trucos, claves de cámara, eventos. Todo es función pura del tiempo.
- `src/scene/`: `model_library` (carga y comparte los .obj), `character` (Brinco y Voltio con `CharacterSpec`, IK de dos huesos), `world` (coloca el escenario con T * R * S), `particles`, `camera.hpp` (órbita), `scene` (une todo y emite partículas).
- `src/app/`: `engine` (un cuadro completo, HUD y pantalla de selección), `window_app.cpp` (único archivo con SDL2), `headless.cpp` (benchmark y exportación).
- `src/main.cpp`: opciones de línea de comandos.

## Convenciones

- C++17 estándar, sin extensiones del compilador. Nada de OpenGL ni GPU: es un rasterizador por software.
- Única dependencia externa: SDL2, y solo en `src/app/window_app.cpp`.
- Código y comentarios en inglés; documentación y textos del programa en español. Los textos que imprime el programa y el HUD van sin tildes (la fuente integrada solo tiene A-Z, 0-9 y . : - / % + =).
- Mano derecha, +Y arriba, cámara hacia -Z, matrices por columnas, caras frontales antihorarias.
- Todo debe ser determinista: semillas fijas, paso de 1/30 s. El binning conserva el orden de envío para que la imagen no dependa de la cantidad de hilos.
- Nada de modelos, texturas, audio ni personajes de terceros. Los modelos son `.obj` propios; el programa no genera geometría al ejecutarse.
- Un `.obj` nuevo va en `assets/models/` y se coloca en `world.cpp` con `place(model("nombre"), translate * rotate * scale)`.
- Documentos: sin rayas largas, prosa clara, afirmaciones técnicas con fuente verificada.
- Al añadir un `.cpp`, incluirlo en `add_library(brinco_core ...)` de `CMakeLists.txt`.

## Bitácora

### 2026-11-10

- Analizado el video de referencia: recorrido por un camino, salto desde un risco, caída larga con trucos y anillos de destellos, caída al agua y navegación.
- Decisión: rasterizador por software en CPU en lugar de OpenGL, para aplicar las técnicas del curso y para que el perfil de rendimiento y el paralelismo sean de código propio.
- Diseñado el personaje original (Brinco, un coquí con pañuelo sobre una tabla flotante) y el escenario (meseta, islotes flotantes, aros, faro, veleros, boyas, mar).
- Implementados: matemática, grupo de hilos, perfilador, primitivas, rasterizador por tiles, sombreadores, partículas, HUD, línea de tiempo, IK, cámara orbital, ventana SDL2, benchmark, exportación BMP.
- Perfil inicial: 55.8 ms por cuadro con 1 hilo, 96 % en rasterizado. Optimizaciones: tramos por fila, sombreado diferido por tile, sombreadores más baratos. Resultado: 36.3 ms con 1 hilo y 18.4 ms con 2 hilos (speedup 1.97).
- Ajustes visuales: olas en cuatro direcciones para evitar un patrón de cuadrícula, partículas más pequeñas, cámara más cercana durante la caída, profundidad de partículas corregida para que no se corten con el agua.
- Añadido el límite de 30 FPS en ventana y exportación.
- Escritos README, manual del usuario, manual del administrador, arquitectura y rendimiento.

### 2026-12-08

- Proyecto subido a GitHub: `Bunnydragon96/jumping-meme-rasterization` (privado).
- Añadido `docs/MANUAL_DESARROLLADOR.md`: objetos de la escena y del personaje, funciones `make...` y `build...`, armado de cada cuadro, luz, sombra de mancha, reflejos del agua y especulares, optimizaciones, y el porqué de cada decisión.
- Windows: runtime de MSVC estático (`/MT`, también en SDL2) para que `brinco.exe` no necesite el Visual C++ Redistributable.
- Integración continua en `.github/workflows/build.yml`: compila y prueba en Windows (MSVC 19.52), macOS y Linux, y publica `brinco.exe` como artefacto.

### 2026-12-10

- Objetos como modelos predefinidos: el código de modelado pasó a `tools/modelgen` y escribió 58 `.obj` (con color por vértice) en `assets/models/`. El programa los carga con `loadObj` y `ModelLibrary`; ya no hay primitivas en `brinco_core`.
- `world.cpp` reescrito para colocar cada copia con T * R * S. Modelos unitarios escalados (mar, columnas, mesetas lejanas, parches); el camino son 20 copias de una losa. Escena: 225 instancias, 72,037 triángulos, mismo tiempo por cuadro.
- Segundo personaje original, Voltio (robot con antena y visor emisivo), con el mismo esqueleto que Brinco (`CharacterSpec`). Pantalla de selección al abrir la ventana (flechas y Enter; E para volver) y opción `--personaje`.
- Docker: `Dockerfile` en dos etapas (Ubuntu 24.04, SDL2 del sistema, ffmpeg), `docker-compose.yml` con servicios video, benchmark, cuadros y ventana; pasos en el manual del usuario, sección 7. CI construye la imagen y crea un video.
- Presentación de Slides en claude.ai actualizada: slides de cómo se crearon los modelos, de traslación, rotación y escala, de los personajes y de Docker.
