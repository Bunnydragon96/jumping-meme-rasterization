# Manual del desarrollador

Este manual explica cómo está hecha la escena de Brinco y por qué se tomaron las decisiones técnicas: qué modelos se crearon, cómo se transformaron con traslación, rotación y escala, cómo se arma la escena en el programa, qué se hizo para que el programa sea rápido y cómo funcionan la luz, las sombras y los reflejos. Complementa a `ARQUITECTURA.md` (la tubería de rasterización paso a paso) y a `RENDIMIENTO.md` (las mediciones). Para compilar e instalar, vea `MANUAL_ADMINISTRADOR.md`.

## 1. Idea general

Cada objeto de la animación es un **modelo predefinido**: un archivo `.obj` (formato Wavefront, texto plano) guardado en `assets/models/`. Hay 58 modelos: 38 del escenario y 10 piezas por cada uno de los dos personajes. El programa no construye geometría al ejecutarse. Al iniciar, lee los archivos `.obj` y después arma la escena colocando copias de esos modelos, cada una con su propia **matriz de modelo** hecha de traslación, rotación y escala.

```text
assets/models/
  escenario/     mar, meseta, losa_camino, rampa, arco, palma_1..3, roca_1..4, aro, faro, boya, nube_1..3, ...
  personajes/
    brinco/      tabla, tabla_brillo, torso, cabeza, ojos, segmento, articulacion, mano, pie, accesorio
    voltio/      las mismas 10 piezas, con otra forma y otros colores
  comun/         sombra
```

Se eligió así por cuatro razones:

1. **Separar modelado y animación.** Los modelos se crean una vez (sección 2) y quedan como datos. El programa solo los carga y los transforma, que es la forma en que trabaja cualquier motor gráfico.
2. **Derechos de autor.** Todos los modelos se diseñaron para este proyecto; no hay modelos de terceros ni licencias que cumplir.
3. **Control.** Cada modelo está pensado para el rasterizador: con pocos triángulos, colores por vértice en lugar de texturas y una esfera envolvente para descartarlo rápido.
4. **Determinismo.** Los archivos no cambian entre ejecuciones y las posiciones aleatorias usan semillas fijas (`Rng` en `src/core/math.hpp`). La escena es idéntica cada vez, lo que permite comparar mediciones y exportar siempre el mismo video.

## 2. Cómo se crearon los modelos

### 2.1 La herramienta de modelado (`tools/modelgen/`)

Los modelos se crearon con una herramienta de modelado propia, `brinco_modelgen`, que no forma parte de la animación. Cada modelo se describe una sola vez juntando formas básicas, y la herramienta escribe el resultado como `.obj`. Los archivos generados están en el repositorio, así que solo hace falta volver a ejecutarla para cambiar un modelo:

```bash
cmake --build build --target brinco_modelgen
./build/brinco_modelgen assets/models
```

Las formas básicas están en `tools/modelgen/primitives.cpp`:

| Función | Qué genera | Dónde se usa |
| --- | --- | --- |
| `box` | Caja con caras planas | Losas, rampa, arco, ruinas, cuerpo y cabeza de Voltio |
| `sphere` | Esfera UV con sombreado suave | Ojos, dedos, flores, adornos de los aros, articulaciones |
| `ellipsoid` | Esfera escalada por eje con normales correctas | Cuerpo y cabeza de Brinco, tabla, arbustos, nubes, parche de pasto |
| `cylinder` | Cilindro o cono truncado | Tronco de palma, faro, boyas, propulsores, mástil, huesos, antena |
| `torus` | Toro (dona) | Aros dorados, pañuelo de Brinco |
| `grid` | Rejilla plana | El mar |
| `disc` | Disco con degradado del centro al borde | Sombra del personaje |
| `rock` | Esfera deformada con caras planas | Rocas |
| `loft` | Anillos elípticos apilados con irregularidad | Mesetas, islotes, columnas de roca, isla del faro, casco de los veleros |

Dentro de la herramienta, un modelo compuesto se arma con `Mesh::append(pieza, matriz)`, que copia cada pieza ya transformada. Por ejemplo, el faro es un cilindro blanco, dos franjas rojas trasladadas a 4 m y 10 m, un balcón y un techo cónico, todo en un solo archivo `faro.obj`.

### 2.2 El formato de los archivos

Cada `.obj` empieza con un comentario que dice qué es el modelo y luego tiene tres tipos de líneas:

```text
v  x y z  r g b      vértice con su color (extensión de OBJ que leen Blender y MeshLab)
vn nx ny nz          normal
f  a//na b//nb c//nc triángulo, en sentido antihorario visto desde afuera
```

Las unidades son metros, +Y es arriba y el frente del modelo mira hacia -Z. El cargador (`src/render/obj_io.cpp`) acepta también caras con coordenadas de textura (`v/t/n`), polígonos de más de 3 lados e índices negativos, así que un modelo hecho en Blender y exportado como OBJ también se puede usar.

### 2.3 Modelos de tamaño unitario

Varios modelos se crearon a tamaño 1 a propósito, para que la escala de cada copia decida su tamaño real:

| Modelo | Tamaño en el archivo | Cómo se usa |
| --- | --- | --- |
| `mar` | 1 x 1 m | Escala (1600, 1, 1600) |
| `parcho_grama` | Esfera de radio 1 | Escala no uniforme (1.5 a 3.6, 0.14, 1.5 a 3.6): queda un parche plano |
| `islote_1`, `islote_2` | Radio 1 m | Escala uniforme de 5 a 10 |
| `columna_roca_1`, `_2` | Alto 1, radio 1 | Escala (radio, alto, radio): un modelo da 8 columnas distintas |
| `meseta_lejana_1`, `_2` | Alto 1, radio 1 | Escala (radio, alto, radio x 1.3) |
| `segmento` (personajes) | Radio 1, de y = 0 a y = 1 | Escala (grosor, largo del hueso, grosor) en cada cuadro |
| `articulacion` | Radio 1 | Escala igual al grosor del hueso |
| `sombra` | Radio 1 | Escala que crece con la altura del personaje |

## 3. Cómo se colocan los objetos: traslación, rotación y escala

### 3.1 La matriz de modelo

Cada copia de un modelo en la escena es una instancia con su propia matriz de modelo:

```text
M = T(posición) * R(ángulos) * S(escala)
```

Como las matrices se aplican de derecha a izquierda, a cada vértice primero se le aplica la escala (con el modelo todavía en el origen), luego la rotación alrededor de su propio centro y por último la traslación a su lugar en el mundo. Si el orden fuera otro, la rotación giraría el objeto alrededor del origen del mundo y lo movería de sitio. Las funciones `translate`, `rotateX`, `rotateY`, `rotateZ`, `scale` y `fromBasis` están en `src/core/math.hpp`.

Las normales se transforman con la inversa transpuesta de la parte 3x3 de `M` (`normalMatrix`). Esto es necesario cuando la escala no es uniforme: si se aplastara un parche de pasto con la misma matriz que las posiciones, sus normales se inclinarían y la luz se vería mal.

#### Coordenadas homogéneas: w = 1 en puntos y w = 0 en direcciones

Las matrices son homogéneas, de 4x4. Para que la traslación también sea una multiplicación, un punto se escribe con cuatro coordenadas, `(x, y, z, 1)`, y una dirección con `(x, y, z, 0)`. La cuarta coordenada, w, multiplica la última columna de la matriz, que es la que guarda la traslación:

```text
[ Sx  0   0   Tx ]   [x]   [ Sx*x + Tx ]
[ 0   Sy  0   Ty ] * [y] = [ Sy*y + Ty ]
[ 0   0   Sz  Tz ]   [z]   [ Sz*z + Tz ]
[ 0   0   0   1  ]   [1]   [     1     ]
```

Con w = 1 (un punto) se suma la traslación. Con w = 0 (una dirección) no se suma, porque trasladar una dirección no la cambia. En el código, `Mat4::point` escribe el punto como `Vec4{x, y, z, 1}` y `Mat4::dir` escribe la dirección como `Vec4{x, y, z, 0}`; ambas multiplican con `Mat4 * Vec4` (`src/core/math.hpp`). Las matrices de modelo y de cámara son afines (su última fila es `0 0 0 1`), así que después de multiplicar w sigue valiendo 1.

En la etapa de vértices, `Rasterizer::processCommand` multiplica la posición `(x, y, z, 1)` por la matriz de modelo y el resultado, también con w = 1, por `viewProj` (la matriz de proyección por la de cámara). Eso da las coordenadas de recorte `(x, y, z, w)`. Aquí w ya no es 1: la matriz de perspectiva copia la profundidad a w, el recorte usa los planos `-w <= x, y, z <= w` y después el rasterizador divide entre w.

### 3.2 Ejemplos del escenario (`src/scene/world.cpp`)

| Objeto | Transformación | Por qué |
| --- | --- | --- |
| Mar | `translate(0, 0, -150) * scale(1600, 1, 1600)` | Un plano unitario se agranda y se centra bajo el recorrido |
| Losas del camino (20) | `translate(x al azar ±0.12, 120.075, z cada 3 m) * rotateY(±0.04 rad)` y un tinte de 0.88 a 1.06 | Un solo modelo de losa repetido; el giro y el tinte evitan que se vea en serie |
| Rampa | `translate(0, 120.82, 3) * rotateX(atan2(1.5, 6))` | El modelo es plano; la rotación en X lo inclina 14 grados, el ángulo del salto |
| Parches de pasto (26) | `translate(x, 120, z) * scale(ancho, 0.14, largo)` | Escala no uniforme: una esfera se vuelve un parche plano |
| Palmas, arbustos, rocas y ruinas (40) | `translate(p) * rotateY(0 a 360°) * scale(0.5 a 1.5)` | Con 3 palmas, 3 arbustos, 4 rocas y 3 ruinas se llenan 40 lugares sin que se repitan a la vista |
| Islotes flotantes (9) | `base = translate(p) * rotateY(θ)`; islote: `base * scale(radio)`; palma: `base * translate(0.3r, 0, -0.2r) * scale(0.9)` | Transformación jerárquica: lo que está encima del islote usa su matriz como padre, así flota y gira con él |
| Aros (3) | `fromBasis` que alinea el eje +Y del aro con la dirección de caída | Rotación construida con una base ortonormal en vez de ángulos |
| Columnas de roca (8) | `translate(p) * rotateY(θ) * scale(radio, alto, radio)` | Escala no uniforme de un modelo unitario |
| Mesetas lejanas (5) | `translate(p) * rotateY(θ) * scale(r, alto, 1.3r)` | Igual, con un óvalo |
| Veleros (4) | `translate(p) * rotateY(θ) * scale(1.5)` compartida por casco y velas | Dos modelos con la misma matriz se mueven como uno |
| Nubes (22) | `translate(p) * rotateY(θ) * scale(1 a 7)` | Las lejanas se agrandan para que se vean desde el mar |

Además, en cada cuadro `World::emit` añade dos transformaciones animadas a las instancias que las piden: una rotación pequeña en Z y X que mece palmas, banderines, velas y boyas (`swayAmount`), y una traslación vertical que hace flotar islotes, veleros, boyas y nubes (`floatAmount`). La rotación se aplica del lado derecho (`base * R`), así el objeto se mece alrededor de su propia base; la flotación se aplica del lado izquierdo (`T * base`), así sube y baja en el eje del mundo.

Cantidad de instancias por grupo (225 en total, de 38 modelos del escenario):

| Grupo (función) | Contenido | Instancias |
| --- | --- | --- |
| `buildSea` | Mar | 1 |
| `buildMesa` | Meseta, 20 losas, rampa, 2 postes, arco, banderines, 26 parches de pasto, 12 palmas, 12 arbustos, 12 rocas, 4 ruinas | 92 |
| `buildSkyIslands` | 9 islotes flotantes con palmas, arbustos, rocas y ruinas | 45 |
| `buildHoops` | 3 aros, uno por sección de trucos | 3 |
| `buildLandmarks` | 8 columnas de roca con arbusto, 5 mesetas lejanas con palmas, faro (isla, torre, linterna, palma), 4 veleros (casco y velas), 14 boyas | 62 |
| `buildClouds` | 6 nubes cercanas y 16 lejanas | 22 |

### 3.3 Los personajes (`src/scene/character.cpp`)

Hay dos personajes que se escogen al abrir el programa. Los dos son diseños originales:

| | Brinco | Voltio |
| --- | --- | --- |
| Qué es | Un coquí verde con pañuelo rojo | Un robot gris con antena y visor |
| Tabla | Elipsoide morado con propulsores cian | Tabla negra recta con franjas y propulsores naranjas |
| Material de la piel | Difuso | Metal pintado (especular 0.55) |
| Material de los ojos | Muy brillante (especular 0.9) | Emisivo: el visor es una pantalla que no recibe sombra |
| Accesorio con movimiento | Dos puntas del pañuelo, ancladas al torso | Una antena, anclada a la cabeza |
| Grosor de brazos y piernas | 0.058 m y 0.072 m | 0.050 m y 0.062 m |

Lo que cambia entre personajes está en `CharacterSpec` (función `makeRoster`). Los dos usan el mismo esqueleto, así que las mismas poses y trucos de la línea de tiempo sirven para ambos. En cada cuadro `Character::emit` coloca las piezas con matrices encadenadas:

| Pieza | Matriz | Qué hace |
| --- | --- | --- |
| Tabla | `B` (de la línea de tiempo) | Posición y giros de la tabla en el recorrido y los trucos |
| Torso | `body = B * translate(desplazamiento + respiración) * rotateY * rotateX * rotateZ` | Se agacha, gira y respira sobre la tabla |
| Cabeza y ojos | `head = body * translate(0, 0.30, -0.02) * rotateY * rotateX * rotateZ` | El cuello es el pivote: la cabeza gira sobre él |
| Accesorio | `body` o `head` `* translate(anclaje) * rotateY(yaw) * rotateX(pitch) * rotateZ(roll)` | Cada ángulo oscila con un seno: el pañuelo ondea, la antena se bambolea |
| Brazos y piernas | `segmentMatrix(p0, p1, r)` = rotación que alinea +Y con el hueso, escala (r, largo, r), traslación a p0 | Un solo cilindro unitario se estira y orienta para cada hueso |
| Hombros, codos, caderas, rodillas | `translate(articulación) * scale(r)` | Esfera unitaria escalada al grosor del hueso |
| Manos y pies | `fromBasis(x, y, z, muñeca o tobillo)` | Rotación hecha con una base que sigue al antebrazo o a la tabla |
| Sombra | `translate(x, suelo + 0.03, z) * scale(s, 1, 1.5 s)` | Escala que crece con la altura; el tinte la desvanece |

Las posiciones de codos y rodillas salen de la cinemática inversa de dos huesos (`emitLimb`, ley de los cosenos), de modo que los pies se quedan pegados a la tabla aunque el cuerpo se agache o gire.

## 4. Cómo se arma la escena en el programa

Hay dos momentos: la carga, que ocurre una vez, y el armado de cada cuadro.

### 4.1 Carga (una vez, al iniciar)

1. `Scene::Scene()` crea una `ModelLibrary` (`src/scene/model_library.cpp`), que busca la carpeta `assets` (ver `src/core/assets.hpp`: opción `--assets`, variable `BRINCO_ASSETS`, junto al ejecutable o en la carpeta del código fuente).
2. `World::World()` pide los modelos por nombre (`model("palma_1")`) y llama a `buildSea`, `buildMesa`, `buildSkyIslands`, `buildHoops`, `buildLandmarks` y `buildClouds`, que los colocan con `place(modelo, matriz, material)`.
3. Se crea un `Character` por cada personaje de `characterRoster()`. Cada uno pide sus 10 piezas en `personajes/<id>/`.

`ModelLibrary::get` lee cada archivo la primera vez que se pide y guarda la malla; las demás veces devuelve la misma. Así, las 12 palmas de la meseta comparten 3 mallas y cada copia es solo una matriz (instanciación). Leer los 58 archivos (1.4 MB) toma una fracción de segundo.

Las posiciones importantes no están puestas a mano al azar. Los aros se colocan en la trayectoria del personaje (`timeline::pathPosition`) en los instantes de `timeline::hoopTimes()` y se orientan según la dirección del movimiento. Los islotes se colocan lejos del eje de caída para que nunca tapen al personaje.

### 4.2 Armado de cada cuadro

`Scene::build` se llama una vez por cuadro y produce dos cosas: la lista de comandos de dibujo (`DrawCmd`) y las constantes del cuadro (`FrameUniforms`).

1. `World::emit(cmds, t)` recorre las 225 instancias y calcula su matriz final aplicando el balanceo y la flotación del instante `t`. Agrega un comando por instancia.
2. `Character::emit(cmds, rider, t)` del personaje elegido agrega sus comandos según el estado que devuelve la línea de tiempo (`timeline::evaluate`).
3. Se fija la iluminación del cuadro: dirección y color del sol, ambiente del cielo y del suelo, colores del cielo y densidad de la niebla.
4. Se calcula la cámara: la línea de tiempo da el encuadre del "director" y `CameraRig::apply` le suma el giro y zoom del usuario (la cámara orbital en pausa).

Después, `Engine::tick` (en `src/app/engine.cpp`) entrega esa lista al rasterizador, dibuja las partículas y el HUD. En la pantalla de selección de personaje, `Engine` deja el tiempo en 0, gira la cámara alrededor del personaje y dibuja el menú (`drawSelection`).

Como todo depende solo del tiempo `t`, pausar es simplemente dejar de avanzar `t`. La escena se sigue dibujando cada cuadro, por eso la cámara puede girar alrededor del personaje congelado.

### 4.3 Cómo añadir un objeto nuevo

1. Cree el modelo: escriba su descripción en `tools/modelgen/modelgen.cpp` y llame a `save("escenario/nombre", malla, "descripción")`, o expórtelo desde Blender como OBJ (triangulado, con normales, +Y arriba, -Z adelante).
2. Guarde el archivo en `assets/models/escenario/nombre.obj`.
3. En la función `build...` que corresponda, colóquelo con `place(model("nombre"), translate(...) * rotateY(...) * scale(...))`.
4. Si debe moverse, asigne `floatAmount` o `swayAmount` a la instancia que devuelve `place`.
5. Si tiene caras que se ven por ambos lados (hojas, velas), use el material `foliage_`, que desactiva el descarte de caras traseras.

### 4.4 Cómo añadir un personaje

1. Cree las 10 piezas en `assets/models/personajes/<id>/` con los mismos nombres y el mismo esqueleto (torso con origen en su centro, cabeza con origen en el cuello, tabla con los propulsores en (±0.27, -0.07, 0.55)).
2. Añada un `CharacterSpec` en `makeRoster` con su nombre, materiales, color de la estela y accesorios.
3. Aparece solo en la pantalla de selección y se puede pedir con `--personaje <id>`.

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
| La forma de un objeto | `assets/models/` (y `tools/modelgen/modelgen.cpp`) | El archivo `.obj` |
| Dónde aparecen los objetos | `src/scene/world.cpp` | `build...` |
| Los personajes y sus diferencias | `src/scene/character.cpp` | `makeRoster`, `Character::emit` |
| La pantalla de selección | `src/app/engine.cpp` | `drawSelection` |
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
