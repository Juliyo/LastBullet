# LastBullet 3.3.0

LastBullet nació en 2017 como proyecto de último curso de Ingeniería Multimedia.
El equipo de Paradox Studios creó el juego, sus recursos, el motor gráfico,
la física de juego y la red. El proyecto original sigue en `Desarrollo/`.
La versión actual está en `src/` y mantiene las cuatro armas, el movimiento
con doble salto, la lógica difusa de los bots y el trazado de Landing.

## Jugar en Windows

Extrae **LastBullet-win64.zip** entero y abre **LastBullet.exe**. Necesitas
Windows de 64 bits con OpenGL 3.3. El ZIP lleva el servidor, los mapas,
el audio y los modelos. El juego admite ocho participantes entre humanos
y bots, o nueve en Atraco. [LEEME.txt](LEEME.txt) incluye los controles y los primeros pasos.

- **Landing** conserva las rutas y zonas del mapa original. Sus objetos se
  han remodelado en Blender respetando los pivotes y el tamaño de las piezas.
  Las juntas se ajustan al cargar, sin modificar el JSON de 2017. Cuando
  las siete salidas originales están ocupadas, un punto de reserva en
  la pasarela evita que dos pilotos aparezcan en el mismo sitio.
- **Vértice** es una estación de cinco niveles, de 0 a 32 m de altura, con
  diez rampas, seis impulsores turquesa y dos pares de portales violetas.
  Cuando atraviesas un portal, giras 180° y conservas la inclinación de
  la mirada. Mantén W para seguir avanzando. En pleno vuelo de un impulsor,
  **Espacio y una dirección** gastan el doble salto para cambiar de rumbo.
- **Distrito** es un barrio de 256 metros al anochecer, pensado para tres
  escuadras. Tiene tres rascacielos de cinco plantas con rampas exteriores,
  un mercado de dos pisos con una obra en la azotea, puentes, tirolinas,
  impulsores, una torre central y calles con coches y jardineras. Los
  tabiques marcados en rojo se rompen a tiros o de un cohete.
- **Haneul** es un barrio de azoteas de 170 por 200 metros en una gran ciudad
  coreana inventada, a media mañana, para cuatro escuadras: galerías comerciales
  con un patio de cristal al norte, viviendas y jardín al oeste, un centro de
  datos al este, una clínica y su anexo en medio, y un taller con cafetería al
  sur. En el centro sobresale un rascacielos en obras del que solo se juegan las
  dos plantas más altas, a las que se sube en tirolina. Todo se derrumba salvo
  las cubiertas del suelo; lo que cae por los huecos se pierde.
- En **Atraco** juegan escuadras de tres: tres en Distrito y cuatro en Haneul. Hay dos botines
  a la vez, **A** y **B**, en 18 cajas fuertes (29 en Haneul) repartidas a todas las alturas.
  Abre la caja con **E**, lleva el botín a una de sus dos estaciones y
  defiende la transferencia durante 35 segundos. Las rivales pueden robarla
  con E y cobrarla en tu lugar. Cada transferencia vale 10.000 $ y cada
  baja, 250 $. Quien lleva el botín no puede disparar, pero sí lanzarlo con
  el clic. A los compañeros abatidos se les reanima con E. Si cae la
  escuadra entera, pierde un 4 % de su dinero. Una caja que nadie abre en
  100 segundos se traslada a otro lugar. Gana la primera escuadra que llega
  al objetivo, 40.000 $ por defecto, o la que más tiene a los 10 minutos.
  **Mayús** esprinta; **Q** activa la especialidad, **1** saca el arma,
  **2**, **3** y **4** el artilugio, la granada y el escáner, **X** cambia de
  arma y **F** coge o suelta objetos.
- En **Clásico** recoges equipo. En **Arsenal** avanzas con cada baja,
  conservas tu progresión al reaparecer y los puntos de equipo dan munición.
- En **Núcleo** todos pelean por un reactor inestable. Llevarlo da un punto
  por segundo, 40 de vida al cogerlo y un blindaje que reduce a la mitad el
  daño, pero toda la sala ve dónde estás. A los 12 segundos explota contigo
  y con quien tengas cerca. Cada baja con el núcleo suma 5 puntos, te cura
  y lo enfría 7 segundos. Abatir al portador también da 5 puntos y
  cualquier otra baja, uno. Si cae al vacío, explota o nadie lo recoge en
  10 segundos, aparece en otro de los cinco puntos del mapa.
- En **Ajustes** puedes regular el campo de visión, el sonido y la calidad.
  Cámara fija reduce el movimiento. La calidad Ultra aplica supermuestreo
  hasta 4K. En el menú, **F8** muestra una partida de IA del mapa elegido.

Con `portable.txt`, el archivo de preferencias `lastbullet.cfg` se guarda
en la carpeta del juego. En desarrollo se usa `%LOCALAPPDATA%\LastBullet`.
Para compartir el juego envía el ZIP original.

## Partida con amigos

1. El anfitrión elige **Crear partida**, configura la ronda y pulsa
   **Abrir sala**. En la sala puede seleccionar su dirección y copiarla.
2. Los invitados eligen **Unirse a partida** y usan **Buscar** en la red
   local, o pegan la dirección del anfitrión con **Ctrl+V**. El cliente
   carga el mapa elegido por el anfitrión.
3. El anfitrión pulsa **Empezar**. Al llenarse la sala, los bots dejan
   espacio para los nuevos jugadores.

El puerto predeterminado es **UDP 25610**. Desde redes distintas podéis
usar una VPN privada compartida e introducir la IP de esa red. También
podéis conectar directamente si el anfitrión tiene el puerto accesible.
Usad todos la misma compilación. La 3.3 no conecta con versiones anteriores.

### Servidor dedicado

En PowerShell, desde la carpeta que contiene los ejecutables, este ejemplo
abre Vértice con tres bots y espera a dos jugadores antes de empezar.

```powershell
.\LastBulletServer.exe --map vertice --port 25610 --bots 3 --difficulty 2 --goal 20 --wait-for 2
```

Para jugar en el mismo ordenador que el servidor, abre otra consola y ejecuta

```powershell
.\LastBullet.exe --name Piloto --connect 127.0.0.1:25610
```

| Opción del servidor | Función |
| --- | --- |
| `--map landing`, `--map vertice`, `--map distrito` o `--map haneul` | Selecciona la arena. Por defecto se usa Landing. |
| `--arsenal`, `--core` o `--heist` | Activa Arsenal, Núcleo o Atraco, que se juega en Distrito o en Haneul. Por defecto se usa Clásico. |
| `--bots 0` a `--bots 8` | Plazas iniciales de IA. Fuera de Atraco el máximo es siete. |
| `--difficulty 0` a `--difficulty 3` | Fácil, Media, Difícil o Pesadilla. |
| `--goal 1` a `--goal 99` | Bajas para ganar. En Núcleo se multiplica por cinco y cuenta puntos. En Atraco cada punto vale 2.000 $. |
| `--wait-for N` | Espera entre uno y ocho humanos, o nueve en Atraco. `--lobby` espera al primero. |

## Arquitectura y desarrollo

La migración al ECS es incremental. Las monedas de Atraco y los cartuchos
expulsados por la escopeta se simulan en la capa de presentación; las reglas
de la partida siguen en la simulación autoritativa. Guías técnicas en inglés:

- [Arquitectura y responsabilidades de cada módulo](docs/architecture/overview.md)
- [Uso del ECS, consultas y ciclo de vida](docs/architecture/ecs.md)
- [Presentación: monedas, cartuchos y verificación visual](docs/architecture/presentation.md)
- [Instrucciones para agentes de programación](AGENTS.md)

En macOS, con los recursos preparados, `./scripts/compare-visuals.sh --base origin/remake`
compara las capturas de ambas secuencias con los cambios locales sin cambiar de rama.
Guarda las imágenes y el informe en una carpeta nueva dentro de `build/`.

## Compilar

En Windows, con PowerShell y Git, desde la raíz del proyecto

```powershell
.\scripts\build.ps1
.\scripts\build.ps1 -Package
```

El primer comando prepara Clang con llvm-mingw, Ninja y CMake en
`%LOCALAPPDATA%\LastBullet\tools`, compila en Release e inicia las pruebas.
El segundo hace lo mismo y además instala el juego en `dist/LastBullet/`
y crea `LastBullet-win64.zip` en la raíz. Puedes usar `-Build build-remake`
para compilar en un directorio distinto. El ZIP se construye a partir del
manifiesto de CMake para excluir capturas y preferencias locales. La suma
SHA-256 queda en `dist/LastBullet-win64.zip.sha256`. Basta con enviar el ZIP.

La primera compilación descarga las dependencias con CMake FetchContent y
obtiene los recursos de 2017 del [repositorio del equipo](https://github.com/emf31/LastBullet).
`scripts/import-media.ps1` crea la carpeta local `assets/`, el catálogo de
materiales y los siete clips procesados con LastBulletBake. También puedes
usar una copia local con `.\scripts\build.ps1 -Media D:\ruta\media`.

### macOS

Necesitas las herramientas de línea de comandos de Xcode (`xcode-select --install`),
Python 3, CMake 3.28 o posterior y Ninja (`brew install cmake ninja`).
Desde la raíz del proyecto:

```bash
./scripts/build.sh
./build/LastBullet
```

`build.sh` comprueba las herramientas, compila en Release con Apple Clang y
ejecuta las pruebas. La primera vez, `scripts/import-media.sh` guarda la copia
del repositorio original en `~/Library/Caches/LastBullet/original` y prepara
`assets/` con Python 3, `sips` y LastBulletBake. Para usar recursos locales o
cambiar la carpeta de compilación, usa `--media /ruta/media` o `--build build-mac`.

Con `./scripts/build.sh --package` se genera `LastBullet-macos.zip` para la
arquitectura del Mac y `dist/LastBullet-macos.zip.sha256`. Extrae el ZIP entero,
entra en la carpeta `LastBullet` y ejecuta `./LastBullet`. `--skip-tests` omite
las pruebas y `--fast` además reduce la compresión del ZIP.

### Linux y WSL

En Ubuntu 24.04, con GCC 13, Git, CMake 3.28 y Python 3 (con `python3-venv`):

```bash
./scripts/build.sh
./scripts/run-wsl.sh
```

`build.sh` compila en Release con GCC y ejecuta las pruebas. Si faltan Ninja, las
cabeceras de X11 y OpenGL, Pillow o las bibliotecas de PulseAudio, las descarga en
`~/.cache/LastBullet` sin usar `sudo`. Admite `--media`, `--build` y `--skip-tests`;
`--package` solo genera el ZIP de macOS.

En WSL 2 la ventana aparece en el escritorio de Windows gracias a WSLg. Mesa puede
elegir por defecto el renderizado por CPU (`llvmpipe`), así que `run-wsl.sh` pide el
controlador Direct3D 12 y la tarjeta NVIDIA. Para usar otra, define
`MESA_D3D12_DEFAULT_ADAPTER_NAME` con parte de su nombre. Las opciones del juego se
pasan tal cual, por ejemplo `./scripts/run-wsl.sh --map vertice --size 1600x900`.
WSLg no deja que un programa de Linux retenga el cursor, así que `run-wsl.sh` usa
`scripts/wsl-mouse.ps1` para hacerlo desde Windows mientras juegas.
Con `LASTBULLET_LOG=1` el registro indica la tarjeta en la línea `Renderer`.

### CLion y CMake

Abre la raíz del proyecto en CLion y activa uno de los perfiles de
`CMakePresets.json` en **Settings → Build, Execution, Deployment → CMake**:
`debug`, `relwithdebinfo` (optimizado con símbolos) o `release`. Cada perfil
usa Ninja y su propia carpeta `cmake-build-<perfil>`. No hace falta añadir
opciones de compilación en macOS. Desactiva los perfiles manuales que usen
la misma carpeta.

En macOS y Windows, si aún no tienes `assets/`, compila primero el objetivo
`prepare-assets`. Este compila LastBulletBake e importa los recursos originales.
Para usar una copia local, configura `-DLB_MEDIA_DIR=/ruta/media` en CMake.
Los recursos se comparten entre perfiles; solo repite el paso para regenerarlos.
Después ejecuta `LastBullet` con la raíz del proyecto como directorio de trabajo.

Desde la terminal, con CMake, Ninja y el compilador en el `PATH`:

```bash
cmake --preset relwithdebinfo
cmake --build --preset relwithdebinfo --target prepare-assets
cmake --build --preset relwithdebinfo
ctest --test-dir cmake-build-relwithdebinfo --output-on-failure -j 3
```

### Arte y presentación

Los modelos de `art/landing/`, `art/vertice/` y `art/distrito/` ya están exportados. Para
regenerarlos con Blender 4.5 desde la raíz del proyecto

```powershell
blender -b --factory-startup --python-exit-code 1 --python tools/build_props.py
blender -b --factory-startup --python-exit-code 1 --python tools/build_vertice.py
blender -b --factory-startup --python-exit-code 1 --python tools/build_distrito.py
```

Haneul se rehace entero con `.\scripts\export-haneul.ps1`: los edificios salen de
`tools/azoteas_layout.py`, los props de `tools/haneul/` y su colocación, de
`tools/haneul/dress.py`. La caja del botín, las bóvedas, los puntos de cobro y las
estatuillas de Atraco están en `tools/haneul/heist.py`, que las escribe para los dos
mapas. Con `-Blend` guarda además `build/Haneul.blend`, con los props por
colecciones. La guía de estilo, las licencias, las decisiones y las limitaciones
están en `docs/haneul/`.

Las escenas editables se guardan en `build/Landing.blend`,
`build/Vertice.blend` y `build/Distrito.blend`. Los planos de Vértice y
Distrito, sus colisiones y las conexiones de navegación se definen en
`tools/vertice_layout.py` y `tools/distrito_layout.py`. Puedes regenerar
solo los JSON con Python. Las modificaciones de geometría requieren
reexportar la escena de Blender. Los iconos de Windows se incluyen en
`art/icons/` y pueden regenerarse con `.\tools\build_icons.ps1`.

El renderizador OpenGL usa raylib, sombreado HDR, sombras, oclusión ambiental,
reflejos en pantalla y exposición automática. Las poses originales guían
quince segmentos articulados por piloto. Reposo, carrera y salto se mezclan
según la velocidad real, con zancada en la dirección del movimiento, apoyo
de los pies en las rampas e inclinación al girar, frenar y aterrizar. Brazos
y piernas usan cinemática inversa y los guantes se generan con metaballs.
La simulación avanza a 60 pasos por segundo y cada fotograma mezcla los dos
últimos estados, también los que llegan por red, para que los personajes se
muevan sin saltos ni imágenes dobles a cualquier frecuencia de pantalla.
Al morir, Bullet simula la caída localmente sin bloquear el paso de otros
jugadores.

### Verificación

```powershell
ctest --test-dir build --output-on-failure
.\build\LastBulletNavigationTests.exe --all
.\scripts\test-network.ps1 -WaitForPlayers
.\scripts\test-network.ps1 -WaitForPlayers -Vertice -Arsenal -Graphics
.\scripts\test-network.ps1 -WaitForPlayers -Vertice -Core
.\scripts\test-network.ps1 -WaitForPlayers -Heist
.\scripts\test-portable.ps1
```

En macOS, los equivalentes son:

```bash
ctest --test-dir build --output-on-failure
./build/LastBulletNavigationTests --all
./scripts/test-network.sh --wait-for-players
./scripts/test-network.sh --wait-for-players --vertice --arsenal --graphics
./scripts/test-network.sh --wait-for-players --vertice --core
./scripts/test-network.sh --wait-for-players --heist
./scripts/test-network.sh --wait-for-players --heist --haneul
./scripts/test-portable.sh  # después de --package; añade --quick para probar solo Atraco
```

El primer comando cubre la simulación, el servidor, las tres escenas OpenGL,
los impulsos, los portales, la física de los cuerpos y las rutas de los
bots. También juega partidas completas de Atraco y mide la suavidad del
movimiento. Incluye salas de ocho y nueve pilotos que comprueban la sustitución de
bots por invitados, el aviso de sala llena y la entrada con la ronda en curso.
La prueba `--all` recorre todos los pares de destinos donde puede detenerse
un bot en Vértice. También simula la vuelta al recorrido desde cornisas,
techos y barandillas en Clásico y Arsenal.

Las pruebas de red arrancan un servidor dedicado con dos clientes locales.
Con `-Graphics` lanzan el juego y verifican que ambos entran en la misma ronda.

Después de compilar con `-Package`, `test-portable.ps1` comprueba la suma
del ZIP y lo extrae fuera del proyecto. Usa exclusivamente los ejecutables
extraídos para jugar con dos clientes y un servidor en cada mapa y modo.

`.\build\LastBullet.exe --viewer` abre el visor de personajes: cada clase y arma en
primera y tercera persona, todas sus acciones, cámara orbital y velocidad ajustable.
Con `--stage` lo hace en un plató vacío, con zona al sol, techo para la sombra y escalones;
con `--character-shots CARPETA` guarda hojas de contacto de cada acción y termina.
Decisiones, licencias y estado de cada elemento, en `docs/personajes/`.

**F10** muestra los FPS, el 1 % low (la media del 1 % de fotogramas más lentos de los
últimos 1000) y una gráfica con los milisegundos de cada fotograma; los tirones, que
tardan más del doble de lo habitual, salen en rojo. `LASTBULLET_FPS=1` lo activa al arrancar.

**F3** muestra datos de depuración y **F12** guarda la vista y su cámara en
`screenshots.txt`. Puedes reproducir cámaras con `LASTBULLET_CAM` y
`--shots`. Para grabar las demos en MP4 a 60 fps necesitas Python 3 y FFmpeg
con libx264 y AAC.

```powershell
.\build\LastBullet.exe --map vertice --shots build\capturas --size 1920x1080
python tools/record_demo.py --map landing
python tools/record_demo.py --map vertice
python tools/record_demo.py --map distrito
```

## Créditos

Los mapas de la Tierra, sus nubes, luces nocturnas y la Luna proceden de
[Solar System Scope](https://www.solarsystemscope.com/textures/) y se
distribuyen bajo [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).
[Créditos del cielo](art/orbit/CREDITOS.txt) recoge los archivos y el
tratamiento en el renderizador. En el paquete, `licenses/` contiene las
licencias de Bullet, raylib, GLFW, ENet y nlohmann/json. Las de las fuentes
se encuentran en `assets/ui/`.

Parte de los movimientos de los pilotos (`art/tp/`) procede de
[The 100STYLE Dataset](https://zenodo.org/record/8127870), de Ian Mason, bajo
[CC BY 4.0](https://creativecommons.org/licenses/by/4.0/), adaptada al esqueleto del
juego; el resto, de la Universal Animation Library de
[Quaternius](https://quaternius.com) (CC0). Detalle en `art/tp/LICENCIA.txt`.

Los props de las calles de Distrito (`art/props/`) son CC0 (dominio
público): barriles, cajas, bolsas, generadores y demás de
[Poly Haven](https://polyhaven.com), y los coches de
[KayKit City Builder Bits](https://kaylousberg.itch.io/city-builder-bits) de
Kay Lousberg. `tools/import_props.py` los convierte desde `build/packs/` y
`tools/distrito_layout.py` los reparte junto a contenedores, quioscos y
jardineras.

Su colisión no se ajusta a mano. `LastBulletColliders`
(`tools/bake_colliders.cpp`) descompone la malla de cada `.glb` de
`art/props/` y `art/trees/` en piezas convexas con V-HACD, que viene con las fuentes de
Bullet, y las guarda en `art/colliders/<modelo>.json`. Cada compilación
vuelve a ajustar solo los modelos que han cambiado, así que basta con añadir
o editar un modelo. El servidor y el cliente colocan esas piezas igual que se
dibuja el modelo. Con F3 se ven sobre la escena.

El esqueleto y las animaciones de la ropa de Atraco vienen de la
[Universal Animation Library](https://quaternius.itch.io/universal-animation-library)
de Quaternius (CC0), guardada en `third_party/quaternius-ual/`.
`tools/rig_outfits.py` ajusta sus 65 huesos a la ropa de cada clase, le pasa
los pesos del maniquí y empaqueta los clips en `art/anim/`. En el juego el
cuerpo se mueve con esos clips; el arma y los guantes van donde los pone la
pose de juego y los brazos llegan a ellos sin estirarse.

Las armas (`art/arsenal/`) son propias: `tools/build_arsenal.py` modela en
Blender la pistola, el fusil, el francotirador, la escopeta y la ametralladora
rotativa. El lanzacohetes sigue siendo el modelo de 2017.
`build_arsenal.py` también modela el lanzacohetes, la pistola curativa de la
clase media y el bote de la cúpula; `tools/build_classgear.py`, las piezas que
distinguen a las clases (blindaje del pesado, botiquín del medio, bufanda y
antena del ligero).

La voz del presentador (`art/sounds/announcer/`, en inglés) se genera con
`tools/make_announcer.py` usando Chatterbox (MIT, Resemble AI), que toma como
referencia el locutor del Voiceover Pack de Kenney (CC0, kenney.nl). El juego
le añade la megafonía del estadio al cargarla.

El público (`art/sounds/crowd/`) sale de grabaciones CC0 de BigSoundBank
(bigsoundbank.com: aplausos de 300 y 600 personas, gritos de adolescentes y una
multitud de 50 a 60 personas), mezcladas con `tools/make_crowd.py`. El "oooh"
sigue sintetizado en `src/client/soundforge.cpp`.
