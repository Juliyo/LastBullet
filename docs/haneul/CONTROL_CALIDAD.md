# Control de calidad

Cinco vistas por zona sacadas del juego (cuatro a la altura del jugador y una
general, [`tools/haneul_views.txt`](../../tools/haneul_views.txt)); se repiten con
`bash tools/haneul_shots.sh carpeta`. Las capturas finales están en [`capturas/`](capturas).

Las notas las pone quien ha hecho el mapa mirando sus propias capturas: sirven
para comparar una ronda con otra, no como opinión externa.

## Notas

De la primera ronda a la última (1–10).

| Zona | Escala | Materiales | Luz | Densidad | Composición | Estilo | Lectura |
|---|---|---|---|---|---|---|---|
| Norte (galerías e invernadero) | 9→9 | 7→9 | 7→9 | 6→8 | 8→9 | 7→9 | 8→9 |
| Oeste (viviendas y patio) | 9→9 | 7→8 | 8→9 | 5→8 | 8→9 | 7→9 | 8→9 |
| Este (centro de datos) | 9→9 | 7→8 | 5→8 | 5→8 | 7→8 | 6→9 | 7→8 |
| Clínica | 9→9 | 7→8 | 5→8 | 5→**7** | 7→8 | 6→8 | 8→9 |
| Sur (taller y café) | 9→9 | 6→8 | 5→**7** | 6→8 | 7→8 | 6→8 | 7→8 |
| Obra | 9→9 | 7→8 | 4→**6** | 7→8 | 8→9 | 8→9 | 7→8 |

## Rondas

| Ronda | Peores defectos | Arreglo |
|---|---|---|
| 1 | Interiores casi negros en obra, servidores y taller | Más respuesta de la luz indirecta en las sombras profundas |
| 1 | Cercos negros alrededor de pilares y puertas | La oclusión de pantalla ya no cuenta lo que está muy por delante |
| 1 | Salas vacías, sobre todo en la clínica | Conjuntos propios de cada edificio, todos bajos, en 97 vanos sin muebles |
| 2 | Armarios de servidores a la intemperie | Los muebles de pared exigen un techo encima |
| 2 | Manchas de borde duro en techos | Mezcla más suave entre las dos muestras de la textura |
| 2 | Pilares y núcleos con textura de hormigón roto | El canto de una losa sin romper lleva su acabado; los núcleos, el de su edificio |
| 3 | **Todos los props salían sin girar**: el fichero da radianes y el juego leía grados | Corregido. Rótulos, carteles, pantallas y maquinaria miran por fin donde deben |
| 4 | Planta de obra plana y apagada | 60 luces de tajo bajo los forjados |
| 4 | **Los bots no subían ninguna escalera** | Dos puntos de paso más por tramo: el del medio quedaba demasiado alto para ellos |
| 4 | Estanterías y carteles sueltos en azoteas | Los conjuntos del interior exigen también un techo encima |

## Por debajo de 8

- **Clínica, densidad (7).** Las plantas altas tienen paños largos de pared con poco más que un cartel. Más muebles estrechaban los pasos.
- **Taller, luz (7).** El hormigón visto de suelo, paredes y techo deja un interior gris; solo le dan color los muebles.
- **Obra, luz (6).** Bajo el forjado sigue en penumbra frente al sol de fuera. Las luces de tajo se ven encendidas, pero no iluminan a su alrededor.

## Comprobaciones

| Comprobación | Resultado |
|---|---|
| Edificios en pie solos durante 40 s | ninguno pierde piezas |
| Escaleras subidas a pie | 40 de 40 |
| Tirolinas, cuerdas y plataformas | 14 de 14 |
| Enlaces de la malla de los bots recorridos con un piloto | 48.884, ninguno atascado |
| Partida en red en Haneul | correcta |
| Partidas completas de bots, cuatro niveles | Haneul y Distrito, 8 de 8; en Haneul, 11 parones de más de 15 s, cuando antes de arreglar las escaleras eran 111 |
