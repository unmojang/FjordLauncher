# Errores conocidos

## Prueba `FileSystem` se cae en local (0xc0000409)

- **Fecha:** 2026-11-30
- **Dónde:** build de prueba de `cambio/modpacks` (HEAD `7381f1d`, mismo árbol que `c4b2ed6`), Debug, MSVC (VS Build Tools 18), Qt 6.10.2, en el PC de desarrollo.
- **Qué pasa:** `ctest` → 29 de 30 pruebas pasan. `FileSystem` termina con `Exit code 0xc0000409` (STATUS_STACK_BUFFER_OVERRUN / fail-fast) después de unos **100 s**.
- **Lo que pasó bien:** compilación completa (630 pasos, warnings como errores) y todas las pruebas de modpacks (`FdzPackIndex`, `FdzPackFormat`, `FdzPackSync`, `FdzInstanceCreation`, `FdzServersDat`, `FdzWorlds`, `FdzNews`), además de `Version` y `UpdateGuard`.

### Lo que se sabe

- La rama **no toca** `tests/FileSystem_test.cpp`, `launcher/FileSystem.cpp` ni `launcher/FileSystem.h`.
- El `FileSystem.exe` del build anterior del usuario (`build\Debug`, compilado desde la rama del actualizador) también tardó ~100 s; no se llegó a leer su código de salida (la prueba se interrumpió).
- La build de CI del PR #7 (Windows) pasó `ctest`, así que en el runner de GitHub la prueba no falla.

### Hipótesis (sin confirmar)

1. Problema del entorno local, no del código: la prueba crea enlaces simbólicos o rutas largas, y en Windows eso depende del Modo de desarrollador, permisos y `LongPathsEnabled`.
2. Antivirus o indexado que bloquea archivos temporales y hace que una operación espere ~100 s antes de fallar.

### Para decidir la solución

1. Ejecutar solo esa prueba con detalle para ver qué caso se cae:
   ```powershell
   $env:PATH = "D:\dev\Qt\6.10.2\msvc2022_64\bin;D:\Proyectos\FDZLauncher\build\vcpkg_installed\x64-windows\debug\bin;$env:PATH"
   D:\Proyectos\_fdz_build_mp\Debug\FileSystem.exe -v2 > $env:TEMP\filesystem-test.txt 2>&1
   ```
   La última línea `PASS`/`FAIL` antes del corte dice qué función lo provoca.
2. Probar lo mismo en `fdz` para confirmar que no es de esta rama.
3. Revisar si está activo el Modo de desarrollador de Windows (permite symlinks sin administrador).
4. Si es del entorno: anotarlo y no bloquear el PR. Si es del código: issue aparte, fuera de `cambio/modpacks`.
