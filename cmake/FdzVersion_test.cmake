# SPDX-License-Identifier: GPL-3.0-only
#
# Prueba manual de FdzVersion.cmake:
#   cmake -DLauncher_VERSION_TAG=1.0.1 -P cmake/FdzVersion_test.cmake
#   cmake -P cmake/FdzVersion_test.cmake                      (sin tag: respaldo 1.0.0)
#   cmake -DLauncher_VERSION_TAG=v1.0.1 -P cmake/FdzVersion_test.cmake   (debe fallar)

include("${CMAKE_CURRENT_LIST_DIR}/FdzVersion.cmake")

message(STATUS "Launcher_VERSION_STRING     = ${Launcher_VERSION_STRING}")
message(STATUS "Launcher_VERSION_IS_RELEASE = ${Launcher_VERSION_IS_RELEASE}")
message(STATUS "MAJOR.MINOR.PATCH.DOWNSTREAM = ${Launcher_VERSION_MAJOR}.${Launcher_VERSION_MINOR}.${Launcher_VERSION_PATCH}.${Launcher_VERSION_DOWNSTREAM}")
