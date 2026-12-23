# Rendimiento

RTX 5080, 16 hilos, 2560 × 1440. Objetivo: 90 fps, 11,1 ms por fotograma.
El tiempo se cuenta hasta que la tarjeta termina el fotograma.

## Mapa entero (30 vistas de control)

| Calidad | Media | Peor vista |
|---|---|---|
| Baja | 2,0 ms | 2,6 ms |
| Media | 2,4 ms | 2,9 ms |
| Alta | 2,9 ms | 3,6 ms |
| Ultra (la escena se dibuja a 4K) | 3,8 ms | 4,5 ms |

## Derrumbes (calidad alta)

Un paso de simulación completo por fotograma, en serie con el dibujo: es peor
que en partida, donde el paso se reparte.

| Escena | Media | Percentil 99 | Peor | Fotogramas sobre 11,1 ms |
|---|---|---|---|---|
| Un pilar | 3,9 ms | 6,7 ms | 18,4 ms | 1 de 718 |
| Ala de la clínica | 8,4 ms | **13,1 ms** | 19,1 ms | 208 de 1.558 |
| Obra | 6,0 ms | 8,3 ms | 10,3 ms | 0 de 898 |
| Invernadero | 6,7 ms | 10,1 ms | 16,4 ms | 3 de 1.078 |
| Nave del taller, desde dentro | 6,0 ms | 8,3 ms | 11,3 ms | 2 de 1.198 |
| Nave del taller, desde fuera | 6,4 ms | 8,6 ms | 9,5 ms | 0 de 1.318 |

El hundimiento del ala de la clínica es el único caso en que el percentil
99 no llega a 90 fps: se queda en unos 76 en esos momentos.

La nave tenía un tirón de 60 ms: al fallar sus apoyos se partía de golpe en unos
1.500 cuerpos. Ahora se abren 160 grietas como mucho por edificio y
análisis, las más cargadas primero, y las piezas que caen son mayores.

Se repite con:

```powershell
$env:LASTBULLET_BENCH=1; $env:LASTBULLET_QUALITY=2; .\build\LastBulletDemolition.exe --map haneul --demolition-shots build\dem --size 2560x1440 --mute
```
