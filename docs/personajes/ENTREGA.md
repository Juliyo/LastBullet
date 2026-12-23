# Personajes y armas: entrega

| Qué | Dónde |
|---|---|
| Visor dentro del juego | `LastBullet --viewer --stage` (plató vacío) o `--viewer --map haneul`; primera y tercera persona, cada arma y acción, cámara orbital y velocidad ajustable |
| Capturas repetibles | `LastBullet --stage --character-shots CARPETA` |
| Brazos y armas de primera persona | `art/fp`; fuentes en `tools/personajes` y `tools/armas`, escenas en `tools/armas/blend` |
| Rehacer un arma | `blender -b --python tools/armas/ARMA.py`, después `armas_textura.py` y `agarres.py` |
| Animación capturada de tercera persona | `art/tp` |
| Desgaste, oclusión y niveles de detalle de los trajes | `art/outfits/*.wear`, con `tools/personajes/trajes.py` |
| Estado y notas | [PERSONAJES.json](PERSONAJES.json) |
| Decisiones | [DECISIONES.md](DECISIONES.md) |
| Auditoría de partida | [AUDITORIA.md](AUDITORIA.md) |
| Prueba con dos clientes | [RED.md](RED.md) |
| Licencias | [LICENCIAS.md](LICENCIAS.md) |

## Antes y después

- [Seis armas, en reposo y apuntando](capturas/primera_persona_antes_despues.jpg)
- [Sus recargas, fotograma a fotograma](capturas/recargas_antes_despues.jpg)
- [Pistola, fusil y rayo curativo](capturas/pistola_fusil_rayo.jpg)
- [Las tres clases, al sol y en sombra](capturas/personajes_antes_despues.jpg)

Las de primera persona son del mismo mapa, hora y campo de visión, pero no del
mismo punto: el visor eligió otro sitio soleado. En las de tercera persona, el
plató cambió la orientación del sol entre una y otra.

## Notas

Las puse yo mirando las capturas; no hay medida automática detrás, salvo donde
se dice. La nota de partida de cada una está en [AUDITORIA.md](AUDITORIA.md).

### Primera persona

| Criterio | Nota | Por qué |
|---|---|---|
| Malla | 8; pistola 7 | Piezas móviles separadas, biseles y tornillos reales en 17.000-40.000 triángulos; la pistola tiene 12.308, menos de lo pedido |
| Texturas | 8; rayo 7 | 2K por arma y por brazo con trama, pespuntes, serigrafía y desgaste en los cantos; la carcasa del rayo es casi lisa |
| Materiales | 8; brazos 9 | Metal, polímero, goma, pintura, tela y ante se distinguen por el brillo, no por el color |
| Deformación | 8 | Dieciocho huesos por brazo y dedos cerrados por cálculo contra la malla del arma; queda una arista donde se juntan dos dedos |
| Animaciones | 8 | Dos recargas por arma, sacar, guardar, inspeccionar, cerrojo y palanca tras el disparo; la mano toca la pieza que mueve |
| Transiciones | 8 | Una prueba limita la velocidad de la mano y comprueba que el arma vuelve a su sitio |
| Legibilidad | 8 | La retícula marca la dirección del disparo, y una prueba limita cuánto se separa la mira al disparar apuntando |
| Luz | 8; brazos y carabina 9 | Sol, probes y sombra propia; con sol y en sombra no se despegan del mapa |

### Tercera persona

| Criterio | Nota | Por qué |
|---|---|---|
| Malla | 7 | Es la de siempre, a petición; el casco de la clase pesada sigue grande y liso |
| Texturas | 8 | Seis tejidos se repiten encima de las originales y dan trama a dos metros |
| Materiales | 8 | Cuero, punto, sarga y pintura responden distinto; el color de equipo ya no brilla como neón |
| Deformación | 7 | Los pesos son los originales; no se han retocado articulación por articulación |
| Animaciones | 8 | Andar y correr en ocho direcciones de captura real; recarga y cambio con el mismo reloj que la primera persona |
| Transiciones | 8 | Mezcla con cuaterniones; `body-motion` mide saltos de los huesos y patinaje en 13 movimientos y tres clases |
| Legibilidad | 8 | Capucha, casco con máscara y casco cerrado se separan a 30 m, con el equipo visible por delante y por detrás |
| Luz | 8 | Oclusión propia en los pliegues; al sol y en sombra casan con los props |

## Comprobado

- Las 31 pruebas de `ctest` pasan, y `test-network.ps1 -Heist -Haneul` también: servidor, 10 bots y dos clientes sin gráficos acaban la partida con el mismo ganador. Hitboxes, velocidades, tiempos y red no cambian: en `src/sim` solo se añade el plató vacío, y `src/net` no se toca.
- 100 ms y 2 % de pérdida con dos clientes: ningún fotograma hacia atrás en el piloto ajeno ([RED.md](RED.md)).

## Pendiente

- **Rendimiento definitivo.** Una medida provisional en Haneul a 1440p, hecha antes de las siete armas de la última rama, dio unos 268 fps de media y 173-176 en el 1 % más lento; el ejecutable anterior, 267-269 y 136-165. Hay que repetirla con el ordenador libre.
- **Vídeos cortos**, incluido el de dos clientes a la vez: también con el ordenador libre.
- **Choque con `remake`.** La PR 7 movió allí la pose del arma y los cartuchos fuera del renderer. Estas ramas tocan lo mismo y habrá que conciliarlas.

## Por debajo del nivel AAA

- Malla y deformación de las tres clases: se mantienen a petición. Sin rostro ni pelo que mejorar, porque todas van cubiertas. La clase media tiene 85.545 triángulos de cerca, más de los 50.000 previstos.
- Sin variantes modulares de cabeza, torso y piernas.
- Correas, faldones y bolsas no se balancean por su cuenta.
- La sombra de contacto es una mancha suave por piloto, no una por cada pie.
- Los demás jugadores muestran las armas anteriores en tercera persona, no los modelos nuevos.
- Pistola con 12.308 triángulos y rayo con 17.855, por debajo de los 20.000 pedidos.
- En la carabina, el cargador nuevo entra en cuadro solo en su último tramo.
- Los sonidos nuevos de recarga están sincronizados por prueba automática, pero nadie los ha escuchado aún dentro de una partida.
- Una desconexión sin explicar en siete pasadas con pérdida ([RED.md](RED.md)).
