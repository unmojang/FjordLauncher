// SPDX-License-Identifier: GPL-3.0-only
/*
 *  FDZ Launcher - el servidor del pack en la lista de multijugador
 *
 *  El servidor de juego del pack (fdz.json, "servidor") queda agregado en `servers.dat`, la lista de
 *  multijugador de Minecraft, sin tocar los servidores que el jugador agregue:
 *
 *    - Si en la lista ya hay una entrada con la dirección actual del pack, no se hace nada (ni siquiera
 *      se cambia el nombre, que el jugador pudo renombrar).
 *    - Si hay una entrada con una dirección anterior del pack ("direcciones-anteriores"), se le pone la
 *      dirección nueva: así, cuando cambie la IP del servidor, a los jugadores les cambia sola.
 *    - Si no hay ninguna, se agrega al principio de la lista.
 *
 *  Se aplica al instalar y cuando el pack se actualiza (no en cada arranque: si el jugador borra la entrada,
 *  vuelve en la próxima actualización). Un servers.dat que no se puede leer no se toca.
 */

#pragma once

#include <QString>

#include <tag_compound.h>

#include "FdzPackFormat.h"

namespace FdzPack {

enum class ServerMerge {
    Unchanged,  // ya estaba
    Added,      // se agregó una entrada nueva
    Updated     // se cambió la dirección de una entrada con una dirección anterior
};

/** true si las dos direcciones son el mismo servidor ("Mi.Server:25565" y "mi.server" lo son). */
bool sameServerAddress(const QString& a, const QString& b);

/** Aplica el servidor del pack a la lista (`root` es el compuesto raíz de servers.dat). */
ServerMerge mergeServer(nbt::tag_compound& root, const ServerInfo& server);

enum class ServersFileResult {
    Unchanged,  // no hacía falta cambiar nada
    Added,
    Updated,
    Failed  // no se pudo leer o escribir; el archivo queda como estaba
};

/** Lee `filename` (o parte de una lista vacía si no existe), aplica el servidor y lo escribe si cambió. */
ServersFileResult ensureServerInFile(const QString& filename, const ServerInfo& server);

/** Lee un servers.dat. false si no existe o no es un NBT válido. */
bool loadServersDat(const QString& filename, nbt::tag_compound& out);

}  // namespace FdzPack
