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

Para actualizar `mmc_es.qm`, mira la clave `es` en `index_v2.json` (misma URL), descarga el archivo
que indica en `file` y comprueba su SHA-1 contra `sha1`.
