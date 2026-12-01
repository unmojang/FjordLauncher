# FDZ Launcher: modpacks

Actualizado: 2026-11-30

## 1. Estado de `cambio/modpacks`

| Commit | Qué hace |
|---|---|
| `449d427` | Lee `index.json` del sitio de modpacks y guarda una copia para jugar sin conexión. |
| `9a566ee` | Lee el formato del pack: `pack.toml`, `index.toml`, `.pw.toml` y `fdz.json`. Valida rutas, URLs y hashes. |
| `2aee8b0` | Sincroniza el pack: baja solo lo que cambió, verifica cada hash, respeta los archivos "primera vez" y borra solo lo que el pack instaló. |
| `3fbc8b3` | Crea la instancia del pack: Minecraft, loader, marca de pack gestionado y RAM por defecto. |
| `55e0f10` | Al pulsar Jugar, el pack se sincroniza antes de preparar el juego. |
| `471d942` | Los packs de FDZ no se pueden editar; el jugador solo ajusta la RAM, en una ventanita propia. |
| `3c5711d` | Agrega el servidor del pack a `servers.dat` sin tocar los servidores del jugador. |
| `9b66626` | Mundos del pack con política "primera vez" o "reemplazar" (con respaldo). |
| `6a3ed04` | Ficha de cada pack en la ventana nueva; Jugar instala, actualiza y juega. |
| `48aff55` | Noticias por pack (`news.json`), con copia local para verlas sin conexión. |
| `c4b2ed6` | Packs ocultos con código de acceso; con Ctrl+Shift+A se ven todos (modo administrador). |

Además: `937348a` (commit por error que quitaba los archivos de modpacks) y su revert `7381f1d`. El árbol de la rama es idéntico a `c4b2ed6`.

### Lo acordado

- **Hecho:** `servers.dat`, mundos, RAM automática, packs ocultos con código, noticias y bloqueo de edición.
- **Mods bloqueados de CurseForge:** la detección vive en el publicador, que se detiene y nombra el mod. El launcher además rechaza cualquier mod sin URL https.
- **Traducciones:** sin commit aparte; los textos nuevos ya están escritos en español.
- **Falta:** que el comando de publicar **pida las notas** (hoy van con `--notas`).

### Qué está probado

- Compila completo, con warnings como errores.
- 29 de 30 pruebas pasan, incluidas las 7 de modpacks (`FdzPackIndex`, `FdzPackFormat`, `FdzPackSync`, `FdzInstanceCreation`, `FdzServersDat`, `FdzWorlds`, `FdzNews`) y las 20 del publicador.
- La que falla es `FileSystem`, que la rama no toca. Registrada en [errores-conocidos.md](errores-conocidos.md).

### Sin probar en real

- Un pack de verdad publicado de punta a punta.
- CurseForge con la clave real.
- `servers.dat` con Minecraft abierto.
- La ventana de edición bloqueada y el diálogo de RAM (nunca se vieron en pantalla).

### Pendiente en git

GitHub tiene `cambio/modpacks` en `937348a` (el commit malo). El revert `7381f1d` está solo en el PC: falta un push normal, sin force.

---

## 2. Repo de modpacks

**Nombre y visibilidad:** `frankodiazDev/fdz-modpacks`, **público** (Pages gratis exige repo público). El launcher espera exactamente `https://frankodiazdev.github.io/fdz-modpacks/`.

### Crearlo con la carpeta que ya existe (`D:\Proyectos\fdz-modpacks`), desde GitHub Desktop

1. **File → Add local repository** → elegir `D:\Proyectos\fdz-modpacks`. Dirá que no es un repo → **create a repository here** → nombre `fdz-modpacks` → Create.
2. Revisar que en *Changes* **no** aparezca `tools/.env` (el `.gitignore` lo excluye). Commit "Inicio del repo de modpacks".
3. **Publish repository** → **desmarcar "Keep this code private"** → Publish.

### Activar GitHub Pages (en la web)

1. Repo `fdz-modpacks` → **Settings → Pages**.
2. *Build and deployment* → Source: **Deploy from a branch**.
3. Branch: **main**, carpeta **/ (root)** → **Save**.
4. En 1 o 2 minutos, `https://frankodiazdev.github.io/fdz-modpacks/index.json` debe mostrar `{"formato": 1, "packs": []}`.

### Estructura

```
index.json                  lista de packs (la escribe el comando)
.nojekyll                   evita que GitHub procese el sitio
tools/publicar.py           el comando
tools/.env                  clave de CurseForge (NO se sube)
tools/codigos.txt           códigos de packs ocultos (NO se sube)
packs/<id>/
  fdz.json                  datos del pack (los editas tú + el comando)
  news.json                 noticias (las escribes tú)
  icon.png                  ícono (lo pones tú)
  pack.toml, index.toml     formato packwiz (los genera el comando)
  mods/*.pw.toml            un mod: enlace + hash (los genera el comando)
  mods/<propio>.jar         solo mods que no están en ninguna plataforma
  config/ defaultconfigs/ kubejs/ coremods/ options.txt
  mundos/<nombre>.zip       si el pack lleva mundo
```

### Ejemplos

`index.json` (no se edita a mano):

```json
{ "formato": 1,
  "packs": [
    { "id": "keo-1211", "nombre": "KEO", "descripcion": "Aventura con Create y magia.", "icono": "icon.png",
      "version": "1.0.0", "minecraft": "1.21.1", "loader": { "tipo": "neoforge", "version": "21.1.266" },
      "actualizado": "2026-12-01", "notas": "Primera versión" },
    { "id": "evento-a7k2", "oculto": true, "codigo-hash": "3f9a…" }
  ] }
```

`packs/keo-1211/fdz.json`. Tú editas `nombre`, `descripcion`, `icono`, `ram-minima-mb`, `mundos.politica`, `servidor`, `primera-vez`, `excluir`, `incluir` y `oculto`; el comando pone `version`, `minecraft`, `loader`, `notas`, `actualizado`, `mundos.archivos`, `servidor.direcciones-anteriores` y `codigo-hash`:

```json
{ "formato": 1, "id": "keo-1211", "nombre": "KEO",
  "descripcion": "Aventura con Create y magia.", "icono": "icon.png",
  "ram-minima-mb": 6144,
  "servidor": { "nombre": "Servidor KEO", "direccion": "play.ejemplo.com" },
  "mundos": { "politica": "primera-vez" },
  "primera-vez": ["options.txt", "config/xaero/**"],
  "excluir": [], "incluir": [], "oculto": false }
```

`packs/keo-1211/news.json`:

```json
{ "formato": 1,
  "noticias": [
    { "fecha": "2026-12-01", "titulo": "¡Abrimos!", "texto": "El servidor abre el sábado a las 18:00." }
  ] }
```

`packs/keo-1211/mods/create.pw.toml` (lo genera el comando):

```toml
name = "Create"
filename = "create-1.21.1-6.0.6.jar"
side = "both"
[download]
url = "https://cdn.modrinth.com/data/…/create-1.21.1-6.0.6.jar"
hash-format = "sha512"
hash = "…"
```

`icon.png`: cuadrado, de 128×128 o más. Sirve el `icon.png` de la instancia de Prism.

### Pack oculto con código

- Publicarlo con `--ocultar`. El comando genera un código largo, **lo muestra una sola vez** y lo anota en `tools/codigos.txt` (no se sube).
- En `index.json` solo queda el id y el hash del código.
- El jugador lo abre en el menú → **Código de acceso…**. Tú lo ves sin código con **Ctrl+Shift+A**.
- `--nuevo-codigo` cambia el código; quien ya lo desbloqueó lo conserva.
- Para mostrarlo de nuevo: `"oculto": false` en `fdz.json` y publicar una versión nueva.
- El repo es público: el código **esconde** el pack, **no lo protege**.

---

## 3. Comando para publicar

Ubicación: `D:\Proyectos\fdz-modpacks\tools\publicar.py` (vive dentro del repo).

### Qué instalar

- **Python 3.11 o más nuevo** (ya hay 3.13: `py --version`).
- **No hace falta packwiz:** el comando genera el formato packwiz directamente, sin dependencias.
- **Clave de la API de CurseForge**, solo si algún mod no está en Modrinth: crearla en console.curseforge.com, copiar `tools/.env.example` como `tools/.env` y pegar la clave.

### Qué hace

| Requisito | Estado |
|---|---|
| Leer el `.mrpack` de Prism | ✅ |
| Convertir a formato packwiz | ✅ |
| Excluir carpetas: solo toma `config`, `defaultconfigs`, `kubejs`, `coremods` y `options.txt` (más lo que pongas en `incluir`); nunca `saves`, `logs`, `screenshots`, `crash-reports`, `servers.dat` | ✅ |
| Mod de CurseForge bloqueado: se detiene sin escribir nada y dice cuál, con enlace | ✅ |
| Subir la versión (`--subir patch\|minor\|major` o `--version X.Y.Z`), sin repetir una ya publicada | ✅ |
| Sin git: se revisa y se hace push en GitHub Desktop | ✅ |
| Pedir las notas | ❌ (hoy con `--notas "…"`) |

### Cambio propuesto (pendiente de aprobación)

Si no se pasa `--notas`, el comando pregunta "Novedades de esta versión (línea vacía para terminar):", junta las líneas, las muestra en el resumen y pide confirmar antes de escribir. Con `--simular` no pregunta. Con una prueba nueva en `test_publicar.py`.

### Opciones

| Opción | Para qué |
|---|---|
| `--pack <id>` | Id del pack: minúsculas, números y guiones. Es la carpeta `packs/<id>/`. |
| `--version 1.5.0` / `--subir patch\|minor\|major` | La versión nueva (una de las dos). |
| `--notas "..."` | Novedades de esta versión, visibles en la ficha. |
| `--mundo <carpeta>` | Incluye un mundo de `saves/`. |
| `--ocultar` | El pack queda oculto y se genera un código. |
| `--nuevo-codigo` | En un pack oculto, genera un código nuevo. |
| `--simular` | Muestra el informe sin escribir nada. |

---

## 4. Primera publicación (1.21.1 NeoForge con kubejs)

### Carpetas dudosas (revisadas en la instancia de Prism `1.21.1`)

| Carpeta | Qué es | Decisión |
|---|---|---|
| `.boss_checklist_data` | 1 json con jefes derrotados de tu mundo | Fuera (progreso del jugador) |
| `.sable` | Una DLL nativa que el mod Sable extrae al arrancar | Fuera (el mod la regenera) |
| `local` | 332 archivos temporales de `crash_assistant` | Fuera |
| `moddata` | Vacía | Fuera |
| `data` | No existe | — |
| `diorama` | 579 MB de caché de mapa de tus mundos | Fuera (además pasaría el límite de GitHub) |

### Pasos

1. **Prism → instancia 1.21.1 → Exportar → Modrinth (.mrpack).** En el árbol de archivos dejar marcados **solo** `mods`, `config`, `defaultconfigs`, `kubejs`, `coremods` y `options.txt`. Desmarcar el resto, sobre todo `diorama`, `saves`, `screenshots`, `logs`, `crash-reports`, `cache`, `local`, `.mixin.out`, `dynamic-*-cache`, `*_cache`, `_borrar_mods`, `schematics` y `downloads`. No es obligatorio (el comando igual los ignora), pero el archivo queda mucho más liviano. Si el pack necesita `resourcepacks` o `shaderpacks`, dejarlos marcados y agregarlos a `incluir` en `fdz.json`.
2. **Antes de publicar, crear `packs/<id>/fdz.json`** con el ejemplo de arriba (sin `version`) y poner el `icon.png`, para que la primera versión ya salga con nombre y descripción. Id: minúsculas, números y guiones.
3. **Ensayo**, en PowerShell desde `D:\Proyectos\fdz-modpacks`:
   ```powershell
   py tools/publicar.py "C:\ruta\pack.mrpack" --pack keo-1211 --version 1.0.0 --notas "Primera versión" --simular
   ```
   Leer el resumen: mods de Modrinth, de CurseForge y propios. Si sale un mod bloqueado, quitarlo o reemplazarlo en Prism y volver a exportar.
4. **Publicar:** el mismo comando sin `--simular`.
5. **GitHub Desktop:** revisar los cambios en `packs/<id>/` e `index.json`, Commit y Push.
6. A los 1 o 2 minutos, `https://frankodiazdev.github.io/fdz-modpacks/index.json` muestra el pack y el launcher su ficha. **Jugar** lo instala.

---

## 5. Probar el launcher contra el pack

### Con la build local (F7/F5)

- Usa el sitio real, así que el pack tiene que estar publicado.
- Para probar sin que lo vean los jugadores: publicar el primer pack con `--ocultar` y verlo con Ctrl+Shift+A o con su código. Cuando funcione, quitarle lo oculto y publicar la versión siguiente.
- La build local y el launcher instalado comparten datos en `%APPDATA%\FDZLauncher` (las mismas instancias).

### Con el artifact del PR

- Actions → la build del PR → **Artifacts** → descargar el **Portable** (zip) y descomprimirlo en una carpeta aparte: no pisa la instalación y guarda sus datos en su propia carpeta.
- Las builds de PR no llevan actualizador, así que no se reemplazan por la Release.

### Qué revisar

- **Log del launcher:** Ayuda → Ver log del launcher, o `logs\FDZLauncher-0.log` en la carpeta de datos. Buscar:
  - "Modpack <id> : no se pudo sincronizar: …"
  - errores de `index.json` o `fdz.json`
  - "No se pudo borrar un archivo que el modpack ya no tiene"
- **Estado del pack:** `instances\<pack>\fdz-estado.json` (versión instalada, archivos con su hash, mods omitidos de solo servidor).
- **Juego:** `latest.log` para errores de mods y KubeJS.

### Casos a probar

- [ ] Primera instalación.
- [ ] Publicar 1.0.1 con un mod menos y ver que se borra.
- [ ] Jugar sin internet (debe usar lo instalado).
- [ ] `servers.dat` con servidores propios del jugador dentro.
- [ ] El mundo "primera vez".
- [ ] La noticia en el pie de la ficha.
- [ ] Que la instancia no se pueda editar, salvo la RAM.

Cuando todo funcione: PR `cambio/modpacks` → `fdz`.
