# Manual del usuario

Este manual explica cómo usar Brinco una vez que el programa está compilado. Si todavía no tiene el ejecutable, siga primero el [manual del administrador](MANUAL_ADMINISTRADOR.md).

## 1. Qué hace el programa

Brinco muestra una animación 3D de 21 segundos que se repite de forma continua. La animación siempre corre a 30 cuadros por segundo. Usted puede pausarla en cualquier momento y, mientras está en pausa, mover la cámara alrededor del personaje para verlo desde cualquier ángulo.

## 2. Cómo abrir el programa

| Sistema | Comando desde la carpeta del proyecto |
| --- | --- |
| macOS | `./build/brinco` |
| Windows 11 | `.\build\Release\brinco.exe` |

También puede abrir el ejecutable con doble clic desde Finder o el Explorador de archivos. Se abre una ventana vertical (formato 9:16, como un video de teléfono) y la animación comienza de inmediato. La ventana se puede agrandar; la imagen mantiene su proporción y se añaden franjas negras si hace falta.

## 3. La pantalla

![Pausa, vista de normales y vista de tiles](img/pausa_y_vistas.jpg)

| Elemento | Dónde está | Qué muestra |
| --- | --- | --- |
| Panel de rendimiento | Arriba a la izquierda | Cuadros por segundo reales y el límite (30), tiempo de render por cuadro, hilos en uso, objetos y triángulos dibujados, y el tiempo de cada etapa con una barra |
| Barra de tiempo | Abajo | Avance de la animación (0 a 21 segundos) y velocidad de reproducción |
| Letrero PAUSA | Centro superior | Aparece cuando la animación está detenida, con un recordatorio de los controles de cámara |
| Nombre de la vista | Arriba a la derecha | Aparece cuando hay una vista de depuración activa |

El panel se oculta y se muestra con la tecla Tab.

## 4. Controles

### Reproducción

| Tecla | Acción |
| --- | --- |
| Espacio | Pausar o continuar |
| R | Reiniciar la animación desde el principio |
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

Para exportar solo una parte, use `--from` y `--to` con los segundos de inicio y fin, por ejemplo `--export cuadros --from 4 --to 14`. Las 630 imágenes ocupan cerca de 1 GB; puede borrar la carpeta después de crear el video.

## 7. Opciones al abrir el programa

| Opción | Efecto |
| --- | --- |
| `--paused` | Abre la ventana con la animación en pausa |
| `--no-hud` | Abre la ventana sin el panel de rendimiento |
| `--threads N` | Usa N hilos en lugar de todos los disponibles |
| `--width N --height N` | Cambia la resolución de la imagen (por defecto 540 por 960) |
| `--help` | Muestra todas las opciones |

## 8. Problemas frecuentes

| Problema | Solución |
| --- | --- |
| La animación se ve lenta o entrecortada | Verifique en el panel que FPS marque cerca de 30. Si es menor, confirme que el programa se compiló en modo Release (vea el manual del administrador), cierre otras aplicaciones o baje la resolución, por ejemplo `--width 405 --height 720` |
| Las flechas no mueven la cámara | La cámara solo se mueve en pausa. Presione Espacio primero |
| La ventana no cabe en la pantalla | Arrastre el borde para achicarla o presione F para pantalla completa |
| No aparece el panel de rendimiento | Presione Tab |
| La tecla N no hace nada | Solo funciona en pausa |
| No encuentro la captura de pantalla | Se guarda en la carpeta desde la que se abrió el programa. Si lo abrió con doble clic en macOS, suele ser su carpeta personal |
