# Traducciones incluidas

Estos archivos van dentro del ejecutable (ver `fdz_translations.qrc`) para que el español funcione
desde el primer inicio y sin internet.

| Archivo | Origen |
|---|---|
| `mmc_es.qm` | Traducción oficial de Prism Launcher, clave `es`. Descargada de `https://i18n.prismlauncher.org/` (archivo `2612950d9a7a11aede02bf775b9e3bd97f1656c2.class`, SHA-1 `2612950d9a7a11aede02bf775b9e3bd97f1656c2`). |
| `qtbase_es.qm` | Copia de `translations/qtbase_es.qm` de Qt 6.10.2. |
| `fdz_es.ts` / `fdz_es.qm` | Textos propios que Prism no traduce (agentes Yggdrasil de Fjord, etc.). El `.ts` es la fuente. |

Para regenerar `fdz_es.qm` después de editar `fdz_es.ts`:

```powershell
& "D:\dev\Qt\6.10.2\msvc2022_64\bin\lrelease.exe" fdz_es.ts -qm fdz_es.qm
```

## El actualizador usa los mismos archivos

`fdzlauncher_updater.exe` es un programa aparte, pero se enlaza con la misma librería (`fdz_translations`
en `launcher/CMakeLists.txt`) y carga el mismo español al arrancar (`FdzTranslations::install`). Sus textos
(contextos `PrismUpdaterApp` y `UpdateProgressDialog`) y los del aviso dentro del launcher (`PrismExternalUpdater`)
que Prism no traduce están en `fdz_es.ts`.

Para ver qué textos del actualizador faltan por traducir, extrae los de esos archivos a un `.ts` temporal y
compáralos con `fdz_es.ts` y `mmc_es.qm`:

```powershell
& "D:\dev\Qt\6.10.2\msvc2022_64\bin\lupdate.exe" launcher/updater/PrismExternalUpdater.cpp launcher/updater/prismupdater/PrismUpdater.cpp launcher/updater/prismupdater/UpdaterDialogs.cpp -ts $env:TEMP\updater_strings.ts
```

Para actualizar `mmc_es.qm`, mira la clave `es` en `index_v2.json` (misma URL), descarga el archivo
que indica en `file` y comprueba su SHA-1 contra `sha1`.
