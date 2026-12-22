# Fase 3: plan

## Presupuesto por fotograma (1440p, calidad alta, RTX 5080)

| | Ahora | Tope |
|---|---|---|
| Fotograma completo | ≈ 4–7 ms con simulación | 11,1 ms (90 fps) |
| GPU, todo el render | 1,5 ms | 6,5 ms |
| Draw calls | ≈ 150 | 1.500 |
| Triángulos visibles | ≈ 1 M | 6 M |
| VRAM del mapa | ≈ 150 MB | 2 GB |

## Plan del renderer

1. **Texturas por capas.** Dos `sampler2DArray` de 2048² con mipmaps y
   compresión: `[albedo + rugosidad]` y `[normal xy + AO + altura]`. Edificios,
   suelo y props comparten la misma tabla, sin cambiar de material.
2. **Volumen de luz indirecta.** Rejilla de probes con irradiancia en seis
   direcciones, trazada por un programa propio sobre la misma geometría que
   usa la física. Los derrumbes la recalculan en segundo plano.
3. **Entorno.** HDRI CC0 para cielo, difuso y especular prefiltrado; probes de
   reflexión por zona, capturadas en el juego.
4. **Sombras** en tres cascadas; la lejana conserva su copia estática.
5. **Post**: MSAA 4×, SSAO aplicado sobre todo a la luz indirecta, niebla por
   altura, bloom, LUT de color.
6. **Props** instanciados con LOD y descarte por cámara.

## Tabla de props

Texturas: `T` = capas repetibles comunes; `S` = hoja de detalles horneada
(rejillas, tornillos, ventiladores); `R` = atlas de rótulos; `F` = follaje.
Triángulos en LOD0. Prioridad 1 = imprescindible.

| Prop | Zona | Categoría | Medidas (m) | Material | Tris | Tex. | Inst. | Prio. |
|---|---|---|---|---|---|---|---|---|
| Enfriadora de azotea | E, S | hero | 4,2×2,2×2,3 | chapa lacada | 6.000 | T S R | 8 | 1 |
| Ventilador centrífugo | E, N | hero | 2,4×2,2×2,4 | chapa, acero | 6.000 | T S | 4 | 1 |
| Grúa torre | Obra | hero | 40×32×2 | acero amarillo | 15.000 | T R | 1 | 1 |
| Árbol del patio | O | hero | 7×7×8 | corteza, hojas | 20.000 | F | 1 | 1 |
| Mostrador con turnero | Clínica | hero | 5×1,1×1,2 | laminado, LED | 3.000 | T R | 1 | 1 |
| Puente grúa | S | hero | 18×1×2 | acero | 5.000 | T R | 1 | 2 |
| Condensadora de 1 y 2 ventiladores | todas | medio | 0,95×0,4×0,8/1,4 | chapa | 1.600 | T S | 60 | 1 |
| Kit de conducto (recto, codo, T, boca, pata) | azoteas | medio | 0,8×0,8×2,4 | galvanizado | 300–900 | T | 120 | 1 |
| Extractor eólico con caseta | azoteas | medio | 0,9×0,9×1,5 | hormigón, aluminio | 2.200 | T | 24 | 1 |
| Kit de tuberías con soportes | azoteas, E | medio | haces de 3 m | acero, aislante | 400–900 | T | 80 | 1 |
| Antenas, parabólica y mástil | azoteas | medio | 0,9–6 | acero | 1.200 | T | 24 | 1 |
| Barandilla de tubo | bordes | medio | 2,4×1,1 | acero | 500 | T | 150 | 1 |
| Celosía de lamas | azoteas | medio | 2,4×2 | aluminio lacado | 600 | T | 30 | 2 |
| Cuadro eléctrico | E, obra | medio | 0,8×0,3×1,8 | chapa | 700 | T S R | 24 | 1 |
| Armario de servidores | E | medio | 0,6×1×2 | chapa, LED | 900 | T S R | 40 | 1 |
| Bandeja de cables y tubos de techo | E, S | medio | 3×0,4 | galvanizado | 500 | T | 60 | 2 |
| Bancada de espera | Clínica | medio | 2,4×0,6×0,85 | vinilo, acero | 2.400 | T | 14 | 1 |
| Camilla y biombo | Clínica | medio | 2×0,8×0,9 | acero, tela | 2.500 | T | 10 | 2 |
| Banco de madera | O, N | medio | 1,8×0,6×0,8 | madera, fundición | 1.200 | T | 16 | 1 |
| Jardinera recta y con asiento | O, N, E | medio | 3×0,9×0,6 | hormigón | 400 | T F | 30 | 1 |
| Arbustos y plantas (4) | O, N, E | relleno | 0,5–1,5 | follaje | 1.500 | F | 120 | 1 |
| Árbol joven (2) | O, N, E | medio | 4–6 | follaje | 8.000 | F | 14 | 1 |
| Expositor, mesa, estantería, maniquí | N | medio | 1–2,4 | laminado, vidrio | 1.500 | T R | 40 | 1 |
| Mesa y silla de café | S, N | relleno | 0,7 | madera, acero | 1.200 | T | 40 | 2 |
| Banco de trabajo, taladro, estantería | S | medio | 2×0,8 | acero, madera | 2.500 | T S | 20 | 1 |
| Palé, sacos, tubos, bobina | obra, S | medio | 1,2×1 | madera, papel | 900 | T | 40 | 1 |
| Andamio | obra | medio | 2,5×1,2×2 | acero | 1.500 | T | 14 | 1 |
| Esperas de acero | obra | relleno | 0,8×0,8×1 | acero oxidado | 900 | T | 30 | 1 |
| Puntal y valla de obra | obra | relleno | 3; 2×1,1 | acero | 500 | T R | 50 | 1 |
| Hormigonera, contenedor, generador | obra | medio | 1,5–6 | chapa | 3.000 | T S R | 6 | 2 |
| Papelera, extintor, cubo, cono, caja | todas | relleno | 0,3–1 | varios | 500 | T R | 120 | 1 |
| Luminarias (panel, lineal, foco, farola) | todas | relleno | 0,6–4 | aluminio, emisor | 200 | T | 200 | 1 |
| Rótulos hangul y pantallas LED | todas | decal/medio | 1–8 | aluminio, emisor | 100–400 | R | 40 | 1 |
| Líneas, flechas, pisadas, manchas | todas | decal | 0,3–6 | pintura, suciedad | 2 | R | 400 | 1 |

## Orden de trabajo
Renderer → muestra (azotea técnica del norte y calle de las galerías) → props
por zona → colocación → control de calidad → integración, pruebas y entrega.
