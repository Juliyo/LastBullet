# Fase 2: zonas del mapa y auditoría del renderer

Medidas: 1 m real ≈ 2,1 unidades del juego (el soldado mide 3,8 unidades). El
mapa ocupa 354 × 426 unidades (≈ 170 × 200 m) y cada planta, 9,5 unidades.
Las vistas de control están en `tools/haneul_views.txt`: 4 a la altura del
jugador y una general por zona, más dos del conjunto.

## Zonas

| Zona | Qué es | Historia | Punto focal | Acento | Debe quedar despejado |
|---|---|---|---|---|---|
| Norte | **Galerías Haneul** (하늘 갤러리) y su invernadero | Centro comercial recién abierto, con las tiendas a medio montar | La cubierta de vidrio y el jardín interior | turquesa `#1FA3B5` | eje mostrador–invernadero, tres puertas del este, rampa central, aro de tirolinas |
| Oeste | **Patio Dalbit** (달빛 마당), viviendas y galerías hanok | Vecinos que cuidan un patio antiguo entre bloques nuevos | El árbol del patio | teja `#B4533F` | centro del patio, pórticos, cruces de las pasarelas |
| Este | **Haedal Data** (해달 데이터), servidores y parque de refrigeración | La sala que mueve la ciudad: tubos, bandejas y zumbido | Batería de enfriadoras amarillas | ocre `#D9A514` con interior añil | explanada, escaleras, líneas desde las casetas |
| Centro-sur | **Clínica Saebom** (새봄 의원) | Planta en servicio: turnos, camillas y salas de espera | Mostrador con el turnero | azul `#1463A5` | vestíbulo, pasillos, doble altura |
| Sur | **Taller Byeolmaru** (별마루 공방) y su café | Nave de fabricación compartida; en la torre, un café | Puente grúa de la nave, a triple altura | coral `#D8562B` | eje del puente ancho, centro de la nave |
| Centro | **La obra** (하늘 타워 공사) | Rascacielos parado en la planta 24 | La grúa torre | amarillo de obra `#E0AE12` | rampas, huecos, llegada de tirolinas |
| Puentes | Pasarelas entre azoteas | Conexión de servicio | El extremo de cada una | el de la zona de destino | todo el ancho útil |

## Auditoría del renderer (antes de tocarlo)

| Aspecto | Estado |
|---|---|
| Motor | raylib 6.2, OpenGL 3.3, GLSL 330, RTX 5080 (16 GB) |
| Color | Correcto: albedo a lineal (gamma 2,2), HDR RGBA16F, ACES y gamma al final, exposición adaptativa |
| Materiales | GGX y normal map en las piezas con textura; **los edificios se pintan con ruido procedural**, sin texturas |
| Ambiente | Dos colores (cielo y suelo), **iguales dentro que fuera**; sin entorno ni BRDF LUT |
| Reflejos | SSR a media resolución solo en suelos marcados; sin probes |
| Sombras | Un mapa de 4096 para todo el mapa (≈ 0,11 u/texel), PCF 5×5 |
| Post | Bloom, SSAO, haces, FXAA, viñeta; gradación fija en código |
| Dibujo | Descarte por cámara; instancing solo en Alameda; sin LOD |
| Carga GLB | `LoadGLTF` de raylib; en `assets.cpp` el proyecto reasigna mapas. El color de vértice lleva el acabado |
| Coste a 1440p (alto) | **1,3–1,8 ms** por fotograma con la GPU sincronizada; 11,1 ms es el objetivo |

## Lo que falta, por impacto frente a coste

| # | Mejora | Impacto | Coste | Decisión |
|---|---|---|---|---|
| 1 | Texturas PBR reales en edificios y suelo | muy alto | medio | sí |
| 2 | Luz indirecta que distinga dentro de fuera | muy alto | medio | volumen de probes trazado, ver DECISIONES |
| 3 | Entorno HDRI: difuso, especular prefiltrado, BRDF | alto | bajo | sí |
| 4 | Props con materiales y LOD | muy alto | alto | sí |
| 5 | Cascadas de sombra | alto | bajo | sí |
| 6 | Probes de reflexión por zona | alto | medio | sí |
| 7 | Decals: juntas, goteos, señalética | alto | medio | sí |
| 8 | MSAA para barandillas y cables | alto | bajo | sí |
| 9 | Gradación por LUT | medio | bajo | sí |
| 10 | Lightmaps en UV2 | bajo aquí | alto | no: ver DECISIONES |
