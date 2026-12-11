# Arquitectura y técnicas

Este documento describe cómo está construido el programa: sus módulos, el recorrido de un cuadro por la tubería de rasterización y las técnicas de gráficas que se implementan.

## 1. Visión general

El programa se divide en cinco módulos con dependencias en una sola dirección. Cada módulo es una carpeta dentro de `src/`.

| Módulo | Responsabilidad | Archivos principales |
| --- | --- | --- |
| `core` | Vectores y matrices, grupo de hilos, perfilador | `math.hpp`, `thread_pool.*`, `profiler.*` |
| `render` | Mallas, lector OBJ, rasterizador, sombreado, partículas, HUD, imágenes BMP | `rasterizer.*`, `shading.hpp`, `obj_io.*`, `mesh.*`, `particle_renderer.*`, `hud.*`, `image_io.*` |
| `anim` | Coreografía en función del tiempo | `timeline.*` |
| `scene` | Personaje, escenario, simulación de partículas, cámara | `character.*`, `world.*`, `particles.*`, `camera.hpp`, `scene.*` |
| `app` | Motor que une todo, ventana, benchmark, exportación | `engine.*`, `window_app.cpp`, `headless.cpp` |

`core` no depende de ningún otro módulo; `render` usa `core`; `anim` y `scene` usan `render`; `app` usa todos. Solo `window_app.cpp` incluye SDL2, de modo que el resto del programa se puede compilar y probar sin ventana.

## 2. Recorrido de un cuadro

`Engine::tick` (en `src/app/engine.cpp`) ejecuta estas etapas en orden. Los nombres coinciden con los del panel de rendimiento.

| Etapa | Qué ocurre | Paralela |
| --- | --- | --- |
| Actualización | Avanza el tiempo, evalúa la línea de tiempo y simula las partículas | No |
| Lista de dibujo | Calcula las matrices de cada objeto, resuelve la cinemática inversa del personaje y arma la lista de comandos de dibujo | No |
| Geometría | Descarte por frustum, transformación de vértices, recorte, división de perspectiva, descarte de caras traseras y preparación de triángulos | Sí, por objeto |
| Binning | Reparte los triángulos entre los tiles de pantalla que tocan | No |
| Rasterizado | Visibilidad, sombreado y sombras de cada tile | Sí, por tile |
| Partículas | Dibuja las partículas como discos orientados a la cámara | Sí, por franjas |
| HUD y efectos | Fundido del bucle y panel de rendimiento | No |
| Presentación | Copia la imagen a la ventana con SDL2 | No |

## 3. La tubería de rasterización

### 3.1 Convenciones

El mundo usa un sistema de mano derecha con +Y hacia arriba y la cámara mirando hacia -Z. Las matrices son de 4x4 en orden de columnas y multiplican vectores columna. La proyección de perspectiva produce coordenadas de recorte con z entre -w y w. En pantalla, el origen está arriba a la izquierda. Las caras frontales se definen en sentido antihorario.

### 3.2 Etapa de geometría

Cada comando de dibujo contiene una malla, una matriz de modelo y un material. Para cada comando, `Rasterizer::processCommand` hace lo siguiente.

Primero comprueba la esfera envolvente de la malla contra los seis planos del frustum, que se extraen de la matriz de vista y proyección. Si la esfera queda completamente fuera de algún plano, el objeto se descarta sin transformar ningún vértice.

Luego transforma cada vértice: calcula su posición en el mundo, su posición en coordenadas de recorte y su normal en el mundo. La normal se transforma con la matriz de cofactores de la matriz de modelo, que equivale a la inversa transpuesta y conserva la perpendicularidad cuando la escala no es uniforme.

Después ensambla los triángulos. Un triángulo cuyos tres vértices están fuera de un mismo plano del frustum se descarta. Los triángulos que cruzan el plano cercano o lejano, o que se salen de una banda de guarda de seis veces el tamaño de la pantalla, se recortan con el algoritmo de Sutherland y Hodgman en coordenadas homogéneas, que recorta el polígono contra un plano a la vez e interpola todos los atributos en cada vértice nuevo (Sutherland y Hodgman, 1974). La banda de guarda evita recortar la mayoría de los triángulos que solo sobresalen un poco de la pantalla.

Por último, `emitTriangle` hace la división de perspectiva, convierte a coordenadas de pantalla en punto fijo con 4 bits de subpíxel, calcula el área con signo para descartar las caras traseras y guarda el triángulo listo para rasterizar. Los atributos (normal, color y posición en el mundo) se guardan divididos por w, junto con 1/w, para poder interpolarlos después con corrección de perspectiva.

### 3.3 Binning por tiles

La pantalla se divide en tiles de 64 por 64 píxeles (135 tiles en la resolución por defecto). Cada triángulo se anota en la lista de todos los tiles que toca su caja envolvente. El binning es secuencial y conserva el orden de envío, por lo que el resultado es determinista sin importar la cantidad de hilos.

### 3.4 Rasterizado de un tile

Cada tile pertenece a un solo hilo durante el cuadro, así que los hilos nunca escriben en el mismo píxel y no hacen falta candados. `Rasterizer::rasterTile` ejecuta tres pasadas.

La primera pasada resuelve la visibilidad. Cada triángulo se recorre con funciones de arista, que son funciones lineales que valen cero sobre una arista, son positivas de un lado y negativas del otro; un píxel está dentro del triángulo cuando las tres son no negativas (Pineda, 1988). Las funciones se evalúan en aritmética entera de 64 bits sobre las coordenadas de punto fijo, lo que hace exacta la prueba de cobertura. La regla de relleno superior e izquierda decide a cuál de dos triángulos vecinos pertenece un píxel que cae justo sobre la arista compartida, de forma que no quedan huecos ni píxeles dibujados dos veces. En lugar de probar todos los píxeles de la caja envolvente, cada fila calcula con tres divisiones el tramo exacto de píxeles cubiertos. Para cada píxel cubierto se interpola la profundidad y se compara con el z-buffer. Si el píxel gana, se guardan el triángulo y sus coordenadas baricéntricas en un búfer de visibilidad local del tile, sin sombrear todavía.

La segunda pasada sombrea. Cada píxel del tile se sombrea exactamente una vez con el triángulo que ganó la prueba de profundidad. Los atributos se interpolan con corrección de perspectiva: se interpola linealmente el atributo dividido por w y también 1/w, y el cociente da el valor correcto. Los píxeles que ningún triángulo cubrió se rellenan con el cielo.

La tercera pasada dibuja las calcomanías de sombra: un disco bajo el personaje que oscurece la imagen ya sombreada.

### 3.5 Sombreado

Los sombreadores están en `src/render/shading.hpp` y se ejecutan una vez por píxel.

El sombreador de superficies (`shadeLit`) combina una luz ambiental hemisférica, que mezcla un color de cielo y uno de suelo según la componente vertical de la normal, con iluminación difusa de Lambert para el sol. Los materiales brillantes, como los ojos del personaje y la tabla, añaden un reflejo especular de Blinn-Phong. Los materiales emisivos, como las luces de los propulsores y la linterna del faro, ignoran parcialmente la iluminación.

El sombreador de agua (`shadeWater`) trabaja sobre una malla plana. Las olas existen solo en la normal, que se obtiene de las derivadas analíticas de cuatro ondas sinusoidales que viajan en direcciones distintas. El color mezcla el tono del agua con el reflejo del cielo según un término de Fresnel aproximado y añade destellos del sol.

Ambos sombreadores aplican niebla exponencial por distancia hacia el color del horizonte, lo que produce la bruma atmosférica que da sensación de altura durante la caída. El cielo (`skyColor`) es un degradado vertical con un halo y un disco para el sol.

### 3.6 Partículas

Las partículas (estela de los propulsores, polvo, destellos de los trucos, salpicadura y espuma) se simulan en la CPU en `src/scene/particles.cpp` y se dibujan en `src/render/particle_renderer.cpp` como discos orientados a la cámara, con prueba de profundidad contra el z-buffer y mezcla alfa o aditiva. La pantalla se divide en franjas horizontales que se procesan en paralelo; cada franja recorre las partículas en el mismo orden, así que la imagen no depende de la cantidad de hilos.

## 4. Modelos

Los modelos son archivos Wavefront OBJ en `assets/models/`, con color por vértice (`v x y z r g b`) y normales. `src/render/obj_io.cpp` los lee y `src/scene/model_library.cpp` guarda cada uno una sola vez; el programa no genera geometría al ejecutarse. Los archivos se crearon con la herramienta `tools/modelgen` (fuera del programa), que une formas básicas transformadas (cajas, esferas, elipsoides, cilindros, toros, rejillas, discos, rocas y `loft`) en una malla por modelo. Los objetos que se repiten, como palmas, arbustos, rocas, losas y boyas, comparten un modelo y cada copia cambia solo su matriz de modelo T * R * S. Las posiciones aleatorias usan semillas fijas, así que la escena es idéntica en cada ejecución. El detalle de cada transformación está en el manual del desarrollador, sección 3.

## 5. Personaje y animación

### 5.1 Línea de tiempo

`src/anim/timeline.cpp` define toda la coreografía como funciones puras del tiempo: dado un instante t, devuelve la posición y orientación de la tabla, la pose del cuerpo y el encuadre de la cámara. Por eso pausar, avanzar cuadro por cuadro o exportar producen siempre el mismo resultado.

| Intervalo (s) | Sección |
| --- | --- |
| 0 a 4 | Recorrido sobre la meseta hasta la rampa |
| 4 a 14 | Caída con cinco trucos (voltereta atrás, giro plano, tonel, giro doble, voltereta al frente) a través de tres aros |
| 14 | Caída al mar con salpicadura |
| 14 a 21 | Navegación sobre el agua hacia el faro |

La trayectoria se define con fórmulas por tramos y la velocidad se obtiene por diferencias finitas. Los trucos son rotaciones de múltiplos de 360 grados con aceleración y frenado suaves. Las poses se interpolan entre cuadros clave y la cámara sigue una curva de Hermite cúbica entre sus claves. Un fundido a blanco oculta el punto donde la animación se repite.

### 5.2 Cinemática inversa

Una pose no guarda ángulos de articulaciones. Guarda dónde está el torso respecto de la tabla y a dónde deben llegar las manos y los pies. Brazos y piernas se resuelven en cada cuadro con cinemática inversa analítica de dos huesos: el hombro (o la cadera), el codo (o la rodilla) y la mano (o el pie) forman un triángulo de lados conocidos, y la posición de la articulación intermedia sale de la ley de los cosenos. Un vector de referencia decide hacia qué lado se dobla. Gracias a esto los pies permanecen sobre la tabla mientras el cuerpo se agacha o se inclina, y una mano puede sujetar la tabla durante un truco. La implementación está en `Character::emitLimb`.

### 5.3 Cámara

`src/scene/camera.hpp` implementa una cámara orbital definida por azimut, elevación y distancia alrededor del personaje. La línea de tiempo dicta esos valores durante la reproducción. En pausa, el teclado suma un desplazamiento del usuario; al continuar, ese desplazamiento decae exponencialmente hasta cero y la cámara regresa a su recorrido.

## 6. Control de tiempo a 30 FPS

El programa usa un paso de tiempo de 1/30 de segundo (`Engine::kFrameTime`). En la ventana, un limitador mide el tiempo de cada cuadro, duerme el tiempo sobrante y afina el último milisegundo con una espera activa. Si el equipo no alcanza 30 cuadros por segundo, la animación avanza según el tiempo real para conservar su duración. La exportación y el benchmark avanzan exactamente 1/30 de segundo por cuadro.

## 7. Decisiones de diseño

Se eligió un rasterizador por software en lugar de OpenGL porque el objetivo del curso es aplicar las técnicas de rasterización, y porque así el perfil de rendimiento y el paralelismo dependen por completo de código propio. Se eligió `std::thread` en lugar de OpenMP porque el compilador de Apple no incluye OpenMP y la biblioteca estándar funciona igual en macOS y Windows. Se eligió SDL2 para la ventana porque es de código abierto, se compila desde su código fuente con CMake en ambos sistemas y permite enlazarla de forma estática. El formato BMP para capturas y exportación evita depender de una biblioteca de compresión de imágenes.

## Referencias

Pineda, J. (1988). A parallel algorithm for polygon rasterization. ACM SIGGRAPH Computer Graphics, 22(4), 17-20. https://doi.org/10.1145/378456.378457

Sutherland, I. E., y Hodgman, G. W. (1974). Reentrant polygon clipping. Communications of the ACM, 17(1), 32-42. https://doi.org/10.1145/360767.360802
