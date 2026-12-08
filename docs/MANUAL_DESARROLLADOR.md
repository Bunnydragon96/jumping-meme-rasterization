# Manual del desarrollador

Este manual explica cómo está hecha la escena de Brinco y por qué se tomaron las decisiones técnicas: qué objetos se crearon, cómo se arma la escena en el programa, qué se hizo para que el programa sea rápido y cómo funcionan la luz, las sombras y los reflejos. Complementa a `ARQUITECTURA.md` (la tubería de rasterización paso a paso) y a `RENDIMIENTO.md` (las mediciones). Para compilar e instalar, vea `MANUAL_ADMINISTRADOR.md`.

## 1. Idea general

Todo lo que aparece en pantalla se genera con código al iniciar el programa. No hay archivos de modelos, texturas ni imágenes. Cada objeto se construye juntando primitivas geométricas (cajas, esferas, cilindros, toros, rejillas) en una malla, y la escena se arma colocando copias de esas mallas con una matriz de modelo distinta.

Se eligió así por tres razones:

1. **Derechos de autor.** Al no usar modelos de terceros, el personaje y el escenario son originales y no hay licencias que cumplir.
2. **Control.** Cada objeto está pensado para el rasterizador: con pocos triángulos, colores por vértice en lugar de texturas y una esfera envolvente para descartarlo rápido.
3. **Determinismo.** Las formas irregulares (rocas, islotes, palmas) usan un generador pseudoaleatorio con semilla fija (`Rng` en `src/core/math.hpp`). La escena es idéntica en cada ejecución, lo que permite comparar mediciones de rendimiento y exportar siempre el mismo video.

## 2. Bloques de construcción

### 2.1 La malla (`src/render/mesh.hpp`)

Una `Mesh` guarda una lista de vértices (posición, normal y color) y una lista de índices de triángulos. Tiene tres operaciones clave:

- `append(otra, matriz)`: copia otra malla transformada por una matriz. Así se "hornean" varias piezas en una sola malla. Un objeto compuesto de 20 piezas cuesta un solo comando de dibujo y una sola prueba de descarte.
- `addFlatTriangle` y `addFlatQuad`: añaden caras planas sueltas (hojas de palma, banderines, velas).
- `computeBounds()`: calcula la esfera envolvente que usa el descarte por frustum.

### 2.2 Primitivas (`src/render/primitives.cpp`)

| Función | Qué genera | Dónde se usa |
| --- | --- | --- |
| `box` | Caja con caras planas | Camino de piedra, rampa, arco, ruinas, puerta del faro |
| `sphere` | Esfera UV con sombreado suave | Ojos, dedos, flores, adornos de los aros, linterna de la boya |
| `ellipsoid` | Esfera escalada por eje con normales correctas | Cuerpo y cabeza de Brinco, tabla, arbustos, nubes, parches de pasto |
| `cylinder` | Cilindro o cono truncado | Tronco de palma, faro, boyas, propulsores, mástil, brazos y piernas |
| `torus` | Toro (dona) | Aros dorados, pañuelo del personaje |
| `grid` | Rejilla plana | El mar |
| `disc` | Disco con degradado del centro al borde | Sombra del personaje |
| `rock` | Esfera deformada al azar con caras planas | Rocas |
| `loft` | Anillos elípticos apilados con irregularidad | Mesetas, islotes, columnas de roca, isla del faro, casco de los veleros |
| `flatShaded` | Copia de una malla con normal por cara | Rocas (aspecto facetado) |

La normal de un elipsoide no es simplemente la posición escalada: se divide cada componente entre el radio de ese eje, que es la regla para transformar normales con escala no uniforme. Sin eso, la iluminación de los cuerpos alargados se vería incorrecta.

## 3. Los objetos de la animación

### 3.1 El personaje: Brinco (`src/scene/character.cpp`)

Brinco es un coquí verde con pañuelo rojo sobre una tabla flotante. Es un diseño original. Se compone de 11 mallas que se crean una sola vez en el constructor de `Character`:

| Malla | Piezas | Material |
| --- | --- | --- |
| `board_` | Elipsoide morado, franja y aleta doradas, dos propulsores metálicos | Brillo especular moderado |
| `boardGlow_` | Dos discos cian en la salida de los propulsores | Emisivo (no recibe luz) |
| `torso_` | Elipsoides del cuerpo y la panza, tres manchas, pañuelo (toro y nudo) | Piel (difuso) |
| `head_` | Cabeza, mandíbula, boca, párpados, mejillas | Piel |
| `eyes_` | Globos blancos, pupilas y un punto de brillo | Muy brillante (especular fuerte) |
| `segment_` | Cilindro unitario reutilizado para cada hueso | Piel |
| `joint_` | Esfera unitaria para hombros, codos, caderas y rodillas | Piel |
| `hand_`, `foot_` | Palma y tres dedos con almohadillas naranjas | Piel |
| `scarfTail_` | Puntas del pañuelo que ondean | Piel |
| `shadow_` | Disco con degradado | Sombra (calcomanía) |

En cada cuadro `Character::emit` genera unos 27 comandos de dibujo. Los brazos y las piernas no tienen mallas propias: se dibujan con `segment_` y `joint_` estirados y orientados entre dos puntos (`segmentMatrix`). Las posiciones de codos y rodillas salen de la cinemática inversa de dos huesos (`emitLimb`, ley de los cosenos), de modo que los pies se quedan pegados a la tabla aunque el cuerpo se agache o gire. Las puntas del pañuelo se mueven con senos de distinta frecuencia como movimiento secundario.

### 3.2 El escenario (`src/scene/world.cpp`)

El escenario tiene 178 instancias. Las funciones `make...` construyen las mallas de cada tipo de objeto:

| Función | Objeto | Cómo se construye |
| --- | --- | --- |
| `makeMesa` | Meseta de lanzamiento y mesetas lejanas | `loft` de 8 anillos: cima ancha, cintura estrecha, franjas de color tipo estratos |
| `makeIslet` | Islote flotante | `loft` que termina en punta hacia abajo, con cima de pasto |
| `makePalm` | Palmera (3 variantes) | 7 cilindros inclinados para el tronco, cocos, 9 hojas en V que caen con una parábola |
| `makeBush` | Arbusto con flores (3 variantes) | 4 elipsoides verdes y 5 esferas de colores |
| `makeRuin` | Ruina de piedra (3 variantes) | 2 o 3 bloques rotados apilados y musgo encima |
| `rock` | Roca (4 variantes) | Esfera deformada con caras planas |
| `makeHoop` | Aro dorado | Toro con 8 esferas turquesa |
| `makeCloud` | Nube (3 variantes) | 6 elipsoides blancos |
| `makeBuoy` | Boya | Cilindros rojos y blancos con una luz amarilla |
| (en `buildMesa`) | Camino, rampa, arco, banderines, parches de pasto | Cajas y triángulos horneados en pocas mallas |
| (en `buildLandmarks`) | Columnas de roca, faro, linterna, veleros | `loft`, cilindros y triángulos |
| `grid` (en `buildSea`) | El mar | Rejilla de 1,600 m por lado con 40 por 40 celdas |

Cantidad de instancias por grupo:

| Grupo (función) | Contenido | Instancias |
| --- | --- | --- |
| `buildSea` | Mar | 1 |
| `buildMesa` | Meseta, camino y rampa, arco, banderines, pasto, 12 palmas, 12 arbustos, 12 rocas, 4 ruinas | 45 |
| `buildSkyIslands` | 9 islotes flotantes con palmas, arbustos, rocas y ruinas | 45 |
| `buildHoops` | 3 aros, uno por sección de trucos | 3 |
| `buildLandmarks` | 8 columnas de roca con arbusto, 5 mesetas lejanas con palmas, faro (isla, torre, linterna, palma), 4 veleros (casco y velas), 14 boyas | 62 |
| `buildClouds` | 6 nubes cercanas y 16 lejanas | 22 |
| Total | | 178 |

Las variantes ("3 palmas", "4 rocas") se generan con semillas distintas y se reutilizan muchas veces. Las 12 palmas de la meseta usan solo 3 mallas, cada una con otra rotación y escala. Esto ahorra memoria y tiempo de inicio.

## 4. Cómo se arma la escena en el programa

Hay dos momentos: la construcción, que ocurre una vez, y el armado de cada cuadro.

### 4.1 Construcción (una vez, al iniciar)

`Scene::Scene()` crea un `World` y un `Character`.

El constructor `World::World()` hace lo siguiente, en orden:

1. Genera las mallas compartidas: 3 palmas, 3 arbustos, 4 rocas y 3 ruinas (`store(make...)`).
2. Llama a `buildSea`, `buildMesa`, `buildSkyIslands`, `buildHoops`, `buildLandmarks` y `buildClouds`.

Cada función `build...` usa dos ayudantes:

- `store(malla)` guarda la malla en `meshes_` (con `unique_ptr`, para que su dirección no cambie) y devuelve un puntero.
- `place(malla, matriz, material)` crea una `Instance` con la malla, su matriz base y su material. La instancia puede tener además `floatAmount` (sube y baja, como los islotes, boyas y veleros) y `swayAmount` (se mece, como las palmas, banderines y velas).

Las posiciones importantes no están puestas a mano al azar. Los aros se colocan en la trayectoria del personaje (`timeline::pathPosition`) en los instantes de `timeline::hoopTimes()` y se orientan según la dirección del movimiento. Los islotes se colocan lejos del eje de caída para que nunca tapen al personaje.

### 4.2 Armado de cada cuadro

`Scene::build` se llama una vez por cuadro y produce dos cosas: la lista de comandos de dibujo (`DrawCmd`) y las constantes del cuadro (`FrameUniforms`).

1. `World::emit(cmds, t)` recorre las 178 instancias y calcula su matriz final aplicando el balanceo y la flotación del instante `t`. Agrega un comando por instancia.
2. `Character::emit(cmds, rider, t)` agrega los comandos del personaje según el estado que devuelve la línea de tiempo (`timeline::evaluate`).
3. Se fija la iluminación del cuadro: dirección y color del sol, ambiente del cielo y del suelo, colores del cielo y densidad de la niebla.
4. Se calcula la cámara: la línea de tiempo da el encuadre del "director" y `CameraRig::apply` le suma el giro y zoom del usuario (la cámara orbital en pausa).

Después, `Engine::tick` (en `src/app/engine.cpp`) entrega esa lista al rasterizador, dibuja las partículas y el HUD.

Como todo depende solo del tiempo `t`, pausar es simplemente dejar de avanzar `t`. La escena se sigue dibujando cada cuadro, por eso la cámara puede girar alrededor del personaje congelado.

### 4.3 Cómo añadir un objeto nuevo

1. Escriba una función `makeAlgo(semilla)` en `world.cpp` que devuelva una `Mesh` construida con primitivas y `append`. Termine con `m.computeBounds()`.
2. En la función `build...` que corresponda, guárdela con `store` y colóquela con `place`.
3. Si debe moverse, asigne `floatAmount` o `swayAmount` a la instancia que devuelve `place`.
4. Si tiene caras que se ven por ambos lados (hojas, velas), use el material `foliage_`, que desactiva el descarte de caras traseras.

## 5. Luz

### 5.1 Modelo de iluminación

La escena tiene una sola fuente de luz directa, el sol, y una luz ambiental. Los valores se fijan en `Scene::build`:

| Parámetro | Valor | Efecto |
| --- | --- | --- |
| `sunDir` | (0.42, 0.78, 0.46) normalizado | Sol de la tarde, alto y detrás de la cámara en casi toda la animación |
| `sunColor` | (0.86, 0.81, 0.70) | Luz cálida, ligeramente amarilla |
| `skyAmbient` | (0.42, 0.48, 0.56) | Luz azulada que llega desde arriba |
| `groundAmbient` | (0.25, 0.24, 0.21) | Luz cálida y tenue que rebota del suelo |
| `skyZenith`, `skyHorizon` | Azul intenso y celeste claro | Degradado del cielo; el horizonte también es el color de la niebla |
| `fogDensity` | 0.0035 | Bruma que aumenta con la distancia |

El sombreador `shadeLit` (en `src/render/shading.hpp`) calcula el color de cada píxel así:

1. **Ambiente hemisférico.** Mezcla `groundAmbient` y `skyAmbient` según hacia dónde apunta la normal: una cara que mira hacia arriba recibe el azul del cielo y una que mira hacia abajo recibe el tono del suelo.
2. **Difusa de Lambert.** Suma `sunColor * max(n · l, 0)`: las caras que miran al sol se iluminan más.
3. **Especular de Blinn-Phong** (solo materiales con `specular > 0`). Suma un brillo `(n · h)^brillo` donde `h` es el vector medio entre la vista y el sol (Blinn, 1977).
4. **Emisión.** Los materiales con `emissive` mezclan su color propio sin iluminar (propulsores, linterna del faro, nubes).
5. **Niebla.** Mezcla el resultado con el color del horizonte según la distancia.

### 5.2 Por qué se escogió

- **Un sol direccional** es la luz natural de una escena de playa al aire libre y es la más barata: la dirección es la misma para todos los píxeles, así que no hay que calcular un vector de luz por píxel ni atenuación.
- **El ambiente hemisférico** reemplaza a la iluminación global (la luz que rebota entre objetos) con una sola mezcla por píxel. Sin él, las caras en sombra quedarían negras y la escena se vería plana; con un ambiente constante se verían grises. Con dos colores, las partes de abajo del personaje y de los islotes toman un tono cálido de rebote y las de arriba un tono frío de cielo, como en la luz real del exterior.
- **Blinn-Phong en lugar de Phong** porque el vector medio se calcula una vez por píxel y da reflejos más estables en ángulos rasantes. Solo los materiales que lo necesitan (ojos, tabla, aros) pagan su costo, que incluye una potencia.
- **La niebla** da sensación de altura y profundidad durante la caída de 10 segundos y además esconde el borde del mar y el punto donde termina el escenario. Su fórmula usa una aproximación racional de `1 - e^(-x)` que evita la función exponencial.

## 6. Sombras

### 6.1 Cómo funcionan

El personaje proyecta una **sombra de mancha** (en inglés, *blob shadow*): un disco oscuro sobre la superficie que está debajo, sea la meseta o el mar.

- `Character::emit` coloca el disco `shadow_` en la posición horizontal del personaje, a la altura del suelo (`rider.groundY`), alargado en la dirección de la tabla.
- Cuanto más alto está el personaje, más grande y más tenue es la mancha. Por encima de 14 m desaparece.
- El material es de tipo `ShadeKind::Shadow`. El rasterizador no lo sombrea como una superficie: en una tercera pasada por tile (después del sombreado normal) multiplica el color que ya está en la imagen por un factor de oscurecimiento. El disco tiene un degradado, así que el borde de la sombra es suave.
- La prueba de profundidad evita que la sombra se dibuje encima de algo que está más cerca de la cámara.

Los demás objetos no proyectan sombras entre sí. Su volumen se percibe por el sombreado de Lambert: las caras opuestas al sol son más oscuras.

### 6.2 Por qué se escogió

La alternativa estándar es el **mapa de sombras** (Williams, 1978): dibujar la escena desde el sol en un búfer de profundidad y, al sombrear cada píxel, comprobar si está oculto del sol. Se descartó por estas razones:

1. **Costo.** El perfil (`RENDIMIENTO.md`) muestra que el programa está limitado por los píxeles: el 93 % del tiempo se va en rasterizar y sombrear. Un mapa de sombras añade un segundo rasterizado completo de la escena y una consulta al mapa por píxel. En una CPU eso pondría en riesgo los 30 FPS.
2. **Escala de la escena.** El escenario mide cientos de metros y el personaje menos de dos. Un solo mapa de sombras que cubra todo tendría muy poca resolución sobre el personaje, que es justo donde la sombra importa. Resolverlo requiere varios mapas en cascada, que multiplican el costo.
3. **Función visual.** En una animación de saltos, la sombra sirve sobre todo para que el espectador sepa dónde está el personaje respecto del suelo y a qué altura va. La mancha que crece y se desvanece con la altura comunica exactamente eso con un solo disco de 20 triángulos.
4. **Estilo.** El estilo caricaturesco y colorido de la animación se apoya en sombras suaves; las sombras duras de un mapa de sombras no lo mejorarían.

## 7. Reflejos

Hay tres tipos de reflejo, todos calculados en el sombreador del píxel:

### 7.1 Reflejo especular en objetos

Los ojos de Brinco (`glossy_`: intensidad 0.9, exponente 70), la tabla (0.35, exponente 40) y los aros dorados (0.6, exponente 30) muestran un punto de brillo del sol con Blinn-Phong. El exponente controla el tamaño: alto en los ojos para un brillo pequeño y húmedo, bajo en los aros para un brillo amplio y metálico. El punto blanco fijo dentro de cada ojo es geometría, no luz: garantiza que los ojos tengan vida desde cualquier ángulo.

### 7.2 Reflejo del cielo en el mar

El sombreador `shadeWater` trabaja sobre una rejilla plana. Las olas no mueven vértices: existen solo en la normal, que se calcula con las derivadas de cuatro ondas sinusoidales que viajan en direcciones distintas (así no se forma un patrón de cuadrícula). Con esa normal:

1. Se calcula la dirección de la vista reflejada `r = 2 (n · v) n - v`.
2. Se busca el color del cielo en esa dirección (el mismo degradado del cielo).
3. Se mezcla el color del agua con ese reflejo según un **término de Fresnel** aproximado, `(1 - n · v)^3`, en la línea de la aproximación de Schlick (Schlick, 1994). Mirando el agua de frente se ve su color turquesa; mirándola de lado, cerca del horizonte, se ve casi solo el cielo reflejado, como en el mar real.
4. Se añade el **destello del sol**, `(n · h)^128`, que produce los puntos brillantes que titilan sobre las olas.

Las ondas más finas se apagan con la distancia para que el mar lejano no parpadee.

### 7.3 Por qué se escogió

- **Reflejo del cielo y no de los objetos.** Reflejar el faro, los veleros o el personaje en el agua exige volver a dibujar la escena reflejada (reflejo planar) o trazar rayos. Ambos duplican o superan el costo del cuadro. El cielo, en cambio, es una función matemática que se evalúa en una línea, y en el mar abierto ocupa casi todo lo que el agua refleja.
- **Fresnel** es lo que hace que el agua se vea como agua y no como plástico azul, y cuesta una resta y dos multiplicaciones.
- **Olas solo en la normal** dan el aspecto de agua en movimiento sin subdividir la malla: el mar sigue siendo una rejilla de 3,200 triángulos.
- **Especular solo donde hace falta.** Los materiales sin brillo saltan todo el cálculo especular, y el destello del agua solo se calcula en los píxeles donde es visible.

## 8. Qué se hizo para mejorar el rendimiento

El presupuesto es de 33.3 ms por cuadro (30 FPS) en una CPU sin GPU. Las mediciones están en `RENDIMIENTO.md`; aquí se resume qué se hizo y por qué.

| Técnica | Dónde | Qué ahorra | Por qué se escogió |
| --- | --- | --- | --- |
| Descarte por frustum con esferas envolventes | `Rasterizer::processCommand` | De 80,598 triángulos posibles, solo 19,388 llegan a transformarse | Probar una esfera contra 6 planos es mucho más barato que transformar los vértices de un objeto invisible |
| Descarte de caras traseras | `emitTriangle` | Junto con el recorte, de 19,388 triángulos transformados solo 7,751 se rasterizan | Las caras que no miran a la cámara nunca se ven en objetos cerrados |
| Banda de guarda en el recorte | Etapa de geometría | Casi no se recortan triángulos que solo sobresalen un poco de la pantalla | Recortar es caro; la aritmética entera de 64 bits soporta coordenadas grandes |
| Tiles de 64 x 64 en paralelo | `Rasterizer`, `ThreadPool` | Speedup de 1.97 con 2 hilos y 3.5 con 4 | Cada tile es una región exclusiva: no hacen falta candados, y 64 x 64 cabe en la caché |
| Reparto dinámico con contador atómico | `parallelFor` | Los hilos no se quedan esperando cuando unos tiles cuestan más | Los tiles de agua cuestan más que los de cielo |
| Tramos por fila | `walkTriangle` | Evita probar píxeles vacíos de la caja de triángulos largos | Las funciones de arista son lineales, así que el tramo cubierto sale con 3 divisiones por fila |
| Sombreado diferido por tile | `rasterTile` | Cada píxel se sombrea una sola vez | Antes, un píxel tapado por varios objetos se sombreaba varias veces |
| Sombreadores más baratos | `shading.hpp`, `math.hpp` | El píxel de cielo bajó de 39 ns a 15 ns | Raíz inversa aproximada, seno sin `floor`, potencias altas solo donde se ven |
| Mallas horneadas y compartidas | `World`, `Mesh::append` | Menos comandos de dibujo y menos memoria | Un objeto de muchas piezas cuesta una sola prueba de descarte |
| Sombra de mancha y reflejo del cielo | Secciones 6 y 7 | Evitan una o dos pasadas extra de toda la escena | El programa está limitado por píxeles |
| `std::thread` en lugar de OpenMP | `src/core/thread_pool.cpp` | No aplica | Funciona igual en macOS (cuyo compilador no trae OpenMP) y en Windows |
| Compilación en Release | `CMakeLists.txt` | Varias veces más rápido que Debug | Un rasterizador por software depende de las optimizaciones del compilador |

El resultado: la versión final pasó de 55.8 ms a 36.3 ms por cuadro con un hilo, y con varios hilos queda muy por debajo del presupuesto (7 ms con 4 hilos en el equipo de prueba de la nube). Además, el binning se mantiene secuencial para que la imagen sea idéntica con cualquier cantidad de hilos.

## 9. Archivos clave para modificar

| Quiero cambiar... | Archivo | Función o constante |
| --- | --- | --- |
| La forma de un objeto del escenario | `src/scene/world.cpp` | `make...` |
| Dónde aparecen los objetos | `src/scene/world.cpp` | `build...` |
| El personaje | `src/scene/character.cpp` | `Character::Character` |
| La luz, el cielo o la niebla | `src/scene/scene.cpp` | `Scene::build` |
| El sombreado, el agua o los reflejos | `src/render/shading.hpp` | `shadeLit`, `shadeWater`, `skyColor` |
| La sombra del personaje | `src/scene/character.cpp` | Final de `Character::emit` |
| Los movimientos y la cámara del director | `src/anim/timeline.cpp` | `evaluate`, `camera` |
| La cámara orbital del usuario | `src/scene/camera.hpp` | `CameraRig` |
| Los FPS | `src/app/engine.hpp` | `Engine::kTargetFps` |

## Referencias

Blinn, J. F. (1977). Models of light reflection for computer synthesized pictures. Proceedings of SIGGRAPH 77, 192-198. https://doi.org/10.1145/563858.563893

Schlick, C. (1994). An inexpensive BRDF model for physically-based rendering. Computer Graphics Forum, 13(3), 233-246. https://doi.org/10.1111/1467-8659.1330233

Williams, L. (1978). Casting curved shadows on curved surfaces. ACM SIGGRAPH Computer Graphics, 12(3), 270-274. https://doi.org/10.1145/965139.807402
