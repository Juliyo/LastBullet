# Decisiones

| # | Decisión | Motivo |
|---|---|---|
| 1 | Se trabaja con dos de los tres vídeos | YouTube niega el tercero (403) y no hay por qué forzarlo |
| 2 | El «.blend original» no existe: la geometría sale de `tools/azoteas_layout.py` | Los edificios los construye el juego a partir de esa lista de losas. No se toca; los props van en un .blend nuevo, por colecciones |
| 3 | **Sin lightmaps**; la luz indirecta va en un volumen de probes | Todos los edificios son destructibles, y lo único fijo (el suelo) recibe la luz a través de ellos: una luz horneada en el suelo dejaría la sombra de un edificio que ya no está. El encargo pide probes para lo destructible |
| 4 | Las probes se trazan con un programa propio, no con Cycles | Cycles no exporta volúmenes de probes; el trazador usa la geometría de la física y sirve además para rehacer la luz tras un derrumbe |
| 5 | Media mañana despejada con bruma | Es la luz de los vídeos |
| 6 | Marcas, rótulos y murales inventados | Se toma el estilo, no la identidad de otro juego |
| 7 | Las letras coreanas las traza un programa propio (`hangul.py`) | Ninguna fuente coreana de Windows se puede redistribuir en texturas, y así no hizo falta descargar otra |
| 8 | Material por capas comunes en vez de textura única por prop | Densidad uniforme, una sola tabla de texturas y pocos draw calls |
| 9 | Reflejos: paso por pantalla y, donde no llega, el cielo ocultado por las probes; sin cubemaps por zona | Un cubemap fijo mostraría edificios ya derribados |
| 10 | BRDF ambiental analítico, tangentes por derivadas en el píxel | Sin LUT ni atributo extra: los fragmentos de una losa rota no tienen tangentes que guardar |
| 11 | MSAA solo en calidad alta; en las demás, FXAA | El coste en 1440p |
| 12 | Vegetación propia montada con hojas CC0 | Los árboles descargables pesan decenas de MB y su estilo no casaba |
| 13 | Ciudad lejana por procedimiento | 700 edificios en una sola malla, sin texturas nuevas |
| 14 | **Cambios de geometría** (mínimos, para no dejar rutas cortadas): vigas planas en las plantas de menos de 6 unidades; puertas en paños desde 5,4 en vez de 7,5; los dos núcleos de escalera del invernadero, 0,8 m hacia la fachada; sin el tabique de la planta 38 del anexo | Con ellos había salas y rellanos a los que ningún piloto podía llegar. No cambian volúmenes, alturas ni fachadas |
| 15 | Dos cuerdas de subida nuevas: galerías (calle → cubierta) y centro de datos (76 → 114) | Eran cubiertas de las que se bajaba pero a las que no se subía. Usan la mecánica que ya existía |
| 16 | Haneul ya no tiene gradas ni pantallas gigantes | El mapa es una ciudad abierta y esas piezas tapaban las vistas; quedan en Distrito |
| 17 | Los props chocan con cajas ocultas que forman parte del edificio y se rompen con él; pesan el 3,5 % de un bloque macizo | Con su peso macizo hundían cubiertas y casetas |
| 18 | El minimapa usa las ocho alturas reales de Haneul en vez de plantas de 8 en 8 | Las plantas miden 9,5 y la obra empieza a 71 |
| 19 | `Light.bin` (18 MB) va en el repositorio | Es la luz ya calculada; si el mapa cambia, el juego la rehace en unos 20 s |
| 20 | La maqueta deja de ser un mapa aparte | `LastBulletMaqueta` recorre ahora el Haneul definitivo |
| 21 | Los bots saltan hasta 2,35 unidades y cruzan grietas de una zancada al buscar camino | Es menos de lo que alcanza un salto (2,64); antes daban por cortadas cubiertas a las que sí se llega |
| 22 | El juego comprueba la malla de los bots al exportar y quita los enlaces que su física no permite | Los calculaba un programa aparte, que no ve todos los choques |
| 23 | Un bot que vigila un objetivo en una planta sin acceso lo cubre desde la suya | Se quedaba quieto al pie de la escalera caída |
| 24 | 160 grietas nuevas como mucho por edificio y análisis | Un tirón de 60 ms al caer la nave; además caen piezas mayores |
| 25 | Dos escalones fijos junto a las plataformas del noreste | Se bajaba de su cubierta, pero no se volvía a subir |
| 26 | La luz indirecta se aclara en las sombras profundas | No es física, pero en un juego no puede haber salas donde no se vea a nadie |
| 27 | Los puntos de paso de las escaleras suben 2,4 como mucho | Los bots descartan lo que esté a más de 3,55 por encima: se quedaban al pie de las 40 escaleras. Hay una prueba que lo vigila |
| 28 | Los bots comprueban los atajos con el cuerpo entero, saltan piezas bajas y salen de un vaivén a los 6 s | Chocaban con los puntales de la obra, en pie o caídos |
| 29 | Los conjuntos que rellenan el centro de las salas miden menos de 1,25 m | Los altos cerraban la vista y quitaban la amplitud pedida; los tabiques no se tocan porque la geometría está aprobada |
