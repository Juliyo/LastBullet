# Auditoría de personajes y armas

Capturas en Haneul, calidad alta, con `LastBullet --map haneul --character-shots CARPETA`. La copia anterior a cualquier cambio es la etiqueta de git `personajes-antes-aaa`.

## Notas de partida (1 a 10)

| Elemento | malla | texturas | materiales | deformacion | animaciones | transiciones | legibilidad | luz | estado |
|---|---|---|---|---|---|---|---|---|---|
| brazos_fp | 4 | 3 | 4 | 2 | 1 | 2 | 3 | 5 | pendiente |
| carabina | 6 | 5 | 5 | 5 | 3 | 4 | 5 | 5 | pendiente |
| subfusil | 6 | 5 | 5 | 5 | 3 | 4 | 5 | 5 | pendiente |
| fusil | 6 | 5 | 5 | 5 | 3 | 4 | 5 | 5 | pendiente |
| francotirador | 5 | 5 | 5 | 5 | 4 | 4 | 6 | 5 | pendiente |
| escopeta | 5 | 5 | 5 | 5 | 5 | 4 | 5 | 5 | pendiente |
| ametralladora | 6 | 5 | 5 | 5 | 3 | 4 | 5 | 5 | pendiente |
| pistola | 5 | 5 | 5 | 5 | 3 | 4 | 5 | 5 | pendiente |
| lanzacohetes | 2 | 1 | 2 | 5 | 3 | 4 | 5 | 5 | pendiente |
| rayo_curativo | 4 | 4 | 4 | 5 | 2 | 4 | 5 | 5 | pendiente |
| ligera | 6 | 5 | 5 | 5 | 4 | 5 | 5 | 5 | pendiente |
| media | 6 | 5 | 5 | 5 | 4 | 5 | 4 | 5 | pendiente |
| pesada | 5 | 5 | 4 | 5 | 4 | 5 | 5 | 5 | pendiente |

El motivo de cada nota está en [PERSONAJES.json](PERSONAJES.json). La puntuación es mía, mirando las hojas de contacto; no hay medida automática detrás.

## Qué falla más

1. **Manos en primera persona.** Son siete poses rígidas de un guante que se intercambian. No hay esqueleto: ningún dedo se cierra sobre una pieza.
2. **Recargas.** El arma se inclina, la mano sale de plano y vuelve. Ni el cargador viejo ni el nuevo se ven en ningún fotograma. La recarga en vacío es idéntica a la táctica.
3. **Luz.** Personajes y armas ya reciben en Haneul el sol, sus sombras y las probes, igual que los props. Lo que los despega de la escena es un contorno del color del equipo que se suma sin mirar la luz, el ambiente sin oclusión propia (pliegues y huecos brillan igual que lo expuesto) y una tela, un metal y un plástico que responden casi igual.
4. **Tercera persona.** Recargar no se distingue de estar quieto, y la mano izquierda queda delante del guardamanos sin cogerlo.
5. **Texturas** de 256 a 1024 por pieza, sin capas de desgaste ni detalle de cerca.
6. **A 30 m** las tres clases se parecen demasiado: se ve una figura del color del equipo, no una silueta propia.
7. **Sin niveles de detalle**: 49.000 a 86.000 triángulos por piloto a cualquier distancia.

## Código

| Punto | Estado |
|---|---|
| raylib | 6.2, OpenGL 3.3 |
| Skinning | En GPU, con shader propio (posiciones, normales y tangentes). No usa el de raylib |
| Límite de huesos | 67 matrices: 65 huesos y dos guantes. Cuatro influencias por vértice, empaquetadas en el color y en el segundo juego de UV |
| Clips | 13 de la Universal Animation Library (CC0) y versiones armadas calculadas; se leen de `art/anim/ual.bin`, no del GLB |
| Mezcla | `nlerp` de rotaciones locales por capas: reposo, andar, trote, esprint, aire. Los brazos, aparte |
| Del GLB | Mallas, texturas y pesos. Ni animaciones ni nodos |
| Primera persona | Lente propia de 50°, profundidad comprimida para no cortar paredes. Recibe el sol, sus sombras y las probes |
| Red | Por jugador: posición, velocidad, orientación, arma, munición, y los contadores de cadencia, recarga y cambio de arma, más la tarea. **Nunca huesos**. Cumple lo pedido sin cambios |
| Remotos | Historial de instantáneas con 3,5 ticks de retraso y 6 de extrapolación |

La munición viaja, así que los demás clientes ya pueden distinguir una recarga táctica de una en vacío.

## Movimientos que el juego no tiene

Agacharse, deslizarse, trepar por bordes, asomarse y golpear cuerpo a cuerpo **no existen** en la simulación. El encargo los pide «si existen», así que no se animan. Sí existen: andar, correr, esprintar, saltar, doble salto, impulso, embestida, tirolina, cuerda, llevar cargas, usar máquinas y reanimar.
