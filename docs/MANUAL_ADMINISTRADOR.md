# Manual del administrador

Este manual está dirigido a quien instala, compila, configura, distribuye o mantiene el programa. Para el uso diario vea el [manual del usuario](MANUAL_USUARIO.md).

## 1. Requisitos

| Requisito | macOS | Windows 11 |
| --- | --- | --- |
| Sistema | macOS 11 o más reciente (Intel o Apple Silicon) | Windows 11 de 64 bits |
| Compilador de C++17 | Apple Clang (Xcode Command Line Tools) | Visual Studio 2022 con la carga "Desarrollo para el escritorio con C++" |
| CMake | 3.16 o más reciente | 3.16 o más reciente (incluido con Visual Studio 2022) |
| Internet | Solo la primera compilación, para descargar SDL2 (unos 8 MB) | Igual |
| Memoria y disco | 200 MB libres para compilar; 1 GB adicional si se exportan los cuadros | Igual |
| Procesador | Cualquier CPU de 64 bits. Se recomiendan 4 núcleos o más | Igual |

El programa no requiere tarjeta gráfica dedicada ni controladores especiales, porque todo el dibujo ocurre en la CPU.

## 2. Instalación de herramientas

### macOS

```bash
xcode-select --install        # compilador
brew install cmake            # CMake (requiere Homebrew, https://brew.sh)
```

Opcional, para crear el video: `brew install ffmpeg`.

### Windows 11

Si solo quiere ejecutar el programa, no necesita instalar herramientas. Cada vez que se sube un cambio al repositorio, GitHub Actions compila el programa en Windows con MSVC y publica el ejecutable:

1. Abra el repositorio en GitHub y entre a la pestaña **Actions**.
2. Abra la ejecución más reciente de "Compilacion multiplataforma" que tenga una marca verde.
3. En la sección **Artifacts**, descargue `brinco-windows-x64` (requiere haber iniciado sesión en GitHub).
4. Descomprima el archivo completo y ejecute `brinco.exe`. La carpeta `assets` (los modelos `.obj`) debe quedar junto a `brinco.exe`. Si Windows SmartScreen muestra "Windows protegió su PC", pulse "Más información" y luego "Ejecutar de todas formas"; aparece porque el ejecutable no está firmado.

El ejecutable incluye SDL2 y el entorno de ejecución de C++ (`/MT`), así que no requiere el Visual C++ Redistributable ni ninguna DLL. Junto a la ventana del programa se abre una consola donde aparecen los mensajes; no la cierre mientras la animación esté abierta.

Para compilarlo usted mismo:

1. Instale Visual Studio 2022 Community y marque la carga de trabajo "Desarrollo para el escritorio con C++". Esa carga incluye el compilador MSVC y CMake.
2. Abra el menú Inicio y ejecute "Developer PowerShell for VS 2022". Use esa terminal para los comandos de este manual, porque ya tiene el compilador y CMake en la ruta.

Opcional, para crear el video: `winget install Gyan.FFmpeg`.

## 3. Compilación

Desde la carpeta raíz del proyecto (donde está `CMakeLists.txt`):

### macOS

```bash
cmake -S . -B build
cmake --build build -j
```

El ejecutable queda en `build/brinco`.

### Windows 11

```powershell
cmake -S . -B build
cmake --build build --config Release
```

El ejecutable queda en `build\Release\brinco.exe`.

La primera compilación tarda varios minutos porque CMake descarga el código de SDL2 2.32.8 desde su repositorio oficial y lo compila como biblioteca estática. Las compilaciones siguientes solo recompilan los archivos modificados.

Importante: el programa debe compilarse en modo Release. Un rasterizador por software compilado en modo Debug (sin optimizaciones) es varias veces más lento y no alcanza los 30 FPS. En macOS el proyecto usa Release por defecto; en Windows hay que pasar `--config Release` como se muestra arriba.

### Opciones de compilación

| Opción de CMake | Valor por defecto | Efecto |
| --- | --- | --- |
| `-DBRINCO_BUILD_WINDOW=OFF` | ON | Compila sin ventana y sin SDL2. El ejecutable solo ofrece `--benchmark` y `--export`. Útil en servidores o cuando no hay internet |
| `-DBRINCO_FETCH_SDL=OFF` | ON | No descarga SDL2. Requiere un SDL2 ya instalado (por ejemplo `brew install sdl2` o vcpkg) |
| `-DCMAKE_BUILD_TYPE=Debug` | Release | Compila con símbolos de depuración y sin optimizar (solo para depurar) |

Si ya hay un SDL2 instalado en el sistema, CMake lo usa y no descarga nada.

## 4. Verificación de la instalación

```bash
./build/brinco --help            # debe mostrar la lista de opciones
./build/brinco --benchmark       # debe terminar con una tabla de tiempos
./build/brinco                   # debe abrir la ventana con la animación
```

En Windows sustituya `./build/brinco` por `.\build\Release\brinco.exe`. La verificación es correcta si la ventana muestra la animación y el panel indica cerca de 30 FPS.

## 5. Configuración por línea de comandos

| Opción | Valores | Por defecto | Descripción |
| --- | --- | --- | --- |
| `--width N` | 64 a 4096 | 540 | Ancho de la imagen en píxeles |
| `--height N` | 64 a 4096 | 960 | Alto de la imagen en píxeles |
| `--threads N` | 1 a 64 | todos los hilos del equipo | Hilos del rasterizador |
| `--tile N` | 8 a 512 | 64 | Lado en píxeles de cada tile (unidad de trabajo paralelo) |
| `--no-cull` | | culling activo | Desactiva el descarte de objetos fuera de la cámara |
| `--no-hud` | | HUD visible | Oculta el panel de rendimiento |
| `--paused` | | en reproducción | Inicia en pausa |
| `--benchmark` | | | Ejecuta la medición de rendimiento y termina |
| `--csv ARCHIVO` | ruta | `benchmark.csv` | Archivo de resultados del benchmark |
| `--runs N` | 1 a 20 | 1 | Repeticiones por configuración del benchmark (se reporta la mejor) |
| `--export CARPETA` | ruta | | Guarda los cuadros como BMP y termina |
| `--from S`, `--to S` | segundos | 0 y 21 | Intervalo a exportar |
| `--help` | | | Muestra la ayuda |

El límite de 30 cuadros por segundo es fijo y está definido en `src/app/engine.hpp` (`kTargetFps`). La ventana, el benchmark y la exportación usan el mismo paso de tiempo de 1/30 de segundo, de modo que el video exportado es idéntico a lo que se ve en la ventana.

El programa no usa archivos de configuración, no escribe en el registro de Windows y no guarda datos del usuario. Los únicos archivos que crea son los que se le piden: capturas (`captura_NNN.bmp`), `benchmark.csv` y la carpeta de exportación.

## 6. Códigos de salida

| Código | Significado |
| --- | --- |
| 0 | Terminó correctamente |
| 1 | Error en tiempo de ejecución (no se pudo crear la ventana o escribir un archivo) |
| 2 | Opción de línea de comandos inválida, o se pidió la ventana en un ejecutable compilado sin ella |

## 7. Medición de rendimiento

```bash
./build/brinco --benchmark --runs 3
```

El benchmark renderiza la animación completa (629 cuadros) sin límite de velocidad con 1, 2, 4... hilos hasta el máximo del equipo. Imprime el tiempo medio de cada etapa, el speedup y la eficiencia, el costo por sección de la animación y guarda todo en `benchmark.csv`. La interpretación de los resultados está en [RENDIMIENTO.md](RENDIMIENTO.md). Para medir una sola configuración use `--threads N`. Para medir el efecto del culling compare una corrida normal con otra que incluya `--no-cull`.

Recomendaciones para obtener mediciones estables: cierre otras aplicaciones, conecte la computadora portátil a la corriente y use `--runs 3` o más.

## 8. Exportación del video

```bash
./build/brinco --export cuadros
ffmpeg -framerate 30 -start_number 0 -i "cuadros/cuadro_%05d.bmp" -c:v libx264 -pix_fmt yuv420p -r 30 brinco.mp4
```

La exportación no necesita ventana y produce siempre el mismo resultado, sin importar la velocidad del equipo ni la cantidad de hilos. Los cuadros exportados nunca incluyen el panel de rendimiento.

## 9. Distribución

SDL2 se enlaza de forma estática, así que el programa no necesita DLL adicionales de SDL. Sí necesita la carpeta `assets` con los modelos `.obj`: la compilación la copia junto al ejecutable (`build/assets` o `build\Release\assets`). Entregue siempre las dos cosas juntas.

| Sistema | Qué entregar | Notas |
| --- | --- | --- |
| Windows 11 | `build\Release\brinco.exe` y `build\Release\assets` | El entorno de ejecución de C++ va enlazado de forma estática (`/MT`), así que funciona en cualquier PC con Windows 11 de 64 bits sin instalar nada |
| macOS | `build/brinco` y `build/assets` | El ejecutable funciona en la arquitectura en que se compiló (Intel o Apple Silicon). Si se copia a otra Mac, macOS puede bloquearlo por no estar firmado; se permite desde Ajustes del Sistema, Privacidad y seguridad, o con `xattr -d com.apple.quarantine brinco` |

| Cualquiera con Docker | La carpeta del proyecto | `docker compose build` crea la imagen `brinco:1.1` con el programa, los modelos y ffmpeg. Los pasos de uso están en el manual del usuario, sección 7 |

Si el programa no encuentra los modelos, los busca en este orden: opción `--assets CARPETA`, variable de entorno `BRINCO_ASSETS`, `./assets`, `assets` junto al ejecutable (o una o dos carpetas arriba), `../share/brinco/assets` (instalación con `cmake --install`) y, por último, la carpeta del código fuente donde se compiló.

Para entregar el proyecto como código fuente, comprima la carpeta sin el directorio `build`.

## 10. Mantenimiento

### Dónde cambiar cada cosa

| Qué se quiere cambiar | Archivo |
| --- | --- |
| Duración, trayectoria, trucos, poses y cámara de la animación | `src/anim/timeline.cpp` |
| Forma de un objeto o de una pieza de un personaje | `assets/models/` (creados con `tools/modelgen/modelgen.cpp`) |
| Materiales, accesorios y lista de personajes | `src/scene/character.cpp` (función `makeRoster`) |
| Ubicación, rotación y escala de los objetos del escenario | `src/scene/world.cpp` |
| Pantalla de selección de personaje | `src/app/engine.cpp` (función `drawSelection`) |
| Imagen de Docker y sus servicios | `Dockerfile`, `docker-compose.yml`, `docker/brinco-docker.sh` |
| Luz, colores del cielo y niebla | `src/scene/scene.cpp` (función `build`) |
| Efectos de partículas | `src/scene/scene.cpp` (función `emitParticles`) |
| Sombreado del agua y de las superficies | `src/render/shading.hpp` |
| Teclas | `src/app/window_app.cpp` |
| Textos del panel y de la ayuda | `src/app/engine.cpp` (función `drawOverlay`) |
| Cuadros por segundo | `src/app/engine.hpp` (`kTargetFps`) |
| Versión de SDL2 | `CMakeLists.txt` (URL en `FetchContent_Declare`) |

Después de cualquier cambio, vuelva a ejecutar `cmake --build build` (con `--config Release` en Windows).

### Añadir un archivo de código

Añada el `.cpp` nuevo a la lista de `add_library(brinco_core ...)` en `CMakeLists.txt` y vuelva a compilar.

### Compilación limpia

Borre la carpeta `build` y repita los pasos de la sección 3. Esto vuelve a descargar SDL2.

## 11. Solución de problemas

| Síntoma | Causa probable | Solución |
| --- | --- | --- |
| `cmake` no se reconoce como comando | CMake no está instalado o no está en la ruta | macOS: `brew install cmake`. Windows: use "Developer PowerShell for VS 2022" |
| Error al descargar SDL2 durante `cmake -S . -B build` | Sin conexión, proxy o cortafuegos | Instale SDL2 por separado (`brew install sdl2` o vcpkg) y configure con `-DBRINCO_FETCH_SDL=OFF`, o compile sin ventana con `-DBRINCO_BUILD_WINDOW=OFF` |
| "No se encontro SDL2" | `BRINCO_FETCH_SDL=OFF` y no hay SDL2 instalado | Instale SDL2 o quite esa opción |
| El programa corre muy lento (menos de 10 FPS) | Compilado en modo Debug | Windows: compile y ejecute la versión `Release`. macOS: borre `build` y vuelva a configurar sin `CMAKE_BUILD_TYPE=Debug` |
| "No se pudo iniciar SDL" o "No se pudo crear la ventana" | No hay pantalla disponible (sesión remota sin entorno gráfico) | Use `--benchmark` o `--export`, que no necesitan ventana |
| En Windows falta `VCRUNTIME140.dll` | Ejecutable compilado con una versión anterior del proyecto (sin `/MT`) | Borre `build` y vuelva a compilar, o descargue el ejecutable de GitHub Actions |
| Windows SmartScreen bloquea `brinco.exe` | El ejecutable no está firmado digitalmente | Pulse "Más información" y "Ejecutar de todas formas" |
| macOS indica que no puede abrir la aplicación | Ejecutable copiado de otro equipo y sin firma | Vea la sección 9 |
| "No se pudo escribir ..." al exportar | Carpeta sin permisos de escritura o disco lleno | Elija otra carpeta o libere espacio (la exportación completa ocupa cerca de 1 GB) |
| El benchmark da resultados muy variables | Otros procesos compiten por la CPU o el equipo está en ahorro de energía | Cierre aplicaciones, conecte el cargador y use `--runs 5` |

## 12. Estado de las pruebas

El repositorio incluye una integración continua (`.github/workflows/build.yml`) que, en cada cambio, compila el programa completo (con ventana y SDL2) en Windows, macOS y Linux, y ejecuta `--help`, el benchmark y una exportación de cuadros con cada personaje. También construye la imagen de Docker y crea un video con ella. En Windows además comprueba que `brinco.exe` no dependa de DLL de Visual C++ ni de SDL2. En las máquinas de integración continua no hay pantalla, así que la ventana interactiva se debe probar a mano en cada equipo. Anote aquí el resultado cuando lo haga.

| Sistema | Compilador | Fecha | Resultado |
| --- | --- | --- | --- |
| Linux (Ubuntu 24.04) | GCC 13.3, Clang 18 | 2026-11-10 | Correcto |
| Linux (Ubuntu 24.04), versión 1.1 con modelos `.obj` y dos personajes | GCC 13.3, Clang 18 | 2026-12-10 | Correcto: sin advertencias; selección de personaje probada en ventana con un servidor X virtual |
| Docker 29.9 (imagen Ubuntu 24.04) | GCC 13.3 | 2026-12-10 | Correcto: `docker compose build`, video de 630 cuadros a 30 FPS y ventana por X11 |
| Windows 11, Docker Desktop 29.6 (imagen Ubuntu 24.04) | GCC 13.3 | 2026-12-11 | Correcto: `docker compose build`, video de Brinco (630 cuadros, 30 FPS, 21.0 s) y `docker compose up` con el programa interactivo en el navegador (selección de personaje, pausa, cámara orbital, Esc). Imagen de 1.09 GB |
| Windows Server 2025 con Visual Studio 2026 (GitHub Actions, x64) | MSVC 19.52 | 2026-12-08 | Correcto: compila sin advertencias, benchmark y exportación funcionan |
| macOS 26 en Apple Silicon (GitHub Actions) | Apple Clang 21 | 2026-12-08 | Correcto: compila, benchmark y exportación funcionan |
| Ventana interactiva en la Mac de entrega | Apple Clang | | Pendiente |
| Ventana interactiva en la laptop Windows 11 | MSVC o ejecutable de Actions | | Pendiente |
