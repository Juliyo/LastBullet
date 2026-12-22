# Encargo del mapa definitivo (texto del usuario, 23-12-2026)

La maqueta (`tools/azoteas_layout.py`, 354 × 426 m) está aprobada: «Adelante. Vamos al mapa definitivo pero con las siguientes consideraciones».

Actúa como environment artist y programador gráfico sénior de un estudio AAA. La geometría del mapa ya está hecha: ahora toca modelar los props en Blender, colocarlos y conseguir que se vea fotorrealista en raylib, con el estilo del mapa Seoul de THE FINALS.

Usa lo que ya sabes del proyecto (rutas, formato, escala, renderer, cámara) y revisa el código actual antes de cambiarlo.

## AUTONOMÍA
Trabaja de principio a fin sin pedirme aprobación. Ante una duda, elige la opción más razonable, anótala en DECISIONES.md y continúa. Párate solo si vas a hacer algo destructivo o irreversible, o si un bloqueo impide todo avance.

## VÍDEOS DE REFERENCIA
- Principal (guía detallada del mapa): https://www.youtube.com/watch?v=mIXBoh5NTr0
- Secundario (gameplay en PS5, temporada 4): https://www.youtube.com/watch?v=P0MgIKoAG-Q
- Secundario (gameplay en PS5): https://www.youtube.com/watch?v=D8jemx18Um8

Si alguno falla o no muestra bien el mapa, busca otro de THE FINALS Seoul.

## OBJETIVO TÉCNICO
- 90 fps a 1440p en este equipo.
- Una sola iluminación fija: elige la hora y el clima que mejor encajen con los vídeos.

## RESTRICCIONES
- NO cambies la forma, la escala ni las colisiones de la geometría existente. Sí puedes asignarle materiales, añadir decals y crear un segundo canal UV para lightmaps.
- Trabaja sobre una copia del .blend, con los props en colecciones separadas. Si hay git, usa una rama y haz commits por fase.
- Inspírate en el estilo.
- No bloquees rutas, puertas, coberturas ni líneas de visión.
- No rompas la jugabilidad ni los sistemas que ya funcionan. Si hay objetos destruibles o móviles, no les hornees la luz: ilumínalos con probes.

## FASE 1: VÍDEO
1. Obtén los vídeos con yt-dlp, extrae fotogramas con ffmpeg (uno cada 2-3 s) y míralos como imágenes. Si no puedes acceder a ellos, usa capturas públicas del mapa y dilo claramente. No finjas haberlos visto.
2. Elige los 15-25 mejores, sin interfaz tapando ni desenfoque, y redacta GUIA_ESTILO.md citando el fotograma de cada conclusión: paleta (hex), iluminación, materiales, desgaste, props por zona, densidad, composición y señalética.
3. Separa lo que observas de lo que supones.

Hipótesis que debes contrastar: distrito coreano moderno de rascacielos; vidrio, acero, hormigón y piedra pulida; mucha verticalidad; azoteas con climatización, conductos y antenas; zonas en obras; rótulos en hangul correcto y pantallas LED; base neutra con acentos saturados.

## FASE 2: MAPA Y RENDERER
1. Haz capturas del mapa desde arriba y a la altura del jugador. Divídelo en zonas, con función, historia y punto focal para cada una, y marca lo que debe quedar despejado.
2. Audita el renderer: versión de raylib y OpenGL, shaders, sombras, espacio de color, carga de modelos y fps actuales.
3. Lista lo que falta, ordenado por impacto visual frente a coste.

## FASE 3: PLAN
Guarda en PLAN.md y continúa sin esperar:
- Tabla de props: nombre, zona, categoría (hero / medio / relleno / decal), dimensiones, material, triángulos, textura, instancias y prioridad.
- Plan del renderer y presupuesto por frame: draw calls, triángulos y VRAM.

## FASE 4: RENDERER EN RAYLIB
Implementa solo lo que falte, con captura antes/después y fps de cada paso:
1. Flujo lineal correcto: albedo de sRGB a lineal, iluminación en HDR (framebuffer de 16 bits float) y tonemapping ACES o AgX con gamma al final.
2. Shader PBR metallic/roughness (GGX) con normal map, AO y emisivo.
3. Iluminación ambiental desde un HDRI: irradiancia, especular prefiltrado y BRDF LUT.
4. Luz indirecta horneada en Cycles a lightmaps, usando el segundo canal UV. No sumes dos veces la luz directa del sol.
5. Sombras dinámicas del sol con shadow map y filtrado PCF, en cascadas si el tamaño del mapa lo exige.
6. Reflection probes horneadas por zona para vidrio, metal y suelos pulidos.
7. Bloom sutil, niebla por altura, gradación de color con LUT, antialiasing y SSAO si hay margen.
8. Frustum culling, instancing (DrawMeshInstanced), LODs, mipmaps y filtrado anisotrópico.

## FASE 5: ZONA DE MUESTRA
Termina UNA zona pequeña con calidad final, vista dentro del juego y no solo en Blender. Pásale el control de calidad de la fase 7 y corrígela hasta que lo supere. Después úsala como nivel mínimo del resto y continúa.

## FASE 6: PRODUCCIÓN
Modelado
- Medidas reales, siluetas claras y detalle funcional: juntas, tornillos, bisagras, cables, soportes.
- Biseles en las aristas visibles y weighted normals. Detalle fino en normal maps horneados.
- Kits modulares, trim sheets y atlas para reducir materiales y draw calls.
- LODs, pivotes lógicos, transformaciones aplicadas y colisiones simples.

Materiales
- Densidad de texel uniforme: 512 px/m de base y 1024 px/m en hero props, si cabe en VRAM.
- Metallic 0 o 1, sin negros ni blancos puros en albedo.
- Variación de rugosidad en todas las superficies y suciedad con causa: goteos, polvo en rincones, roce en zonas de paso.
- Rompe la repetición con variación macro, vertex color y decals.
- Texturas CC0 (ambientCG, Poly Haven), con registro de origen y licencia.

Exportación a raylib
- Hornea los nodos procedurales a texturas: no sobreviven a la exportación.
- GLB con modificadores aplicados, tangentes, los dos canales UV y textura ORM (AO, roughness, metallic).
- Máximo 65.535 vértices por malla: raylib usa índices de 16 bits. Divide las que lo superen.
- Comprueba en el código de la versión instalada qué mapas y canales carga del GLB, y carga a mano lo que ignore.
- Exporta las posiciones de los props a un archivo de datos (nombre, transformación, LOD, colisión) para instanciarlos. No los fusiones en una malla gigante.
- Verifica ejes, escala y orientación con un prop de prueba antes de exportar en masa.

Colocación
- Cada objeto debe tener un motivo para estar ahí. Agrupa de forma natural y deja espacios vacíos.
- Varía rotación, escala (±5 %) y variante. Nada debe flotar ni atravesar otra malla.
- Guía al jugador con luz y color.

## FASE 7: CONTROL DE CALIDAD
Al acabar cada zona, captura DESDE EL JUEGO 4 vistas a la altura del jugador y una general. Compáralas con los fotogramas y puntúa de 1 a 10 escala, materiales, iluminación, densidad, composición, estilo y legibilidad jugable. Enumera los 3 fallos más visibles, corrige lo que baje de 8 y repite, con un máximo de 4 rondas por zona. Si algo sigue por debajo, anótalo con honestidad y continúa.
Revisa también costuras de lightmap, normales invertidas, z-fighting, texturas perdidas, orden de transparencias, rutas bloqueadas y fps.

## ENTREGA
Mapa integrado en el juego, .blend organizado, script de exportación repetible, shaders comentados, guía de estilo, inventario de props, capturas, rendimiento, licencias, decisiones tomadas y limitaciones.

## FORMA DE TRABAJO
- No des nada por terminado sin haberlo visto renderizado en raylib.
- Si un prop no alcanza la calidad pedida, sustitúyelo por un asset con licencia adecuada y anótalo.
- Guarda el progreso en PROGRESO.md tras cada fase para poder retomarlo si la sesión se alarga.

Empieza ahora por la fase 1 y continúa hasta la entrega.
