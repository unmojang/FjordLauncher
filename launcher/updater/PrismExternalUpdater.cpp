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

#include "PrismExternalUpdater.h"

#include <QCoreApplication>
#include <QDir>
#include <QMessageBox>
#include <QProcess>
#include <QProgressDialog>
#include <QSettings>
#include <QTimer>
#include <memory>

#include "StringUtils.h"

#include "BuildConfig.h"

#include "ui/dialogs/UpdateAvailableDialog.h"

namespace {
// Tiempo máximo que se espera al actualizador para saber si hay versión nueva. Pasado esto el launcher sigue como si no hubiera nada.
constexpr int kCheckTimeoutMs = 8000;
}  // namespace

class PrismExternalUpdater::Private {
   public:
    QDir appDir;
    QDir dataDir;
    bool allowBeta{};
    std::unique_ptr<QSettings> settings;

    QWidget* parent{};

    // Chequeo en curso (se hace sin bloquear la ventana)
    QProcess* proc{};
    QTimer timeout;
    bool checking = false;
    bool triggeredByUser = false;
    std::unique_ptr<QProgressDialog> progress;
};

PrismExternalUpdater::PrismExternalUpdater(QWidget* parent, const QString& appDir, const QString& dataDir)
    : priv(new PrismExternalUpdater::Private())
{
    priv->appDir = QDir(appDir);
    priv->dataDir = QDir(dataDir);
    auto settingsFile = priv->dataDir.absoluteFilePath("fdzlauncher_update.cfg");
    priv->settings = std::make_unique<QSettings>(settingsFile, QSettings::Format::IniFormat);
    priv->allowBeta = priv->settings->value("allow_beta", false).toBool();
    priv->parent = parent;

    priv->timeout.setSingleShot(true);
    connect(&priv->timeout, &QTimer::timeout, this,
            [this] { failCheck(tr("The update check took more than %1 seconds.").arg(kCheckTimeoutMs / 1000)); });

    // FDZ Launcher: se busca versión nueva en cada inicio. auto_check, update_interval y last_check del cfg ya no se usan.
    QTimer::singleShot(0, this, [this] { checkForUpdates(false); });
}

PrismExternalUpdater::~PrismExternalUpdater()
{
    priv->timeout.stop();
    if (priv->proc) {
        priv->proc->disconnect(this);
        priv->proc->kill();
        priv->proc->waitForFinished(1000);
    }
    priv->settings->sync();
    delete priv;
}

void PrismExternalUpdater::checkForUpdates()
{
    checkForUpdates(true);
}

void PrismExternalUpdater::showCheckProgress()
{
    if (priv->progress) {
        return;
    }
    priv->progress = std::make_unique<QProgressDialog>(tr("Checking for updates..."), "", 0, 0, priv->parent);
    priv->progress->setMinimumDuration(0);  // Appear immediately without waiting
    priv->progress->setCancelButton(nullptr);
    priv->progress->adjustSize();
    priv->progress->show();
}

void PrismExternalUpdater::checkForUpdates(bool triggeredByUser)
{
    if (priv->checking) {
        // Ya hay un chequeo en curso; si ahora lo pidió el jugador, que vea el progreso y el resultado
        if (triggeredByUser && !priv->triggeredByUser) {
            priv->triggeredByUser = true;
            showCheckProgress();
        }
        return;
    }
    priv->checking = true;
    priv->triggeredByUser = triggeredByUser;
    if (triggeredByUser) {
        showCheckProgress();
    }

    auto exeName = QStringLiteral("%1_updater").arg(BuildConfig.LAUNCHER_APP_BINARY_NAME);
    auto proc = new QProcess(this);
#ifdef Q_OS_WIN32
    exeName.append(".exe");

    auto env = QProcessEnvironment::systemEnvironment();
    env.insert("__COMPAT_LAYER", "RUNASINVOKER");
    proc->setProcessEnvironment(env);
#else
    exeName = QString("bin/%1").arg(exeName);
#endif

    QStringList args = { "--check-only", "--dir", priv->dataDir.absolutePath(), "--debug" };
    if (priv->allowBeta) {
        args.append("--pre-release");
    }

    priv->proc = proc;
    connect(proc, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        // Solo interesa que no haya arrancado; el resto de errores llegan por finished()
        if (error == QProcess::FailedToStart) {
            failCheck(tr("Could not start the updater.\nReason: %1.").arg(priv->proc ? priv->proc->errorString() : QString()));
        }
    });
    connect(proc, &QProcess::finished, this, &PrismExternalUpdater::finishCheck);

    priv->timeout.start(kCheckTimeoutMs);
    proc->start(priv->appDir.absoluteFilePath(exeName), args);
}

void PrismExternalUpdater::endCheck()
{
    priv->timeout.stop();
    priv->checking = false;
    priv->progress.reset();
    if (priv->proc) {
        priv->proc->disconnect(this);
        priv->proc->deleteLater();
        priv->proc = nullptr;
    }
}

void PrismExternalUpdater::failCheck(const QString& reason)
{
    if (!priv->checking) {
        return;
    }
    const bool triggeredByUser = priv->triggeredByUser;
    qWarning() << "Update check failed:" << reason;
    if (priv->proc) {
        priv->proc->disconnect(this);
        priv->proc->kill();
    }
    endCheck();

    // En el inicio no se molesta al jugador: el launcher abre con la versión instalada y el motivo queda en el log.
    if (triggeredByUser) {
        auto msgBox = QMessageBox(QMessageBox::Information, tr("Update Check Failed"), reason, QMessageBox::Ok, priv->parent);
        msgBox.setMinimumWidth(460);
        msgBox.adjustSize();
        msgBox.exec();
    }
}

void PrismExternalUpdater::finishCheck(int exitCode, QProcess::ExitStatus exitStatus)
{
    if (!priv->checking || !priv->proc) {
        return;
    }
    const bool triggeredByUser = priv->triggeredByUser;
    auto stdOutput = priv->proc->readAllStandardOutput();
    auto stdError = priv->proc->readAllStandardError();
    endCheck();

    if (exitStatus != QProcess::NormalExit) {
        exitCode = -1;
    }

    switch (exitCode) {
        case 0:
            // no update available
            qDebug() << "No update available";
            if (triggeredByUser) {
                auto msgBox = QMessageBox(QMessageBox::Information, tr("No Update Available"), tr("You are running the latest version."),
                                          QMessageBox::Ok, priv->parent);
                msgBox.setMinimumWidth(460);
                msgBox.adjustSize();
                msgBox.exec();
            }
            break;
        case 100:
            // update available
            {
                auto [firstLine, remainder1] = StringUtils::splitFirst(stdOutput, '\n');
                auto [secondLine, remainder2] = StringUtils::splitFirst(remainder1, '\n');
                auto [thirdLine, releaseNotes] = StringUtils::splitFirst(remainder2, '\n');
                auto versionName = StringUtils::splitFirst(firstLine, ": ").second.trimmed();
                auto versionTag = StringUtils::splitFirst(secondLine, ": ").second.trimmed();
                auto releaseTimestamp = QDateTime::fromString(StringUtils::splitFirst(thirdLine, ": ").second.trimmed(), Qt::ISODate);
                qDebug() << "Update available:" << versionName << versionTag << releaseTimestamp;
                qDebug() << "Update release notes:" << releaseNotes;

                offerUpdate(versionName, versionTag, releaseNotes, triggeredByUser);
            }
            break;
        default:
            // Error del actualizador (sin internet, GitHub caído, límite de la API...) o código desconocido
            qWarning() << "Update check ended with exit code" << exitCode;
            qWarning() << "Updater stdout:" << qPrintable(stdOutput);
            qWarning() << "Updater stderr:" << qPrintable(stdError);
            if (triggeredByUser) {
                auto msgBox = QMessageBox(QMessageBox::Warning, tr("Update Check Error"),
                                          tr("There was an error running the update check."), QMessageBox::Ok, priv->parent);
                msgBox.setDetailedText(QString(stdError));
                msgBox.setMinimumWidth(460);
                msgBox.adjustSize();
                msgBox.exec();
            }
    }
}

// FDZ Launcher: estas opciones ya no existen para el jugador. La actualización siempre está activa y se revisa en cada inicio.
bool PrismExternalUpdater::getAutomaticallyChecksForUpdates()
{
    return true;
}

double PrismExternalUpdater::getUpdateCheckInterval()
{
    return 0;  // en cada inicio
}

bool PrismExternalUpdater::getBetaAllowed()
{
    return priv->allowBeta;
}

void PrismExternalUpdater::setAutomaticallyChecksForUpdates([[maybe_unused]] bool check) {}

void PrismExternalUpdater::setUpdateCheckInterval([[maybe_unused]] double seconds) {}

void PrismExternalUpdater::setBetaAllowed(bool allowed)
{
    priv->allowBeta = allowed;
    priv->settings->setValue("auto_beta", allowed);
    priv->settings->sync();
}

void PrismExternalUpdater::offerUpdate(const QString& versionName,
                                       const QString& versionTag,
                                       const QString& releaseNotes,
                                       const bool triggeredByUser) const
{
    priv->settings->beginGroup("skip");
    auto shouldSkip = !triggeredByUser && priv->settings->value(versionTag, false).toBool();
    priv->settings->endGroup();

    if (shouldSkip) {
        return;
    }

    UpdateAvailableDialog dlg(BuildConfig.printableVersionString(), versionName, releaseNotes);

    auto result = dlg.exec();
    qDebug() << "offer dlg result" << result;

    priv->settings->beginGroup("skip");
    if (result == UpdateAvailableDialog::Skip) {
        priv->settings->setValue(versionTag, true);
    } else {
        if (result == UpdateAvailableDialog::Install) {
            performUpdate(versionTag);
        }
        priv->settings->remove(versionTag);
    }
    priv->settings->endGroup();
    priv->settings->sync();
}

void PrismExternalUpdater::performUpdate(const QString& versionTag) const
{
    QProcess proc;
    auto exeName = QStringLiteral("%1_updater").arg(BuildConfig.LAUNCHER_APP_BINARY_NAME);
#ifdef Q_OS_WIN32
    exeName.append(".exe");

    auto env = QProcessEnvironment::systemEnvironment();
    env.insert("__COMPAT_LAYER", "RUNASINVOKER");
    proc.setProcessEnvironment(env);
#else
    exeName = QString("bin/%1").arg(exeName);
#endif

    QStringList args = { "--dir", priv->dataDir.absolutePath(), "--install-version", versionTag };
    if (priv->allowBeta) {
        args.append("--pre-release");
    }

    proc.setProgram(priv->appDir.absoluteFilePath(exeName));
    proc.setArguments(args);
    auto result = proc.startDetached();
    if (!result) {
        qDebug() << "Failed to start updater:" << proc.error() << proc.errorString();
    }
    QCoreApplication::exit();
}
