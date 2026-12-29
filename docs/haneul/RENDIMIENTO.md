# Rendimiento

RTX 5080, 16 hilos, 2560 × 1440. Objetivo: **200 fps, 5 ms por fotograma**, también
mientras cae un edificio (hasta el 25 de diciembre de 2026 eran 90 fps).

## Como se juega: pantalla completa y sincronizado (calidad alta)

Esta es la medida que cuenta para los tirones: ventana en primer plano, monitor
encendido a 280 Hz, con sonido y los ajustes del jugador. El ritmo es la parte de
los fotogramas que sale a menos de un 10 % de lo que dura un refresco.

| Prueba | Media | 1 % peor | A su ritmo | Más de 11 ms |
|---|---|---|---|---|
| Partida normal, 48 s | 268 fps | 188 fps | 83 % | ninguno; el peor, 6,7 ms |
| Tres derrumbes seguidos, 60 s | 270 fps | 173 fps | 76-85 % | 3 tirones de 29 a 70 ms |
| *Tres derrumbes, con sincronización adaptativa* | *272 fps* | *125 fps* | *65 %* | *10 tirones de 45 ms* |

La medida anterior a esta se hacía con la ventana oculta y sin sincronizar, y no
veía ninguno de estos dos defectos:

- **Temblor continuo.** El controlador dejaba varios fotogramas en cola y paraba al
  juego a mitad de uno cualquiera. El mundo avanzaba 8 ms en un fotograma y 2,6 en
  el siguiente aunque la pantalla los mostrara a ritmo fijo. Ahora (`pace.hpp`) se
  espera a que la tarjeta acabe el anterior antes de entregar otro. El desfase entre
  movimiento e imagen baja de 0,55 a 0,02 ms de mediana.
- **Un tirón de 45 ms cada 6,24 s.** Lo daba la sincronización adaptativa, hasta en un
  programa que solo dibuja un cuadrado. Se ha vuelto a la normal.

Queda sin resolver que, en este ordenador, algo ajeno al juego interrumpe la imagen
cada 6,24 s. Con la sincronización normal casi siempre pasa inadvertido, pero a veces
se cuela un tirón de 20 a 70 ms, separado del anterior por un múltiplo de ese tiempo. No
coincide con la actividad de ningún programa, así que se sospecha del controlador de
vídeo o de los monitores (hay un segundo conectado sin usar). No está confirmado.

Se mide con `LASTBULLET_REAL=1` y `--watch 72`; `LASTBULLET_BENCH_LOG=fichero.csv` guarda
cada fotograma. La pantalla tiene que estar encendida y el juego delante.

## Potencia sin sincronizar, con la ventana oculta (calidad alta)

Atraco con once bots en Haneul, jugando otro bot en el puesto del jugador. En los
derrumbes, unas cargas tiran a propósito el edificio que tiene delante.

| Prueba | Media | 1 % peor | Fotogramas de más de 5 ms | De más de 8 ms |
|---|---|---|---|---|
| Partida normal | **359 fps** | 195 fps | 0,3 % | 0,01 % |
| Cae el bloque de la clínica | **268 fps** | 141 fps | 1,1 % | 0,05 % |
| Cae la nave del taller | **298 fps** | 177 fps | 0,3 % | 0,04 % |
| Cae la obra | **290 fps** | 195 fps | 0,7 % | 0 % |
| Los tres seguidos, 60 s | **282 fps** | 140 fps | 5,1 % | 0,04 % |
| *Los tres seguidos, antes de estos cambios* | *184 fps* | *85 fps* | *57,4 %* | *4,8 %* |

No se cumple del todo: con las ruinas de la clínica y la nave cayendo a la vez en
pantalla hay unos segundos a 190-200 fps, porque ahí manda la tarjeta.

### De dónde salía el tiempo

- La simulación de los edificios corre en su propio hilo, y la partida ve una copia.
- Los bots piensan mientras se dibuja. Cada hilo tiene su propia memoria para
  lanzar rayos: Bullet la compartía entre todos.
- Las sombras de lo que está quieto se guardan. Solo se dibuja lo que se mueve y
  la franja nueva cuando el jugador avanza.
- Las sombras lejanas evitan los fotogramas en los que hay un paso de simulación.
- Los edificios se dibujan por bloques, y las caras rotas se calculan aparte.
- La geometría de los efectos se prepara en otro hilo.
- No se toca la pantalla hasta el final del fotograma, no se preguntan nombres al
  controlador en cada uno y se rotan los búferes de raylib: las tres cosas hacían
  esperar al fotograma anterior.

## Mapa entero (32 vistas de control)

| Calidad | Media | Peor vista | Antes de la pasada AAA, media |
|---|---|---|---|
| Baja | 3,1 ms | 3,8 ms | 2,0 ms |
| Media | 3,6 ms | 4,2 ms | 2,4 ms |
| Alta | 4,4 ms | 5,3 ms | 2,9 ms |
| Ultra (la escena se dibuja a 4K) | 5,7 ms | 6,7 ms | 3,8 ms |

La pasada AAA cuesta 1,5 ms por fotograma en calidad alta. El punto más caro
del mapa parado, la planta baja de la obra, da 190 fps.

## Derrumbes forzados (calidad alta)

Un paso de simulación completo por fotograma, en serie con el dibujo. En partida
no ocurre así, porque la simulación va en su hilo; sirve para comparar versiones.

| Escena | Media | Percentil 99 | Peor | Fotogramas sobre 11,1 ms |
|---|---|---|---|---|
| Un pilar | 4,3 ms | 6,3 ms | 12,0 ms | 1 de 718 |
| Ala de la clínica, con su puente | 9,6 ms | 15,6 ms | 19,6 ms | 527 de 1.558 |
| Obra | 6,5 ms | 12,3 ms | 27,3 ms | 29 de 898 |
| Invernadero | 8,7 ms | 11,9 ms | 14,1 ms | 41 de 1.078 |
| Nave del taller, desde dentro | 9,9 ms | 21,1 ms | 52,4 ms | 325 de 1.198 |
| Nave del taller, desde fuera | 7,7 ms | 10,8 ms | 13,4 ms | 9 de 1.318 |
| Puente de la clínica | 4,8 ms | 6,9 ms | 8,1 ms | 0 de 838 |

La nave tarda más que antes porque vuelve a romperse entera: el tope de 160 grietas
por análisis, que se puso para evitar su tirón, dejaba los edificios a medio caer.
Se ha quitado, y el tirón se evita con el hilo aparte.

Se repite con:

```powershell
$env:LASTBULLET_BENCH=1; $env:LASTBULLET_QUALITY=2; .\build\LastBulletDemolition.exe --map haneul --demolition-shots build\dem --size 2560x1440 --mute
```

La medida de partida:

```powershell
$env:LASTBULLET_BENCH=1; $env:LASTBULLET_QUALITY=2; .\build\LastBullet.exe --map haneul --watch 110 --size 2560x1440 --mute
```

Con derrumbes: `$env:LASTBULLET_RAZE=1` tira los tres (hacen falta 72 s); con 2, 3
o 4, solo el bloque, la nave o la obra (bastan 20 s). `LASTBULLET_BENCH=2` añade
los tiempos de la tarjeta.
