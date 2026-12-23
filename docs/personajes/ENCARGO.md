# Encargo

Resumen fiel de lo pedido el 23-12-2026, con los cambios que llegaron después.

## Cambios posteriores, que mandan sobre el resto

- Los personajes de tercera persona ya modelados se mantienen: solo mejoran animación, materiales, texturas, luz y niveles de detalle.
- Las capturas de animación se hacen en un mapa vacío.
- Sin pruebas de rendimiento mientras el ordenador se esté usando.
- Ramas separadas con PRs apiladas.

## Objetivo

Personajes a calidad AAA (texturizado, materiales y animaciones) para un shooter multijugador en primera persona al estilo de THE FINALS, coherente con la guía de estilo y el mapa actual.

**Se mantiene**: hitboxes, velocidades, tiempos de disparo y recarga, y la lógica de red; 90 fps a 1440p con la partida llena; las normas de recursos externos; inspiración en THE FINALS sin copiar nada suyo; copia del estado anterior.

1. **Auditoría** de primera y tercera persona, con notas de 1 a 10 en malla, texturas, materiales, deformación, animaciones, transiciones, legibilidad e integración con la luz.
2. **Primera persona** (máxima prioridad): brazos de 15.000-25.000 triángulos y armas de 20.000-40.000, texturas de 2K, piezas móviles separadas, campo de visión propio y luz del entorno. Por arma: sacar, guardar, reposo, disparo, dos recargas, apuntar e inspeccionar. Movimiento con muelles, sin mareo, y punto de mira fiel al disparo.
3. **Tercera persona**: clases reconocibles por la silueta a 30 m, equipo claro por delante y por detrás, 3 niveles de detalle, materiales distinguibles por su respuesta a la luz, locomoción en 8 direcciones desde captura de movimiento con licencia, acciones sincronizadas con la primera persona.
4. **Sistema de animación**: mezcla con cuaterniones, capas por huesos, aditivas, IK de manos y pies, movimiento secundario, skinning en GPU y menor frecuencia a distancia.
5. **Multijugador**: solo estado compacto por red; prueba con 100 ms y 2 % de pérdida; los fallos de red se documentan sin cambiar su lógica.
6. **Orden**: brazos y un arma; un personaje completo; prueba con dos clientes; resto de armas. Terminado significa 8 o más en todo, con una frase por nota; tras cuatro rondas, se anota con honestidad.
7. **Entrega**: integrado en el juego, `.blend` y guiones repetibles, visor, comparativas, vídeos cortos, fps medios y 1 % más lento, licencias y lista de lo que sigue por debajo del nivel AAA.
