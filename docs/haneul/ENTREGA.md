# Haneul: entrega

| Qué | Dónde |
|---|---|
| Mapa en el juego | `LastBullet --map haneul`, o el menú; recorrido libre con `LastBulletMaqueta` |
| Escena de Blender | [`tools/haneul/Haneul.blend`](../../tools/haneul/Haneul.blend), una colección por zona y otra por prop |
| Exportación repetible | [`scripts/export-haneul.ps1`](../../scripts/export-haneul.ps1): mismos ficheros byte a byte |
| Shaders | [`src/client/shaders_day.hpp`](../../src/client/shaders_day.hpp), comentados; la luz, en [`daylight.cpp`](../../src/client/daylight.cpp) |
| Guía de estilo | [GUIA_ESTILO.md](GUIA_ESTILO.md) |
| Inventario de props | [INVENTARIO.md](INVENTARIO.md) |
| Capturas | [`capturas/`](capturas), con un antes y después |
| Rendimiento | [RENDIMIENTO.md](RENDIMIENTO.md) |
| Control de calidad | [CONTROL_CALIDAD.md](CONTROL_CALIDAD.md) |
| Licencias | [LICENCIAS.md](LICENCIAS.md) |
| Decisiones | [DECISIONES.md](DECISIONES.md) |

## Qué hace el renderer

- Materiales PBR por capas en matrices de texturas, con dos muestras mezcladas para que no se vea la repetición.
- Cielo HDR prefiltrado para reflejos y un volumen de probes trazado con la geometría de la física para la luz indirecta. Tras un derrumbe la luz se rehace en segundo plano.
- Sol con dos cascadas de sombra, oclusión y reflejos de pantalla, bruma, gradación por LUT.
- Props por instancias, con tres niveles de detalle, sujetos a la pieza del edificio que los sostiene: caen y se rompen con ella.

## Fidelidad al plano y amplitud

Medido sobre el mapa exportado, frente a la geometría de `tools/azoteas.html`:

| | Coincidencia |
|---|---|
| Planta completa | 99,5 % |
| Planta de los edificios | 99,7 % |
| Planta de la torre | 100 % |
| Superficie con la misma altura (± 1/38 de planta) | 97,9 % |

El 2 % de altura que difiere son los muretes añadidos en las cubiertas, el
faldón del invernadero, los huecos de escalera y un casetón de la torre que no
se ha levantado.

Frente al Haneul anterior, al nivel de la calle y contando los muebles altos:

| | Antes | Ahora |
|---|---|---|
| Suelo | 12.854 m² | 14.957 m² (+16 %) |
| Suelo bajo techo | 2.188 m² | 6.423 m² (casi el triple) |
| Distancia media despejada, al aire | 9,5 m | 11,3 m (+19 %) |
| Distancia media despejada, bajo techo | 7,1 m | 7,6 m (+7 %) |
| Tirada más larga típica, bajo techo | 25,5 m | 29,3 m (+15 %) |
| Tirada más larga típica, al aire | 33,3 m | 33,3 m (igual) |

## Limitaciones

- El `.blend` tiene las mallas y sus nombres de material, pero no las texturas: los materiales viven en `art/haneul/mat`, y es el juego quien los pinta.
- Las lámparas de los props brillan, pero no alumbran.
- La ciudad de alrededor es procedural: de cerca se nota que sus ventanas son un dibujo.
- La cara de los pilares y techos conserva variaciones suaves de tono que en paredes muy lisas se ven como manchas.
- Hay 11 props modelados que no se han colocado; están marcados en el inventario.
- Bajo los forjados de la obra y dentro del taller la luz queda gris; la clínica es la zona menos amueblada.
- Las notas de calidad son propias, sin nadie de fuera que las haya contrastado.
