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
| 24 | *Retirada, ver la 61.* 160 grietas nuevas como mucho por edificio y análisis | Un tirón de 60 ms al caer la nave; además caen piezas mayores |
| 25 | Dos escalones fijos junto a las plataformas del noreste | Se bajaba de su cubierta, pero no se volvía a subir |
| 26 | La luz indirecta se aclara en las sombras profundas | No es física, pero en un juego no puede haber salas donde no se vea a nadie |
| 27 | Los puntos de paso de las escaleras suben 2,4 como mucho | Los bots descartan lo que esté a más de 3,55 por encima: se quedaban al pie de las 40 escaleras. Hay una prueba que lo vigila |
| 28 | Los bots comprueban los atajos con el cuerpo entero, saltan piezas bajas y salen de un vaivén a los 6 s | Chocaban con los puntales de la obra, en pie o caídos |
| 29 | Los conjuntos que rellenan el centro de las salas miden menos de 1,25 m | Los altos cerraban la vista y quitaban la amplitud pedida; los tabiques no se tocan porque la geometría está aprobada |
| 30 | **Mapas propios horneados por prop** (normales, cantos, cavidad, óxido y oclusión) además de las capas comunes; corrige la 8 | Con capas comunes la densidad era uniforme, pero ningún prop se desgastaba por sus cantos ni guardaba suciedad en sus juntas |
| 31 | El modelo de alto detalle no se guarda: el bisel, las soldaduras, los golpes y los tornillos se hornean desde el propio script | Todo se rehace con un comando y no hay ficheros .blend que mantener por duplicado |
| 32 | Nueve capas dibujadas por programa (`procedural.py`): galvanizado, pintura en polvo, plástico, tejido, corcho, granito liso, cartón, corteza y aletas | Ninguna foto CC0 las daba limpias y sin juntas |
| 33 | Oclusión de pantalla por horizontes en vez de la anterior | Une mejor los muebles con el suelo por el mismo coste |
| 34 | Las lámparas de los props alumbran de verdad: 128 como mucho, repartidas en una rejilla, sin sombra propia | Era la primera limitación de la entrega anterior. Una sombra por lámpara no cabe en el presupuesto |
| 35 | Marcos, junquillos, rodapiés y marcos de puerta los genera el juego sobre cada losa | Se rompen con su trozo de pared sin añadir un solo prop ni un choque nuevo |
| 36 | Interiores simulados tras las ventanas de la ciudad y de la torre | La fachada plana era lo que más delataba el fondo |
| 37 | Las marcas de uso, los enchufes, las rejillas y las tapas de registro salen de dos láminas (`marks.py`) que coloca el shader; no son calcomanías | Cubren todas las superficies sin draw calls, y desaparecen con la losa cuando se rompe |
| 38 | Se retira el prop `stain` | Parecía serrín; lo sustituyen las marcas anteriores |
| 39 | Tres variantes de los props más repetidos, elegidas por su posición | Siempre sale la misma en el mismo sitio y no hay dos iguales seguidas |
| 40 | Los choques de cada prop conservan el tamaño que tenían antes de rehacerlo (`ROOM` en `dress.py`) | El encargo pide no tocar los choques, y así un asa o un cable no cierran un paso |
| 41 | El taladro, el generador y el extintor, marcados SUSTITUIR, se han modelado en vez de usar un escaneo | Pasaron la revisión dentro de las cuatro rondas; no hizo falta importar nada |
| 42 | Tres props nuevos, una alfombra en dos colores y un felpudo, y solo tras rehacer los flojos | Agrupan los muebles de las salas y marcan las entradas |
| 43 | La sombra pierde un 28 % de su azul | Las calles en sombra se veían de noche; no es física, es la misma concesión que la 26 |
| 44 | La planta baja de la obra se ilumina con focos y campanas cálidas más potentes | Era la zona más gris, y así cada luz tiene un origen visible |
| 45 | Las láminas de rótulos y pantallas se dibujan a cuatro veces su tamaño y se guardan a 2048 | A 1024 los bordes de letras y flechas se veían dentados de cerca |
| 46 | El horno de texturas mira cada cara desde doce puntos como poco, seis de ellos fijos junto a las esquinas | Con menos, una cara medio tapada se daba por invisible y desaparecía |
| 47 | El hueco de la obra es un pozo cerrado: cinco plantas de pared con su canto amarillo, que se pierden en negro | Pedido por el usuario. Antes no se dibujaban sus paredes y se veía la calle a través. La caída y el choque no cambian |
| 48 | El puente cubierto de la clínica es de acero: dos celosías con tablero y techo de madera, apoyadas solo en sus extremos | Pedido por el usuario. El tablero era una caja fija que no caía nunca |
| 49 | Una pieza a la altura del suelo solo se ancla donde hay suelo debajo | Sin esto, el tablero quedaba sujeto al vacío en toda su longitud |
| 50 | En el puente, una carga abre un agujero, tres a lo ancho lo derriban y una al pie de los postes puede bastar, porque cae el tejado encima | Probado con 21 combinaciones de punto y de corte: cae en 20. Se eligió ese grosor de acero porque aguanta su peso con margen (75 % de carga) |
| 51 | La madera no lleva marcas de obra ni sumideros | Salía un desagüe pintado sobre las tablas del puente |
| 52 | La puerta de la clínica se alinea con el eje del puente | Daba contra un poste, y los bots no podían usar el puente |
| 53 | Un bot aislado en un resto de escalera o de forjado salta a los 4 s al sitio cercano que sí tiene salida | Se quedaba quieto el resto de la partida |
| 54 | La caja, las bóvedas, los puntos de cobro y las fichas toman la silueta y los colores de THE FINALS, con modelos, emblema (una bala partida) y rótulos propios | Pedido por el usuario. No se ha usado ningún archivo ni logotipo del juego: solo vídeos como referencia |
| 55 | El punto de cobro pasa de 1,38 a 2 m de alto, y su choque con él | En la referencia es un armario más alto que una persona. Se rehizo la colocación en los dos mapas y se comprobaron las rutas |
| 56 | La bóveda vacía se ve abierta y suelta monedas al salir la caja; el emblema del cobro es ámbar en reposo, verde cuando espera una caja y del color del equipo que cobra | Dice de lejos qué está en juego |
| 57 | La ficha es una estatuilla de una pieza del traje de cada clase, en el color de su equipo, y se queda de pie | Tumbada solo se veía la base. El golpe la balancea y, si se lanza, sigue dando vueltas en el aire |
| 58 | Las cuatro piezas salen de un solo programa (`heist.py`) para Haneul y Distrito | Distrito usa el mismo modelo sin mapas propios, porque su shader no los lee |
| 59 | Los niveles de detalle se llaman `rack_1`, `rack_2`; `rack2` es solo la variante | Diez ficheros servían para las dos cosas y uno pisaba al otro: esas variantes salían simplificadas de cerca |
| 60 | La exportación pregunta los nombres al catálogo y compone los mapas al final, una sola vez | Se saltaba 43 modelos, y siete copias a la vez agotaban la memoria |
| 61 | Se quita el tope de 160 grietas (24): los edificios vuelven a romperse como en la maqueta aprobada | Con el tope caía bastante menos: la clínica, 1.120 piezas en vez de 1.499; la nave, 578 en vez de 1.030 |
| 62 | La simulación de los edificios va en su propio hilo y la partida ve una copia, uno o dos pasos más tarde | Es lo que quita los tirones sin recortar la destrucción |
| 63 | El acero aguanta las explosiones un 55 % más que el hormigón, en vez de un 70 % | Al quitar el tope, el puente cubierto dejaba de caer en dos de los cuatro cortes de la prueba. Ahora cae en los 21 puntos probados, y por las ruinas se sigue pudiendo trepar |
| 64 | El objetivo pasa de 90 a 200 fps en una RTX 5080, a 1440p y calidad alta | Pedido por el usuario |
| 65 | Sincronización vertical normal, y un solo fotograma en cola | La adaptativa daba un tirón de 45 ms cada 6 s, y con varios en cola el movimiento temblaba. Se probaron también suavizar el reloj y un ritmo propio sin sincronizar: los dos medían peor |
| 66 | Los tirones se miden a pantalla completa, en primer plano y sincronizado | Con la ventana oculta no se veían |
