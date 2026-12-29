# Encargo: pasada de calidad AAA

Make visuals look better.

El escenario ha mejorado, pero aún no tiene calidad profesional: hay props demasiado simples que parecen primitivas con textura. Quiero una pasada completa de calidad AAA. Prioriza calidad sobre cantidad: no añadas props nuevos hasta haber rehecho los flojos. Aquí el detalle ambicioso es lo que pido, no un exceso.

Trabaja de principio a fin sin pedirme aprobación. Anota las decisiones en DECISIONES.md y el estado de cada prop en PROPS.json. Párate solo ante algo destructivo o de pago, o si un bloqueo impide todo avance.

# SE MANTIENE
- La forma, escala y colisiones de la geometría original, la jugabilidad y las rutas despejadas.
- El estilo de GUIA_ESTILO.md (Seoul de THE FINALS), sin copiar assets ni marcas.
- 90 fps a 1440p en este equipo.
- Guarda una copia del estado actual antes de empezar.

# 1. AUDITORÍA
1. Captura desde el juego cada zona (4 vistas a la altura del jugador, posiciones de cámara fijas y guardadas) y cada prop por separado: 3/4, frontal, trasera y primer plano, con luz neutra y en wireframe.
2. Puntúa cada prop de 1 a 10 en silueta, detalle medio, detalle fino, materiales y credibilidad.
3. Clasifícalo: CONSERVAR, MEJORAR, REHACER o SUSTITUIR por un asset escaneado.
4. Ordena por impacto: tamaño en pantalla x repeticiones x lo flojo que es.
5. Determina cuánto del problema es modelado, cuánto materiales y cuánto iluminación o shader. Si el renderer falla, arréglalo primero: ningún modelo lucirá con mala luz.

# 2. HERRAMIENTAS
Comprueba qué hay instalado y usa lo que aporte calidad:
- Blender por scripts de Python versionados y repetibles. Si está disponible MCP for Blender (mcp-for-blender), úsalo para inspeccionar la escena en vivo.
- Poly Haven y ambientCG para texturas, HDRI y modelos escaneados.
- Material Maker para materiales procedurales, si puedes exportar por línea de comandos.
- Bake de high a low poly en Cycles.
- Generadores de imagen a 3D: solo para formas orgánicas o irregulares, solo si el hardware y la licencia lo permiten, y siempre con retopología, UVs y bake posteriores. Nunca para arquitectura ni hard surface.
Instala solo herramientas gratuitas de fuentes oficiales. Verifica y registra la licencia de todo asset externo en LICENCIAS.md.

# 3. ESTÁNDAR DE MODELADO
Antes de modelar cada prop, busca referencias del objeto REAL y escribe una ficha breve: medidas, piezas que lo forman, cómo se fabrica, cómo se une, cómo se ancla y dónde se desgasta. Modela a partir de la ficha, no de memoria.

Cada prop necesita tres niveles de detalle:
- Primario: silueta y proporciones reconocibles a 20 m.
- Secundario: paneles, marcos, patas, bisagras, tapas, rejillas, tubos. Con piezas separadas y grosor real.
- Terciario: tornillos, juntas, soldaduras, etiquetas, cables, abolladuras. En normal map o decals, salvo que afecte a la silueta.

Reglas:
- Ningún prop hero o medio puede ser una primitiva con textura.
- Modela high poly, low poly y bake (normal, AO, curvatura) en hero props. En los medios, malla con biseles, weighted normals y trim sheets.
- Biseles de ancho realista según el material: chapa 1-3 mm, plástico 2-5 mm, hormigón 5-20 mm. Exagéralos ligeramente si no se aprecian a la distancia de juego.
- Los objetos huecos deben tener interior y grosor. Las rejillas, profundidad. Los cables, caída y conexión en ambos extremos.
- Las curvas visibles no pueden mostrar facetas a la distancia de juego.
- Costuras UV en los hard edges, con margen suficiente para el bake. Comprueba que no haya artefactos.
- Presupuesto orientativo en LOD0: hero 15.000-40.000 triángulos, medio 3.000-12.000, relleno 300-2.000. Ajústalo a los fps medidos.
- Mínimo 3 variantes de los props más repetidos.

Ejemplo del nivel exigido, unidad exterior de aire acondicionado: carcasa de chapa plegada con juntas entre paneles, rejilla con varillas reales, ventilador de aspas curvas visible detrás, aletas del condensador en normal map, patas con tacos de goma, tuberías aisladas con cinta y abrazaderas, cable con prensaestopas, placa de datos en coreano, óxido en los tornillos y chorretones debajo del desagüe.
Aplica el mismo nivel de desglose a los demás props.

# 4. ESTÁNDAR DE MATERIALES
- Construye cada material por capas: base, variación de color, variación de rugosidad, desgaste en bordes (máscara de curvatura), suciedad en cavidades (máscara de AO), polvo en superficies horizontales y goteos por gravedad.
- La rugosidad debe variar de forma visible con luz rasante. Es lo que más diferencia un material profesional de uno plano.
- Desgaste contenido y con causa. No ensucies todo por igual: el estilo es urbano, cuidado y moderno.
- Escala de textura real: comprueba el tamaño de ladrillos, vetas y poros en metros.
- Vidrio con reflejo, tinte y grosor en el canto; interiores visibles o simulados detrás de las ventanas.
- Decals para romper superficies grandes: juntas, parches, señalización, manchas, pegatinas, grietas.

# 5. COMPOSICIÓN E ILUMINACIÓN
- Cada zona necesita un punto focal, un plano medio y un fondo. Refuerza la silueta contra el cielo.
- Resuelve los encuentros: la unión de pared con suelo, las bases de los props y las esquinas deben tener zócalos, sellados, suciedad o sombra de contacto.
- Agrupa los props como escenas de uso reales y deja zonas de descanso.
- Contraste entre luz cálida y fría, luces prácticas con origen visible, reflejos coherentes y exposición sin zonas quemadas ni negros aplastados.

# 6. ORDEN DE TRABAJO
1. Lleva a calidad final los 5 props de mayor impacto. Fijan el nivel del resto.
2. Continúa en lotes de 3 a 5 props, por orden de impacto. No hagas producción masiva con un único script genérico: cada prop merece su propio desarrollo.
3. Después, materiales de la arquitectura, decals, composición y luz, zona por zona.

Para cada prop: ficha, modelo, capturas en Blender, corrección, bake y materiales, exportación, captura dentro del juego. Recorta y amplía las capturas para juzgar el detalle, y compáralas junto a la referencia real.

Un prop está terminado cuando:
- Se reconoce solo por su silueta.
- Aguanta un primer plano a 1 m (hero) o 2 m (medio) sin parecer una primitiva.
- Tiene los tres niveles de detalle y rugosidad variable.
- Obtiene 8 o más en todos los criterios de la auditoría, con una frase que justifique cada nota.
Si no lo logra tras 4 rondas, sustitúyelo por un asset escaneado con licencia adecuada y anótalo.

# 7. ENTREGA
- Mapa integrado en el juego y todos los scripts repetibles.
- Comparativas antes/después con las mismas cámaras, por zona y por prop rehecho.
- PROPS.json con notas inicial y final, triángulos, texturas y LODs.
- Fps medios y 1 % más lento a 1440p en el peor punto del mapa.
- Lista honesta de lo que sigue por debajo del nivel AAA y qué haría falta para resolverlo.

La tarea no termina hasta que todos los props marcados MEJORAR, REHACER o SUSTITUIR estén resueltos. Empieza por la auditoría y continúa hasta la entrega.
