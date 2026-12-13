# LastBullet
#This game was made during last year of Multimedia Engineering degree. We did all the content, including assets, graphic engine, game engine and network engine.

## LastBullet 3.0 (remake moderno)

El código de 2017 sigue intacto en `Desarrollo/`. El remake vive en `src/` y usa
el mismo mapa (`landing.json` exportado de Unity), los mismos modelos, texturas,
animaciones y sonidos, la misma lógica difusa de los bots y las cuatro armas
originales: pistola, fusil de asalto, francotirador y lanzacohetes.

### Compilar

Requisitos: Windows 10/11, PowerShell y git. El resto se descarga solo.

```powershell
.\scripts\build.ps1            # instala clang + CMake + Ninja, compila, importa media y pasa tests
.\scripts\build.ps1 -Package   # además genera LastBullet-win64.zip
```

`scripts\tools.ps1` instala llvm-mingw (clang), CMake y Ninja en
`%LOCALAPPDATA%\LastBullet\tools`. Las dependencias (raylib, Bullet, ENet,
nlohmann/json) se descargan con CMake FetchContent.

La primera compilación ejecuta `scripts\import-media.ps1`, que descarga la
carpeta `media` original del repositorio del equipo
([emf31/LastBullet](https://github.com/emf31/LastBullet)) y genera `assets/`
(texturas redimensionadas, catálogo de materiales `models.json`, animaciones del
soldado horneadas con `LastBulletBake`). Con una copia local:
`.\scripts\import-media.ps1 -Media D:\ruta\media`.

### Jugar

* **Jugar con IA**: partida local contra 1-7 bots (Fácil, Media, Difícil, Pesadilla).
* **Crear partida**: abre una sala en el puerto UDP 25610. Los bots ceden su
  plaza cuando entra un jugador.
* **Unirse a partida**: IP o nombre de equipo (`192.168.1.20`, `amigo-pc:25610`)
  o búsqueda automática en la LAN.

Para jugar por Internet, quien crea la partida debe abrir/redirigir el puerto
**UDP 25610** en su router, o usar una VPN de red local (Tailscale, ZeroTier,
Radmin VPN) y compartir la IP de la VPN.

Servidor dedicado sin gráficos:

```powershell
build\LastBulletServer.exe --port 25610 --bots 3 --difficulty 2 --goal 20 [--lobby]
```

Controles: WASD mover, Espacio saltar (doble salto), clic izquierdo disparar,
clic derecho apuntar, R recargar, 1-4 o rueda cambiar arma, Tab marcador,
M minimapa, F3 depuración (colisiones y estado de la IA), F11 pantalla completa,
Esc menú.

### Arquitectura

| Módulo | Contenido |
| --- | --- |
| `src/sim` | Simulación autoritativa a 60 Hz: mapa, física (Bullet), armas, `World`. Sin gráficos ni red. |
| `src/ai` | Lógica difusa (port del `FuzzyModule` original), grafo de navegación con A*, memoria sensorial y máquina de estados de los bots (Patrullar, Disparar, Perseguir, BuscarVida, BuscarWeapon). |
| `src/net` | Protocolo binario versionado y transporte ENet (snapshots, comandos, eventos, descubrimiento LAN). |
| `src/game` | `Session`: partida local/anfitrión (`HostSession`) o cliente remoto con predicción y reconciliación (`RemoteSession`). |
| `src/client` | Renderizado HDR: sombras, luces del mapa, SSAO, exposición automática, reflejo ambiental, contorno por equipo, niebla con dispersión, bloom, ACES y FXAA. Efectos, audio 3D, menús y HUD originales. |
| `src/server` | Servidor dedicado. |
| `tools/` | `LastBulletBake`: convierte los fotogramas OBJ del soldado en una animación por vértices. |

Pruebas: `ctest --test-dir build` y `.\scripts\test-network.ps1` (servidor
dedicado con dos clientes reales).

Capturas de comprobación visual: `build\LastBullet.exe --shots <carpeta>` (menú,
armas, cada animación del soldado, recogibles, vistas a la altura de los ojos).
La calidad gráfica (Ajustes) controla el tamaño del mapa de sombras y, en
"baja", desactiva el SSAO. `LASTBULLET_AO=1` muestra solo la oclusión ambiental.
