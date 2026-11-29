# SPDX-License-Identifier: GPL-3.0-only
#
# Versión de FDZ Launcher.
#
# Entrada:
#   Launcher_VERSION_TAG  Tag de la Release (por ejemplo "1.0.1" o "1.1.0-beta.1"). Lo pasa release.yml.
#                         Vacío en builds locales y de PR.
#
# Salida:
#   Launcher_VERSION_STRING      Versión completa tal como la ve el jugador ("1.0.1", "1.1.0-beta.1")
#   Launcher_VERSION_IS_RELEASE  1 si la versión viene de un tag, 0 si es la versión de respaldo
#   Launcher_VERSION_MAJOR / MINOR / PATCH / DOWNSTREAM  números sueltos (DOWNSTREAM es siempre 0)
#
# Si viene un tag y no tiene la forma X.Y.Z o X.Y.Z-sufijo, la configuración FALLA a propósito: en una
# Release nunca se usa el valor de respaldo, porque un binario que se cree más viejo que su tag se
# actualizaría en cada inicio.

set(Launcher_VERSION_FALLBACK "1.0.0")

if(NOT DEFINED Launcher_VERSION_TAG)
    set(Launcher_VERSION_TAG "")
endif()

# Sufijo permitido: letras, números, puntos y guiones (sin espacios ni comillas, que romperían el .rc y el NSIS)
set(_fdz_version_regex "^([0-9]+)\\.([0-9]+)\\.([0-9]+)(-[0-9A-Za-z.-]+)?$")

if(Launcher_VERSION_TAG STREQUAL "")
    set(Launcher_VERSION_STRING "${Launcher_VERSION_FALLBACK}")
    set(Launcher_VERSION_IS_RELEASE 0)
else()
    if(NOT Launcher_VERSION_TAG MATCHES "${_fdz_version_regex}")
        message(FATAL_ERROR
            "Launcher_VERSION_TAG='${Launcher_VERSION_TAG}' no es una versión válida. "
            "Debe ser X.Y.Z o X.Y.Z-sufijo (por ejemplo 1.0.1 o 1.1.0-beta.1), sin prefijo 'v'.")
    endif()
    set(Launcher_VERSION_STRING "${Launcher_VERSION_TAG}")
    set(Launcher_VERSION_IS_RELEASE 1)
endif()

string(REGEX MATCH "${_fdz_version_regex}" _fdz_unused "${Launcher_VERSION_STRING}")
set(Launcher_VERSION_MAJOR "${CMAKE_MATCH_1}")
set(Launcher_VERSION_MINOR "${CMAKE_MATCH_2}")
set(Launcher_VERSION_PATCH "${CMAKE_MATCH_3}")
set(Launcher_VERSION_DOWNSTREAM 0)

unset(_fdz_version_regex)
unset(_fdz_unused)
