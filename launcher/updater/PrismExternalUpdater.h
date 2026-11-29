// SPDX-FileCopyrightText: 2023 Rachel Powers <508861+Ryex@users.noreply.github.com>
//
// SPDX-License-Identifier: GPL-3.0-only

/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (C) 2023 Rachel Powers <508861+Ryex@users.noreply.github.com>
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <https://www.gnu.org/licenses/>.
 *
 */

#pragma once

#include <QProcess>

#include "ExternalUpdater.h"

/*!
 * An implementation for the updater on Windows and linux that uses out external updater.
 *
 * FDZ Launcher: busca una versión nueva en cada inicio, sin bloquear la ventana. No hay opciones para el jugador:
 * auto_check, update_interval y last_check del cfg se ignoran.
 */

class PrismExternalUpdater : public ExternalUpdater {
    Q_OBJECT

   public:
    PrismExternalUpdater(QWidget* parent, const QString& appDir, const QString& dataDir);
    ~PrismExternalUpdater() override;

    /*!
     * Check for updates manually, showing the user a progress bar and an alert if no updates are found.
     */
    void checkForUpdates() override;
    void checkForUpdates(bool triggeredByUser);

    /*!
     * Siempre true: la revisión no se puede desactivar.
     */
    bool getAutomaticallyChecksForUpdates() override;

    /*!
     * Siempre 0: se revisa en cada inicio.
     */
    double getUpdateCheckInterval() override;

    /*!
     * Siempre true: las pre-releases se ofrecen siempre (como aviso opcional).
     */
    bool getBetaAllowed() override;

    /*!
     * Se ignora: la revisión no se puede desactivar.
     */
    void setAutomaticallyChecksForUpdates(bool check) override;

    /*!
     * Se ignora: se revisa en cada inicio.
     */
    void setUpdateCheckInterval(double seconds) override;

    /*!
     * Se ignora: las pre-releases se ofrecen siempre.
     */
    void setBetaAllowed(bool allowed) override;

    /*!
     * Versión normal: se instala sin preguntar. Pre-release: aviso con "Actualizar" y "Omitir".
     */
    void offerUpdate(const QString& versionTag, bool preRelease, bool triggeredByUser);
    void performUpdate(const QString& versionTag) const;

   private:
    void installWhenPossible(const QString& versionTag);
    void updatesAllowedChanged(bool allowed);
    void showCheckProgress();
    void endCheck();
    void failCheck(const QString& reason);
    void finishCheck(int exitCode, QProcess::ExitStatus exitStatus);

    class Private;

    Private* priv;
};
