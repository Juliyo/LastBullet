# Prueba con dos clientes y red lenta

Servidor dedicado, Haneul, Atraco, 4 bots y dos clientes en este ordenador, a
través de `tools/red_lenta.py`. Alfa juega con comandos normales (anda, esprinta,
salta, gira, apunta, dispara y recarga); Beta lo mira desde fuera.

    LastBulletServer --port 41000 --bots 4 --map haneul --heist --wait-for 2
    python tools/red_lenta.py 41001 41000 100 2
    LastBullet --name Alfa --connect 127.0.0.1:41001 --watch 30
    LASTBULLET_FOLLOW=1 LastBullet --name Beta --connect 127.0.0.1:41001 --watch 30

Cambio de velocidad del piloto entre un fotograma y el siguiente, tal como se
dibuja, en unidades por segundo, durante unos 25 s:

| Quién mira | Red | Mediana | 95 % | 99 % | 99,9 % | Máximo | Fotogramas hacia atrás |
|---|---|---|---|---|---|---|---|
| Beta, a Alfa | limpia | 0,00 | 0,47 | 1,23 | 2,17 | 5,84 | 0 |
| Beta, a Alfa | 100 ms, 2 % | 0,02 | 0,73 | 1,65 | 5,40 | 8,44 | 0 |
| Alfa, a sí mismo | limpia | 0,01 | 0,57 | 1,44 | 3,77 | 6,81 | 1 |
| Alfa, a sí mismo | 100 ms, 2 % | 0,02 | 0,77 | 1,70 | 4,97 | 12,60 | 0 |

Con pérdida, uno de cada mil fotogramas corrige con más fuerza que con la red
limpia; los demás se mueven casi igual.

## Sin resolver

En una de las siete pasadas con gráficos y pérdida, los dos clientes dejaron de
recibir datos a los pocos segundos y salieron con «Sin respuesta». Ocurrió
grabando vídeo con el ordenador ocupado. No se ha repetido en las seis
restantes ni en doce conexiones sin gráficos de 45 s, y no se sabe si calló el
servidor o el relé, que desde entonces anota el tráfico. La lógica de red no se
ha tocado.
