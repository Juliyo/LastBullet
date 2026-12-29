# Decisiones sobre los personajes

| # | Decisión | Motivo |
|---|---|---|
| 1 | Las ramas se apilan sobre `haneul-aaa` | Es donde está el mapa actual; su PR sigue abierta |
| 2 | El encargo remite a las normas de «Recursos externos» de `CLAUDE.md`, y **ese fichero no existe** en ninguna rama. Se aplica lo más estricto: solo licencias que permitan redistribuir y modificar, cada una anotada en LICENCIAS.md, y nada extraído de otros juegos | Queda pendiente contrastarlo cuando aparezcan las normas |
| 3 | El visor y las capturas de la auditoría son el mismo código (`viewer.cpp`) | Así el antes y el después se miran con las mismas cámaras y los mismos tiempos |
| 4 | El visor maneja el estado del piloto, sin avanzar la simulación | Cada acción sale igual en cada captura |
| 5 | No se animan agacharse, deslizarse, trepar ni golpear | El juego no los tiene, y añadirlos cambiaría la jugabilidad |
| 6 | Arma piloto: la carabina de la clase media | Tiene cargador, cerrojo, gatillo y mira: obliga a resolver todas las piezas |
| 7 | Brazos y armas de primera persona generados con guiones propios (campos de distancia, retopología con QuadriFlow, horneado en Cycles) | Repetibles con un comando, sin licencias ajenas y con las piezas móviles separadas desde el origen |
| 8 | Los agarres los calcula un guion que cierra cada dedo contra la malla del arma y los guarda en `art/fp/ARMA.json` | Contacto real sin colocar quince articulaciones a mano, y se rehacen solos si cambia el arma |
| 9 | Las recargas van de 0 a 1 sobre el tiempo que ya tenía el juego | El encargo pide no tocar los tiempos |
| 10 | Con munición se cambia el cargador; en vacío cae solo y se tira de la palanca | Dos gestos distintos con la misma duración |
| 11 | El balanceo, el retraso al girar, el retroceso y el aterrizaje mueven el arma, nunca la cámara, y se apagan con «movimiento reducido» | Ningún movimiento marea y el punto de mira no miente |
| 12 | La retícula de la mira se dibuja en la dirección de la cámara, vista a través del cristal | Marca siempre dónde va el disparo, aunque el arma se mueva |
| 13 | Brazos y arma tienen mapa de sombras propio y buscan el sol más allá de la cabeza del jugador | El cuerpo propio está en el mapa de sombras general y dejaba el arma siempre a oscuras |
| 14 | Un relleno de luz suave, proporcional a la luz del sitio, solo para lo que se lleva en la mano | Sin él, los polímeros a contraluz se quedaban en negro |
| 15 | Inspeccionar con F, solo en el cliente; se interrumpe con cualquier otra acción | No añade estado de red ni retrasa el control |
| 16 | El arma anterior se guarda en 0,09 s dentro de los 0,25 s que ya duraba el cambio | Se ve el gesto sin alargar el cambio |
| 17 | Mientras se rehacen, las armas sin fichero en `art/fp` siguen con su modelo anterior | Cada rama de la pila deja el juego completo |
| 18 | Los personajes de tercera persona (`art/outfits`) se mantienen: malla, ropa y diseño. Se mejoran animación, materiales, texturas, luz y niveles de detalle | Petición expresa del 23-12-2026; sustituye lo que el encargo decía de rediseñarlos |
| 19 | Movimiento desde capturas reales del 100STYLE (CC BY 4.0) sobre el mismo esqueleto de 65 huesos; salto, caída, sprint y muerte siguen siendo de la Universal Animation Library (CC0) | El conjunto trae andar y correr en todas las direcciones con cadencia y peso reales; no exige iniciar sesión |
| 20 | Las recargas y el cambio de arma en tercera persona siguen el reloj del arsenal que ya viaja por la red; ningún dato nuevo | La mano llega al cargador, al cinturón y al cerrojo en el mismo momento que en primera persona |
| 21 | Los pies se fijan al suelo por la puntera; la prueba `body-motion` mide patinaje, saltos de los huesos y desvío del cañón en 13 movimientos y 3 clases | Lo que una captura suelta no enseña |
| 22 | El equipo que gana baila en la pantalla final, si está quieto | Encargo: celebración de final de partida; en Atraco los caídos se convierten en figuras, así que no hay animación de muerte |
| 23 | Las capturas de personajes se hacen en un plató vacío (`--viewer --stage`); Haneul queda para comprobar la luz | Petición del 23-12-2026: el mapa tapaba al piloto |
| 24 | Los GLB de los trajes no se tocan: la oclusión, el desgaste y los niveles de detalle van en un fichero aparte (`art/outfits/*.wear`) que usa sus mismos vértices | Mantener los personajes; el resultado se rehace con `tools/personajes/trajes.py` |
| 25 | Seis tejidos propios que se repiten (punto, sarga, ripstop, cordura, cuero, pintura) sobre las texturas de cada prenda | De cerca, las de 512 y 1024 se quedaban lisas; no hace falta rehacerlas ni gastar memoria en 2K por prenda |
| 26 | El color de equipo es tinte y no luz; el contorno del color del equipo solo aparece de lejos | De cerca parecía neón mojado; a 30 m sigue haciendo falta para leer al enemigo |
| 27 | La prueba con 100 ms y 2 % de pérdida se hace con un relé propio, `tools/red_lenta.py` | No toca la red del juego ni necesita permisos de administrador |
| 28 | El modo `--watch` en línea juega con un paseante propio (`Application::stroll`) | El bot necesita la simulación completa, que un cliente no tiene; antes la leía de una sesión que no era la suya |
| 29 | Francotirador con cerrojo manual y escopeta de palanca: la mano derecha trabaja el arma tras cada disparo, al compás del sonido que ya existía | Los tiempos de disparo no cambian; antes el arma se quedaba quieta mientras sonaba el mecanismo |
| 30 | Al apuntar, el gesto del cerrojo o la palanca se reduce al 12 % y la escopeta se sujeta 15 cm más lejos | La mira no se mueve de donde va el disparo y el antebrazo no la tapa |
| 31 | `LastBulletFirstPersonTests` comprueba que ninguna manga enseñe su final al inspeccionar o recargar | Se vio en una captura del francotirador; así no vuelve con otra arma |
| 32 | El lanzacohetes de primera persona tiene medida propia y un tambor de cinco cámaras que gira 72° por disparo | El modelo anterior era un tubo liso de 4.188 triángulos; los cinco cohetes de la regla se ven y se cuentan |
| 33 | La mira de la ametralladora va sobre la tapa, y la pistola se sujeta más lejos que en su tabla (`further`, `aimAhead`) | Tan cerca de la cámara, el alza de una y la corredera de la otra tapaban el centro; las tablas de encuadre no se tocan |
| 34 | El rayo curativo pasa por el mismo sistema que las armas, con pantalla viva y emisor que gira | Era la única herramienta sin manos propias; el haz nace ahora de su punta |
| 35 | Los sonidos de la recarga propia son piezas sueltas que saltan cuando la mano llega a cada una (`tools/armas/sonidos.py` saca los momentos del movimiento) | El sonido único de cada arma no cuadraba con los gestos nuevos. Los demás jugadores siguen oyendo el de siempre |
| 36 | El visor (`--viewer`) enseña también la pistola, el fusil y el rayo con un compañero al que curar | Son de los modos clásicos o necesitan a alguien delante |
