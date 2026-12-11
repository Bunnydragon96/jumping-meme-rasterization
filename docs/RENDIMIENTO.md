# Perfil de rendimiento y paralelismo

Este documento responde a la recomendación del profesor de hacer un perfil de rendimiento del proyecto y considerar paralelismo. Describe cómo se mide el programa, dónde se gasta el tiempo, qué optimizaciones salieron del perfil y cómo se paralelizó el rasterizador.

## 1. Resumen

El rasterizado y sombreado de píxeles consume el 93 % del tiempo de cada cuadro, así que ahí se concentraron las optimizaciones y el paralelismo. Con dos hilos el programa renderiza un cuadro en 18.4 ms en promedio en el equipo de prueba, por debajo del presupuesto de 33.3 ms que exige una animación a 30 cuadros por segundo, y el cuadro más lento tarda 26.5 ms. El paso de uno a dos hilos da un speedup de 1.97, es decir, una eficiencia paralela de 99 %.

Estas cifras provienen del equipo donde se desarrolló y probó el código, que solo tiene dos núcleos. Los resultados en el equipo de entrega deben generarse con `brinco --benchmark` y sustituir a los de este documento (vea la sección 7).

## 2. Método de medición

El perfilador (`src/core/profiler.hpp`) mide con `std::chrono::steady_clock` el tiempo de cada etapa de la tubería en cada cuadro y acumula el promedio, el mínimo y el máximo. Además cuenta los objetos y triángulos enviados y los que sobreviven al descarte y al recorte. La misma instrumentación alimenta tres salidas: el panel en pantalla, el resumen que se imprime al cerrar la ventana y el modo `--benchmark`.

El benchmark renderiza la animación completa, 629 cuadros con el paso fijo de 1/30 de segundo, sin límite de velocidad y sin ventana. Repite la corrida con 1, 2, 4... hilos hasta el máximo del equipo. Como la animación y las partículas son deterministas, todas las corridas dibujan exactamente los mismos cuadros y los tiempos son comparables. Antes de medir se ejecutan 20 cuadros de calentamiento.

| Parámetro | Valor |
| --- | --- |
| Equipo de prueba | Intel Xeon a 2.10 GHz, 2 núcleos virtuales, Linux |
| Compilador | GCC 13.3, modo Release (`-O3`) |
| Resolución | 540 por 960 píxeles (518,400 píxeles) |
| Tile | 64 por 64 píxeles (135 tiles) |
| Escena | 178 instancias, 74,047 triángulos en total (versión 1.0; la 1.1 tiene 225 instancias y 72,037 triángulos porque el camino ahora son 20 copias de una losa) |
| Comando | `brinco --benchmark --runs 2` |

## 3. Dónde se gasta el tiempo

Tiempo medio por cuadro con dos hilos:

| Etapa | ms por cuadro | Porcentaje |
| --- | --- | --- |
| Geometría | 0.573 | 3.1 % |
| Binning | 0.133 | 0.7 % |
| Rasterizado y sombreado | 17.168 | 93.3 % |
| Partículas | 0.472 | 2.6 % |
| Actualización, lista de dibujo y efectos | 0.057 | 0.3 % |
| Total | 18.403 | 100 % |

El programa está limitado por la cantidad de píxeles y no por la cantidad de triángulos. De los 74,047 triángulos de la escena, el descarte por frustum deja pasar en promedio 19,388 por cuadro, y después del descarte de caras traseras y del recorte se rasterizan 7,751. En cambio, los 518,400 píxeles se sombrean en todos los cuadros.

El costo también depende de la sección de la animación:

| Sección | ms por cuadro (2 hilos) |
| --- | --- |
| Recorrido en la meseta (0 a 4 s) | 12.58 |
| Caída con trucos (4 a 14 s) | 20.46 |
| Navegación en el mar (14 a 21 s) | 18.81 |

Las secciones donde el mar ocupa la mayor parte de la pantalla cuestan más, porque el sombreador de agua evalúa cuatro ondas, un término de Fresnel y un reflejo por píxel, mientras que el sombreador de superficies es más simple.

## 4. Optimizaciones guiadas por el perfil

La primera versión funcional tardaba 55.8 ms por cuadro con un hilo y 28.7 ms con dos, demasiado cerca del presupuesto de 33.3 ms. El perfil mostró que el 96 % del tiempo estaba en el rasterizado, y a partir de ahí se aplicaron tres cambios. La tabla muestra el tiempo total medido después de cada uno.

| Versión | 1 hilo (ms) | 2 hilos (ms) |
| --- | --- | --- |
| Inicial: recorrido de la caja envolvente y sombreado inmediato | 55.77 | 28.70 |
| Con tramos por fila y sombreado diferido | 42.37 | 22.04 |
| Con sombreadores optimizados (versión final) | 36.27 | 18.40 |

El primer cambio fue calcular el tramo cubierto de cada fila. La versión inicial probaba las tres funciones de arista en todos los píxeles de la caja envolvente del triángulo. Los triángulos largos y delgados, como los de la cima de la meseta, tienen cajas enormes y cubren pocos píxeles, de modo que casi todas las pruebas se desperdiciaban. Como cada función de arista es lineal a lo largo de una fila, el primer y el último píxel cubiertos se obtienen con tres divisiones enteras por fila.

El segundo cambio fue el sombreado diferido dentro de cada tile. En la versión inicial un píxel se sombreaba cada vez que un triángulo pasaba la prueba de profundidad, aunque después otro triángulo más cercano lo tapara. Ahora la primera pasada solo decide qué triángulo es visible en cada píxel y la segunda sombrea cada píxel una sola vez. Estos dos cambios juntos bajaron la sección de la meseta, que tiene mucha superposición de objetos, de 29.6 ms a 12.4 ms con dos hilos.

El tercer cambio fue abaratar los sombreadores. Una prueba aislada mostró que un píxel de cielo costaba 39 ns y uno de agua 64 ns. Se reemplazó la normalización exacta por una raíz cuadrada inversa aproximada, se eliminó una llamada a `floor` en la aproximación del seno, y los términos de potencia alta (el disco del sol y el destello del agua) ahora se calculan solo en los píxeles donde son visibles. El píxel de cielo bajó a 15 ns y el de agua a 56 ns.

Otra optimización presente desde el principio es el descarte por frustum con esferas envolventes. Al desactivarlo con `--no-cull`, la etapa de geometría recibe 80,598 triángulos por cuadro en lugar de 19,388 y su tiempo sube de 0.57 ms a 1.06 ms. El efecto sobre el total es pequeño (18.4 ms frente a 19.4 ms) porque la geometría no es el cuello de botella, lo que confirma la conclusión del perfil.

## 5. Paralelismo

### 5.1 Diseño

El paralelismo usa un grupo de hilos persistentes (`src/core/thread_pool.cpp`) construido con `std::thread`, un mutex y variables de condición. La operación `parallelFor` reparte los elementos de trabajo con un contador atómico: cada hilo toma el siguiente elemento disponible, por lo que la carga se equilibra sola cuando unos elementos cuestan más que otros. El hilo principal también trabaja.

| Etapa | Unidad de trabajo | Por qué no hay conflictos |
| --- | --- | --- |
| Geometría | Un objeto de la lista de dibujo | Cada objeto escribe sus triángulos en su propia lista |
| Rasterizado | Un tile de 64 por 64 píxeles | Cada tile es una región exclusiva del búfer de color y del z-buffer |
| Partículas | Una franja horizontal de 64 píxeles | Cada franja es una región exclusiva de la imagen |

Ninguna etapa paralela necesita candados sobre los datos, porque las regiones de memoria que escribe cada hilo son disjuntas. El binning se dejó secuencial a propósito: cuesta 0.13 ms y, al conservar el orden de envío de los triángulos, garantiza que la imagen sea idéntica bit a bit con cualquier cantidad de hilos.

La división en tiles sigue la idea de las funciones de arista de Pineda (1988), cuyo artículo destaca que la prueba de cobertura de cada píxel es independiente de las demás y por tanto se puede evaluar en paralelo.

La vista de depuración de la tecla 4 colorea cada tile según el hilo que lo dibujó, lo que permite ver el reparto dinámico del trabajo en tiempo real.

### 5.2 Resultados

| Hilos | Geometría (ms) | Rasterizado (ms) | Partículas (ms) | Total (ms) | Cuadros por segundo posibles | Speedup | Eficiencia |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 1 | 1.056 | 34.119 | 0.892 | 36.267 | 27.6 | 1.00 | 100 % |
| 2 | 0.573 | 17.168 | 0.472 | 18.403 | 54.3 | 1.97 | 99 % |

Con un solo hilo el programa no alcanza los 30 cuadros por segundo en el equipo de prueba (36.3 ms por cuadro); con dos hilos lo logra con margen. El paralelismo es entonces lo que hace posible la animación en tiempo real en este equipo.

### 5.3 Límite teórico

Las etapas secuenciales (actualización, lista de dibujo, binning y efectos) suman cerca de 0.2 ms de los 36.3 ms que tarda un cuadro con un hilo, es decir, alrededor del 0.5 % del trabajo. Según la ley de Amdahl, el speedup con N hilos es 1 / (s + (1 - s) / N), donde s es la fracción secuencial. Con s = 0.005 la ley predice un speedup de 1.99 con dos hilos, que coincide con el 1.97 medido, y un límite teórico de alrededor de 7.7 con ocho hilos. En la práctica el speedup con muchos núcleos será menor que ese límite por el ancho de banda de memoria y porque los núcleos de eficiencia de algunos procesadores son más lentos; esa es la medición que debe completarse en el equipo de entrega.

## 6. Mejoras posibles

El sombreador de agua sigue siendo la parte más costosa por píxel. Se podría acelerar con instrucciones SIMD para sombrear varios píxeles a la vez, o calculando las ondas a menor resolución e interpolando. La etapa de geometría reparte el trabajo por objeto; una malla muy grande ocupa un solo hilo, y dividirla en bloques de triángulos equilibraría mejor la carga. Por último, un z-buffer jerárquico por tile permitiría descartar triángulos ocultos completos antes de recorrerlos.

## 7. Cómo reproducir las mediciones

```bash
./build/brinco --benchmark --runs 3                # barrido de hilos, guarda benchmark.csv
./build/brinco --benchmark --threads 4 --no-cull   # una configuración sin culling
./build/brinco --benchmark --tile 32               # efecto del tamaño del tile
```

En Windows use `.\build\Release\brinco.exe`. El archivo `benchmark.csv` contiene una fila por cantidad de hilos con el tiempo de cada etapa, el total, el mínimo, el máximo, el speedup y el costo por sección. El archivo `docs/benchmark_ejemplo.csv` contiene los resultados de este documento. Al ejecutar el benchmark en el equipo de entrega, copie su tabla a la sección 5.2 y actualice el equipo de prueba en la sección 2.

## Referencias

Pineda, J. (1988). A parallel algorithm for polygon rasterization. ACM SIGGRAPH Computer Graphics, 22(4), 17-20. https://doi.org/10.1145/378456.378457
