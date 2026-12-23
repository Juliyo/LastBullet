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
