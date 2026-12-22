# Decisiones

| # | Decisión | Motivo |
|---|---|---|
| 1 | Se trabaja con dos de los tres vídeos | YouTube niega el tercero (403) y no hay por qué forzarlo |
| 2 | El «.blend original» no existe: la geometría sale de `tools/azoteas_layout.py` | Los edificios los construye el juego a partir de esa lista de losas. No se toca; los props van en un .blend nuevo, por colecciones |
| 3 | **Sin lightmaps**; la luz indirecta va en un volumen de probes | Todos los edificios son destructibles, y lo único fijo (el suelo) recibe la luz a través de ellos: una luz horneada en el suelo dejaría la sombra de un edificio que ya no está. El encargo pide probes para lo destructible |
| 4 | Las probes se trazan con un programa propio, no con Cycles | Cycles no exporta volúmenes de probes; el trazador usa la geometría de la física y sirve además para rehacer la luz tras un derrumbe |
| 5 | Media mañana despejada con bruma | Es la luz de los vídeos |
| 6 | Marcas, rótulos y murales inventados | Se toma el estilo, no la identidad de otro juego |
| 7 | Hangul dibujado con una fuente libre (OFL) | Las de Windows no se pueden redistribuir en texturas con seguridad |
| 8 | Material por capas comunes en vez de textura única por prop | Densidad uniforme, una sola tabla de texturas y pocos draw calls |
