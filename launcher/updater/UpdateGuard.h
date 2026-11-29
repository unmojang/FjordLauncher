// SPDX-License-Identifier: GPL-3.0-only

/*
 * FDZ Launcher: freno anti-bucle de las actualizaciones obligatorias.
 *
 * Si el instalador se ejecuta pero la versión instalada sigue por debajo de la versión que se quiso instalar (el Setup falló en
 * silencio, un antivirus lo frenó, un tag mal puesto...), forzar la misma versión en cada inicio dejaría al jugador atrapado en un
 * bucle. Este freno lo evita: la misma versión no se fuerza una segunda vez, y al jugador se le avisa una sola vez.
 *
 * Estado en fdzlauncher_update.cfg, grupo [install]:
 *   pending_tag   versión para la que se lanzó el instalador sin que nadie avisara de un fallo
 *   attempts      cuántas veces seguidas se lanzó para esa versión
 *   notified_tag  versión sobre la que ya se avisó al jugador
 *
 * Lo escribe el actualizador (recordInstallStart / recordFailure) y lo lee el launcher (check / clearIfInstalled).
 * Un fallo que el propio actualizador reporta (descarga rota, el instalador no arranca...) NO activa el freno: ahí el jugador eligió
 * Reintentar o Jugar, y en el próximo inicio se vuelve a intentar.
 */

#pragma once

#include <QSettings>
#include <QString>

#include "Version.h"

namespace UpdateGuard {

inline QString pendingTag(QSettings& settings)
{
    return settings.value("install/pending_tag").toString();
}

inline int attempts(QSettings& settings)
{
    return settings.value("install/attempts", 0).toInt();
}

/// Justo antes de lanzar el instalador.
inline void recordInstallStart(QSettings& settings, const QString& tag)
{
    const int count = (pendingTag(settings) == tag) ? attempts(settings) + 1 : 1;
    settings.setValue("install/pending_tag", tag);
    settings.setValue("install/attempts", count);
    settings.sync();
}

/// El actualizador mostró un fallo al jugador: el próximo inicio puede volver a intentarlo.
inline void recordFailure(QSettings& settings)
{
    settings.remove("install/pending_tag");
    settings.remove("install/attempts");
    settings.sync();
}

/// Búsqueda manual del jugador ("Buscar actualizaciones"): se borra todo el estado, incluido el aviso ya dado.
inline void reset(QSettings& settings)
{
    settings.remove("install");
    settings.sync();
}

/// Si la versión instalada ya alcanzó la que se quiso instalar, la actualización funcionó: no queda nada pendiente.
inline void clearIfInstalled(QSettings& settings, const Version& installed)
{
    const auto tag = pendingTag(settings);
    if (tag.isEmpty()) {
        return;
    }
    if (!(installed < Version(tag))) {
        settings.remove("install/pending_tag");
        settings.remove("install/attempts");
        settings.sync();
    }
}

enum class Decision {
    Proceed,           ///< se puede instalar
    Blocked,           ///< ya se intentó y no funcionó: no se fuerza otra vez (sin aviso, ya se dio)
    BlockedFirstTime,  ///< igual que Blocked, y es la primera vez: avisar al jugador una sola vez
};

/// ¿Se puede lanzar la actualización a `tag`? `installed` es la versión que está instalada ahora.
inline Decision check(QSettings& settings, const QString& tag, const Version& installed)
{
    clearIfInstalled(settings, installed);
    if (pendingTag(settings) != tag || attempts(settings) < 1) {
        return Decision::Proceed;
    }
    if (settings.value("install/notified_tag").toString() == tag) {
        return Decision::Blocked;
    }
    settings.setValue("install/notified_tag", tag);
    settings.sync();
    return Decision::BlockedFirstTime;
}

}  // namespace UpdateGuard
