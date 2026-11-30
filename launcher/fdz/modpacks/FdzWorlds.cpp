// SPDX-License-Identifier: GPL-3.0-only
/*
 *  FDZ Launcher - mundos que trae un pack (ver FdzWorlds.h)
 */

#include "FdzWorlds.h"

#include <QDir>
#include <QFileInfo>

#include "FileSystem.h"
#include "MMCZip.h"

namespace FdzPack {

QString worldBackupName(const QString& worldName)
{
    return worldName + " (respaldo)";
}

WorldPlan planWorlds(const PackMeta& meta, const QMap<QString, QString>& previouslyInstalled, const QString& gameRoot)
{
    WorldPlan plan;
    plan.installed = previouslyInstalled;
    const QDir saves(QDir(gameRoot).absoluteFilePath("saves"));

    for (const WorldFile& world : meta.worlds) {
        const QString hex = world.sha256.hex();
        const bool exists = QFileInfo(saves.absoluteFilePath(world.name)).isDir();
        const bool known = previouslyInstalled.contains(world.name);

        if (meta.worldPolicy == WorldPolicy::FirstTime) {
            if (known)
                continue;  // ya se instaló una vez: es del jugador
            if (exists) {
                // Ya había un mundo con ese nombre: se deja y se da por instalado, para no tocarlo nunca.
                plan.installed.insert(world.name, hex);
                plan.installedChanged = true;
                continue;
            }
            plan.actions.append({ WorldAction::Kind::Install, world });
            continue;
        }

        // Reemplazar: solo cuando el pack publicó una versión nueva del mundo (o si no está).
        if (exists && previouslyInstalled.value(world.name) == hex)
            continue;
        plan.actions.append({ exists ? WorldAction::Kind::Replace : WorldAction::Kind::Install, world });
    }
    return plan;
}

bool installWorld(const WorldAction& action, const QString& zipPath, const QString& gameRoot, QString& error)
{
    const QString name = action.world.name;
    if (!isValidWorldName(name)) {
        error = QObject::tr("Nombre de mundo no válido: %1").arg(name);
        return false;
    }

    const QDir saves(QDir(gameRoot).absoluteFilePath("saves"));
    const QString target = saves.absoluteFilePath(name);
    const QString backup = saves.absoluteFilePath(worldBackupName(name));
    const QString temp = saves.absoluteFilePath(".fdz-" + name + ".tmp");

    if (!QDir().mkpath(saves.absolutePath())) {
        error = QObject::tr("No se pudo crear la carpeta de partidas.");
        return false;
    }

    // 1. Extraer a una carpeta temporal: si algo sale mal, el mundo anterior ni se enteró.
    QDir(temp).removeRecursively();
    if (!QDir().mkpath(temp)) {
        error = QObject::tr("No se pudo crear una carpeta temporal para el mundo %1.").arg(name);
        return false;
    }
    if (!MMCZip::extractDir(zipPath, temp).has_value() || !QFileInfo(QDir(temp).absoluteFilePath("level.dat")).isFile()) {
        QDir(temp).removeRecursively();
        error = QObject::tr("El mundo %1 no se pudo extraer o no es un mundo de Minecraft (falta level.dat).").arg(name);
        return false;
    }

    // 2. Respaldar el anterior (un solo respaldo: el más reciente).
    const bool hadWorld = QFileInfo(target).isDir();
    if (hadWorld) {
        QDir(backup).removeRecursively();
        if (!QDir().rename(target, backup)) {
            QDir(temp).removeRecursively();
            error = QObject::tr("No se pudo respaldar el mundo %1. ¿Está abierto el juego?").arg(name);
            return false;
        }
    }

    // 3. Poner el nuevo en su lugar; si no se puede, devolver el anterior.
    if (!QDir().rename(temp, target)) {
        QDir(temp).removeRecursively();
        if (hadWorld)
            QDir().rename(backup, target);
        error = QObject::tr("No se pudo instalar el mundo %1.").arg(name);
        return false;
    }
    return true;
}

}  // namespace FdzPack
