// SPDX-License-Identifier: GPL-3.0-only
/*
 *  FDZ Launcher - mundos que trae un pack
 *
 *  Un pack puede traer mundos (fdz.json, "mundos"): cada uno es un .zip con la carpeta del mundo en la raíz
 *  (level.dat al lado) que se instala en `saves/<nombre>`. Hay una política por pack:
 *
 *    primera-vez   El mundo se instala una vez. Después es del jugador: no se reemplaza, y si lo borra no vuelve.
 *                  Si ya hay un mundo con ese nombre, se deja y se da por instalado.
 *    reemplazar    Cada vez que el pack publique una versión nueva del mundo (cambia el hash de su .zip), se
 *                  reemplaza. El mundo anterior no se pierde: queda en `saves/<nombre> (respaldo)` (un solo
 *                  respaldo, el más reciente) y aparece en la lista de mundos del juego.
 *
 *  Nunca se borra un mundo porque el pack deje de listarlo, y las demás partidas del jugador no se tocan.
 *  El mundo se extrae a una carpeta temporal y solo si salió bien reemplaza al anterior.
 */

#pragma once

#include <QList>
#include <QMap>
#include <QString>

#include "FdzPackFormat.h"

namespace FdzPack {

struct WorldAction {
    enum class Kind {
        Install,  // no existe: se instala
        Replace   // existe: se respalda y se reemplaza
    };
    Kind kind = Kind::Install;
    WorldFile world;
};

struct WorldPlan {
    QList<WorldAction> actions;
    // Mundos que se consideran instalados (nombre -> hash en hex): lo que ya se sabía más los que ya existían y se
    // adoptan con "primera vez". Al terminar bien cada acción se anota su mundo.
    QMap<QString, QString> installed;
    bool installedChanged = false;  // `installed` difiere de lo que había guardado
};

/** Decide qué mundos hay que instalar o reemplazar. Lee `<gameRoot>/saves`, no escribe nada. */
WorldPlan planWorlds(const PackMeta& meta, const QMap<QString, QString>& previouslyInstalled, const QString& gameRoot);

/** Carpeta donde queda el respaldo del mundo anterior. */
QString worldBackupName(const QString& worldName);

/**
 * Instala un mundo desde su .zip ya descargado (y verificado): lo extrae a una carpeta temporal dentro de
 * saves/, comprueba que tenga level.dat y recién entonces lo pone en su lugar (respaldando el anterior si
 * hay uno). Si algo falla, el mundo anterior queda como estaba. Pensada para correr en un hilo aparte.
 */
bool installWorld(const WorldAction& action, const QString& zipPath, const QString& gameRoot, QString& error);

}  // namespace FdzPack
