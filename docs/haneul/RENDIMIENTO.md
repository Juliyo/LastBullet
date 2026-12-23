# Rendimiento

RTX 5080, 16 hilos, 2560 × 1440. Objetivo: 90 fps, 11,1 ms por fotograma.
El tiempo se cuenta hasta que la tarjeta termina el fotograma.

## Partida (calidad alta)

Atraco con once bots en Haneul durante 110 s, jugando otro bot en el puesto del
jugador, con derrumbes incluidos:

| Media | 1 % peor | 0,1 % peor | Peor fotograma |
|---|---|---|---|
| **278 fps** (3,6 ms) | **131 fps** (7,7 ms) | 80 fps | 28,5 ms |

## Mapa entero (32 vistas de control)

| Calidad | Media | Peor vista | Antes de la pasada AAA, media |
|---|---|---|---|
| Baja | 3,1 ms | 3,8 ms | 2,0 ms |
| Media | 3,6 ms | 4,2 ms | 2,4 ms |
| Alta | 4,4 ms | 5,3 ms | 2,9 ms |
| Ultra (la escena se dibuja a 4K) | 5,7 ms | 6,7 ms | 3,8 ms |

La pasada AAA cuesta 1,5 ms por fotograma en calidad alta. El punto más caro
del mapa parado, la planta baja de la obra, da 190 fps.

## Derrumbes (calidad alta)

Un paso de simulación completo por fotograma, en serie con el dibujo: es peor
que en partida, donde el paso se reparte.

| Escena | Media | Percentil 99 | Peor | Fotogramas sobre 11,1 ms |
|---|---|---|---|---|
| Un pilar | 5,8 ms | 9,4 ms | 21,1 ms | 4 de 718 |
| Ala de la clínica, con su puente | 9,5 ms | **14,2 ms** | 15,9 ms | 337 de 1.558 |
| Obra | 7,6 ms | 10,8 ms | 14,2 ms | 5 de 898 |
| Invernadero | 9,2 ms | **13,1 ms** | 18,7 ms | 84 de 1.078 |
| Nave del taller, desde dentro | 8,1 ms | **11,5 ms** | 17,6 ms | 17 de 1.198 |
| Nave del taller, desde fuera | 8,3 ms | **11,6 ms** | 13,4 ms | 20 de 1.318 |
| Puente de la clínica | 4,9 ms | 7,6 ms | 8,8 ms | 0 de 838 |

En esta prueba forzada, el percentil 99 no llega a 90 fps en cuatro escenas: la
clínica se queda en unos 70, el invernadero en 76 y la nave en 86. Antes de la
pasada AAA solo fallaba la clínica (78).

La nave tenía un tirón de 60 ms: al fallar sus apoyos se partía de golpe en unos
1.500 cuerpos. Ahora se abren 160 grietas como mucho por edificio y
análisis, las más cargadas primero, y las piezas que caen son mayores.

Se repite con:

```powershell
$env:LASTBULLET_BENCH=1; $env:LASTBULLET_QUALITY=2; .\build\LastBulletDemolition.exe --map haneul --demolition-shots build\dem --size 2560x1440 --mute
```

La medida de partida:

```powershell
$env:LASTBULLET_BENCH=1; $env:LASTBULLET_QUALITY=2; .\build\LastBullet.exe --map haneul --watch 110 --size 2560x1440 --mute
```
