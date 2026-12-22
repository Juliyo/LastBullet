# Guía de estilo de Haneul

Estudio de estilo para un mapa original. De la referencia se toma el lenguaje
(luz, materiales, tipos de equipo, proporción de color); no se copian planos,
marcas, logotipos, murales ni rótulos.

## Fuentes: qué he visto y qué no

| Vídeo | Estado |
|---|---|
| `mIXBoh5NTr0`, guía de Seoul (66:35) | **Visto**: 1332 fotogramas, uno cada 3 s; revisado en hojas de contacto 1 de cada 7 |
| `D8jemx18Um8`, partida en PS5 (9:41) | **Visto**: 290 fotogramas, uno cada 2 s; revisado 1 de cada 6 |
| `P0MgIKoAG-Q`, partida T4 en PS5 (9:41) | **No visto**: YouTube devolvió «403 Forbidden» en dos intentos |

`Annnn` = fotograma de la guía, en el segundo (n−1)·3. `Bnnnn` = partida, en el
segundo (n−1)·2. El vídeo B es HDR y sin convertir se ve lavado: sirve para
formas y materiales, **no para medir color**. Los hexadecimales salen del vídeo
A, ya con su revelado y compresión: son color en pantalla, no albedo.
La guía lleva siempre rótulos, cámara del autor e interfaz; no hay fotogramas
totalmente limpios y he medido solo la zona central.

## Fotogramas elegidos (24)

A0043, A0064, A0155, A0309 (azotea verde del hospital) · A0078, A0092, A0141,
A0197 (interiores del hospital) · A0351, A0386 (clínica) · A0414, A0428 (azoteas
grises y terraza) · A0561, A0610 (viviendas) · A0638, A0701, A0743 (centro
comercial) · A0771, A0827, A0904 (jardín y panorámica) · A0862, A0911 (técnica) ·
A1037, A1051 (obra).

## Lo que se observa

### Luz
- Sol alto y duro de media mañana, sombras largas de borde nítido y casi azules (A0064, A0414, A1023).
- Cielo azul con cúmulos y bruma azulada que aclara la ciudad con la distancia (A0155, A0904).
- Interior claramente más oscuro que el exterior, con charcos de sol en el suelo junto al vidrio (A0351, A0141).
- Interiores: paneles rectangulares de luz blanca en falso techo modular (A0078, A0386); sala técnica casi monocroma azul con líneas de luz (A0862, A0911).
- Suelos con reflejo ancho y borroso de ventanas y luminarias (A0092, A0351).

### Paleta (pantalla)
| Uso | Hex medidos | Fotograma |
|---|---|---|
| Suelo de azotea verde, sol / sombra | `#ABC9B1` `#B6D4BE` / `#51879C` `#526764` | A0309, A0043 |
| Hormigón pintado blanco, sol / sombra | `#CAE8DD` `#D7E8F0` / `#919BAE` `#5C708B` | A0064, A0155, A0414 |
| Azul-cian de fachada | `#61B5C5` `#38A6C1` `#48C5DF` | A0064, A0701, A1240 |
| Azul profundo interior | `#0B6DA0` `#0E4774` `#153454` | A0092, A0197 |
| Amarillo de obra | `#D5AE10` | A1023 |
| Hormigón visto | `#C5C0BD` `#B4B5BE` `#4D4D4C` | A1072 |
| Pavimento terracota | `#D3B5B3` | A0771 |
| Vegetación | `#2B312C` `#3A3E36` | A0610, A0890 |
| Bruma y cielo | `#6E89AC` `#92ABC2` `#D4DEE6` | A1072 |

Dos tercios de la imagen son neutros fríos; el acento es **un color por
edificio**, en planos grandes, no confeti (A0064, A0701, A1023).

### Materiales
- Azotea: pintura impermeable verde, semibrillante, con parches de tono y roce (A0043, A0309).
- Paneles blancos de hormigón o chapa con junta marcada cada 1–3 m (A0414, A0638).
- Acero galvanizado en conductos, con reflejo ancho; aluminio pulido en remates (A0043, A0610).
- Vidrio oscuro desde fuera, con reflejo del cielo, y transparente desde dentro (A0064, A0197).
- Obra: hormigón áspero y polvoriento, pilares pintados, esperas de acero (A1037, A1051).
- Pavimento de jardín de piedra irregular rojiza; celosías blancas (A0771, A0827).

### Desgaste
Contenido: goteos bajo remates, manchas en suelos, desconchones pequeños. Los
edificios están en uso, no abandonados (A0309, A0414). Lo más sucio es la obra
(A1051).

### Props por zona
| Zona | Se ve | Fotogramas |
|---|---|---|
| Azotea técnica | conductos sobre patas, extractores eólicos en caseta, ventilador centrífugo, tuberías en haz, condensadoras, parabólicas, antenas, petos | A0043, A0309, A0414, A0638, B0085 |
| Hospital / clínica | bancadas, mostrador, turnero, carteles colgantes, macetas, carros, biombos, armarios de incendio, pasamanos | A0078, A0092, A0386, B0205 |
| Centro comercial | escaleras mecánicas, escaparates, papeleras, bancos, plantas, focos | A0701, A0743, B0133 |
| Viviendas | jardineras largas, árboles, contadores, sillas de plástico | A0561, A0484 |
| Técnica | armarios eléctricos, bandejas, tubos de techo, rejillas | A0862, A0911 |
| Obra | grúa, esperas, puntales, cables, escaleras de mano | A1023, A1037, A1051 |
| Jardín | bancos de madera, bordillos, arbustos con flor | A0771, A0827 |

### Densidad y composición
- Los props se pegan a paredes, petos y casetas; **el centro de paso queda vacío** (A0064, A0351, A1072).
- Grupos de 3–6 piezas conectadas por tubos o cables, separados por 10–20 m vacíos (A0414, A0974).
- Líneas largas (peto, conducto, tubería) que apuntan a la salida (A0043, A0197).
- Fondo de rascacielos claros más bajos y más altos que el jugador, y montes (A0428, A0904).

### Señalética
Hangul grande con inglés pequeño debajo; azul marino sobre amarillo o blanco,
pictograma en círculo (A0386 «창고 / Storage», A0092 «안내데스크»); turnero LED
(A0078); superficies pintadas a escala de edificio (A0064, A1240).

## Contraste con la hipótesis del encargo

| Hipótesis | Resultado |
|---|---|
| Rascacielos modernos | Sí, como fondo (A0904); las piezas jugables son bloques de 2–5 plantas |
| Vidrio, acero, hormigón | Sí |
| Piedra pulida | **Poca**: manda pintura, vinilo y hormigón; terrazo claro en B0157 |
| Mucha verticalidad | Sí |
| Azoteas con clima, conductos y antenas | Sí, es el rasgo dominante |
| Zonas en obras | Sí, amarillo dominante |
| Hangul y LED | Hangul sí; LED **escaso**: turneros y marcadores, no vallas de neón |
| Base neutra con acentos saturados | Sí, con un acento por edificio |

## Lo que supongo (no se puede medir en un vídeo)
- Altura del sol ≈ 45–50°, por la relación entre peto y sombra (A0064).
- Rugosidad ≈ 0,35–0,5 en suelo verde y vinilo; 0,8 en hormigón.
- El azul de las sombras es luz de cielo más etalonaje, en proporción desconocida.
- Metros de juntas y props: por comparación con personajes.

## Decisiones para Haneul
1. **Hora y clima**: media mañana despejada, sol a 48°, cúmulos, bruma azul.
2. **Un acento por edificio**, que también orienta al jugador.
3. Suelo verde solo en azoteas; centros de paso vacíos.
4. Marcas propias: Haneul (하늘), y negocios inventados. Nada de Tristan ni del
   concurso original; tampoco su estadio ni su público alrededor de la ciudad.
5. LED puntual: turnero, directorio y un panel por zona.
