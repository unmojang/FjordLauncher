# FDZ Launcher: actualizador automático

Actualizado: 2026-11-30

## Resumen

El actualizador ya funciona de punta a punta: el 29/11 una instalación 0.9.0 se actualizó sola a la Release 0.9.1, con la descarga verificada por SHA-256. Los 15 commits de `cambio/actualizador` están unidos a `fdz` (PR #7, unido el 29/11).

- **Rama principal:** `fdz` incluye todo el actualizador.
- **Release pública:** solo existe la 0.9.1 (de prueba, no marcada como pre-release, 7 archivos).
- **Versión real:** la 1.0.0 todavía no se ha publicado.
- **Trabajo en curso:** la rama activa es `cambio/modpacks`, con 5 archivos modificados sin commitear (ver [Entorno local](#entorno-local)).

## Cómo funciona ahora

En cada inicio el launcher consulta GitHub sin bloquear la ventana; una versión normal se instala sin botones y una pre-release se ofrece con Actualizar / Omitir.

```mermaid
flowchart TD
    A[Abrir el launcher] --> B[Consultar GitHub, máx. 8 s]
    B --> C{¿Versión nueva?}
    C -- no o sin respuesta --> D[Abre normal]
    C -- sí --> E{¿Qué tipo?}
    E -- normal --> F[Instala sin preguntar]
    E -- pre-release --> G[Aviso opcional]
    G -- Omitir --> H[No se vuelve a ofrecer]
    G -- Actualizar --> I
    F --> I[Espera si hay partida]
    I -- sin partida --> J[Progreso y Setup silencioso]
    J -- ok --> K[Relanza actualizado]
    J -- falla --> L[Reintentar o Jugar con la versión actual]
```

Si GitHub no responde en 8 s, el launcher abre normal y el motivo queda solo en el log. Si una versión ya se intentó instalar y no cambió nada, el freno anti-bucle no la fuerza otra vez y avisa una sola vez. "Buscar actualizaciones" en Ayuda sigue el mismo camino, ignora las pre-releases omitidas y reinicia el freno.

## Cambios (15 commits)

Cada commit se puede revertir por separado. Orden de la rama, del primero al último:

| # | Commit | Qué hace | Archivos principales |
| --- | --- | --- | --- |
| 1 | 425b28e | URLs del repo a `frankodiazDev/FDZLauncher` | `CMakeLists.txt`, `program_info/`, `.github/README.md` |
| 2 | 1352af1 | Versión 1.0.0 de respaldo; en Release sale del tag (falla si no es X.Y.Z o X.Y.Z-sufijo) | `cmake/FdzVersion.cmake`, `BuildConfig`, `build.yml`, `release.yml` |
| 3 | bce389a | Revisión en cada inicio, asíncrona (8 s); ignora `auto_check` e intervalo; errores de consulta solo al log | `PrismExternalUpdater.cpp` |
| 4 | 5917fdc | Solo la primera página de Releases (30) | `PrismUpdater.cpp` |
| 5 | 2392275 | Elige primero la última normal y después la pre-release; compara con la versión real | `PrismUpdater.cpp`, `Version_test.cpp` |
| 6 | 37b7433 | Normal obligatoria; pre-release con Actualizar/Omitir; espera si hay partida | `PrismExternalUpdater.cpp` |
| 7 | 2f70999 | Verifica tamaño y SHA-256 antes de ejecutar el Setup | `PrismUpdater.cpp`, `GitHubRelease` |
| 8 | 34b12f6 | Instalador con `/FDZUPDATE`: conserva opciones, omite el runtime, relanza | `win_install.nsi.in` |
| 9 | 932e758 | Ventana de progreso, Reintentar / Jugar con la versión actual, instalación silenciosa | `PrismUpdater.cpp`, `UpdaterDialogs` |
| 10 | 8c9fa66 | Actualizador solo en builds de Release; NSIS con `/nonfatal` | `build.yml`, `win_install.nsi.in` |
| 11 | b26d5c7 | Freno anti-bucle con 9 casos de prueba | `UpdateGuard.h`, `UpdateGuard_test.cpp` |
| 12 | 0e1fdf8 | Quita las opciones de actualización de Ajustes → General | `LauncherPage` |
| 13 | 3f5b4d7 | "Buscar actualizaciones" siempre activo en la ventana clásica | `MainWindow.cpp` |
| 14 | 4821294 | Español en el actualizador (librería `fdz_translations`) y 21 textos nuevos | `launcher/CMakeLists.txt`, `fdz_es.ts` |
| 15 | 0980725 | Logs del chequeo separados de los de instalación | `PrismUpdater.cpp` |

## Verificado y pendiente

La actualización normal (obligatoria) ya se probó en real; el resto de los casos sigue sin ejecutar.

**Verificado**

- Compilación completa del launcher y del actualizador, con warnings como errores.
- Pruebas unitarias: `Version` (72 casos) y `UpdateGuard` (11 casos), todas en verde.
- Las traducciones se cargan dentro de `fdzlauncher_updater.exe`; 0 textos del actualizador sin traducir.
- Prueba real del 29/11: versión instalada 0.9.0, candidata 0.9.1, GitHub entregó el `sha256`, descarga "complete and verified", el Setup arrancó y el freno quedó limpio.

**Pendiente de probar**

- Sin internet y con descarga fallida (diálogo Reintentar / Jugar).
- Pre-release: aviso, Omitir y paso de pre-release a normal.
- Partida en curso ("Se actualizará al cerrar Minecraft").
- Freno anti-bucle en una instalación real.
- Que el instalador silencioso conserve el acceso directo del escritorio y la asociación de archivos.
- Instalaciones portables: el desempaquetado no pasa por Reintentar / Jugar.

## Cómo publicar una versión

El número del tag es el número que lleva el launcher: sin `v`, con la forma `X.Y.Z` o `X.Y.Z-sufijo`.

1. **Código en `fdz`:** todo entra por PR desde una rama nueva; la build del PR es Debug y sin actualizador.
2. **Tag:** en GitHub Desktop, con `fdz` al día, History → clic derecho en el commit → Create Tag → `1.0.1` (pre-release: `1.1.0-beta.1`) → Push. Un tag con otro formato hace fallar la build a propósito.
3. **Build:** el tag lanza `release.yml`, que compila en Release y deja un borrador con 7 archivos.
4. **Revisar el borrador:** que estén los 7 archivos, y escribir las notas.
5. **Normal o pre-release:** sin marcar = obligatoria para todos; marcada como "Set as a pre-release" = aviso opcional con Actualizar / Omitir.
6. **Publicar:** mientras sea borrador nadie la ve; al publicarla, los jugadores se actualizan al abrir el launcher.
7. **Si sale mal:** publicar una `X.Y.Z+1` corregida. Nunca reutilizar un tag ni subir commits a una rama cuyo PR ya se unió.

## Plan de prueba pendiente

Se prueba con la serie 0.9.x: la Release publicada instala el código del tag, no el de la carpeta local. Con la 0.9.1 instalada, cada caso necesita una Release nueva (0.9.2, 0.9.3…).

- [ ] **Sin internet:** con una Release nueva publicada, desconectar la red o añadir `127.0.0.1 api.github.com` al archivo `hosts`. El launcher abre normal en unos 8 s, sin diálogos.
- [ ] **Descarga fallida:** añadir `127.0.0.1 github.com` al `hosts` (la API sigue funcionando). Debe salir Reintentar / Jugar con la versión actual; al quitar la línea, el siguiente inicio actualiza.
- [ ] **Pre-release omitida:** tag `0.9.3-beta.1`, marcar "Set as a pre-release" y publicar. Omitir → no vuelve a salir al reabrir; Ayuda → Buscar actualizaciones sí la ofrece.
- [ ] **Pre-release a normal:** desde la beta, publicar la normal del mismo número; debe instalarse sola.
- [ ] **Partida en curso:** con Minecraft abierto, Buscar actualizaciones → "Se actualizará al cerrar Minecraft"; al cerrar el juego, actualiza.
- [ ] **Freno anti-bucle:** con el launcher cerrado, añadir a `%APPDATA%\FDZLauncher\fdzlauncher_update.cfg`:
  ```ini
  [install]
  pending_tag=<la versión publicada>
  attempts=1
  ```
  Debe avisar una sola vez y no actualizar.
- [ ] **Opciones conservadas:** con acceso directo en el escritorio, comprobar que sigue ahí tras una actualización.
- [ ] **Build de PR:** el artefacto de un PR se instala sin errores y no tiene "Buscar actualizaciones".

Logs a revisar en `%APPDATA%\FDZLauncher\logs`: `FDZLauncherUpdater-CheckOnly-0.log` (chequeo), `FDZLauncherUpdater-0.log` (instalación) y `fdzlauncher_update.log` (resumen).

## Entorno local

La configuración normal de F7/F5 no cambió; la versión de prueba vive en carpetas aparte y F5 abre un `install` viejo porque no se ha vuelto a compilar ahí.

| Carpeta | Versión | Actualizador | Para qué |
| --- | --- | --- | --- |
| `build\` → `install\` | 1.0.0-\<rama\> | No | Desarrollo diario (F7 compila e instala, F5 abre `install\fdzlauncher.exe`) |
| `build\updater\` → `build\updater-install\` | 0.9.0 | Sí | Solo pruebas de actualización: se actualiza sola a la Release publicada |
| `%LOCALAPPDATA%\Programs\FDZLauncher` | 0.9.1 | Sí | Instalación de prueba hecha con el Setup |

**Para volver a F7/F5:**

1. Restaurar los 5 archivos modificados sin commitear, que hoy no tienen las líneas de modpacks:
   ```powershell
   git restore -- CMakeLists.txt buildconfig/BuildConfig.cpp.in buildconfig/BuildConfig.h launcher/CMakeLists.txt launcher/ui/MainWindow.cpp
   ```
2. En VS Code: CMake: Select Configure Preset → "FDZ local (Windows MSVC)"; CMake: Select Build Preset → "Debug: compilar y preparar carpeta install".
3. F7, luego F5. Comprobar con `.\install\fdzlauncher.exe --version`.
4. Opcional: borrar `build\updater` y `build\updater-install`.

## Pasos para armar el próximo plan

El próximo plan arranca cerrando las pruebas de la serie 0.9.x y termina con la 1.0.0 publicada; después sigue la actualización de modpacks.

1. Ordenar el entorno local (sección anterior) para poder compilar y probar con F7/F5.
2. Ejecutar el plan de prueba pendiente con Releases 0.9.x y anotar lo que falle.
3. Tomar las decisiones abiertas (tabla de abajo).
4. Corregir lo que salga de las pruebas, cada cambio en su propio commit y PR.
5. Antes de la 1.0.0, decidir qué hacer con las Releases de prueba 0.9.x y avisar a quien tenga un build 11.x.
6. Publicar la 1.0.0 siguiendo [Cómo publicar una versión](#cómo-publicar-una-versión).
7. Planificar la actualización de modpacks (ya hay trabajo en `cambio/modpacks`).

**Decisiones abiertas**

| Tema | Situación actual | Opciones |
| --- | --- | --- |
| Releases de prueba 0.9.x | La 0.9.1 es pública y normal; cualquier jugador la vería | Borrarlas, pasarlas a borrador o marcarlas como pre-release antes de la 1.0.0 |
| Instalaciones con build 11.x | 11.1.1.0 es mayor que 1.0.0, así que no se actualizan solas | Avisar que reinstalen a mano una vez con el Setup 1.0.0 |
| Freno anti-bucle | Bloquea tras 1 intento silencioso fallido | Mantener en 1 o dar una segunda oportunidad (un número en `UpdateGuard.h`) |
| Cerrar con la X el aviso de pre-release | Cuenta como Omitir | Mantener, o que la X solo cierre sin omitir |
| Chequeo manual sin internet | Muestra el error al jugador | Mantener, o silencio como en el inicio |
| Instalaciones portables | La descarga verifica, pero el desempaquetado no ofrece Reintentar / Jugar | Dejarlo así o igualarlo al Setup |
| `UpdateAvailableDialog` | Sin uso, se sigue compilando | Borrarlo en un commit de limpieza |
| Firma de código | Sin certificado; SmartScreen avisa en la primera instalación | Fuera de alcance por ahora |
