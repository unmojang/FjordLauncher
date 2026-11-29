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

#include "Application.h"
#include "BuildConfig.h"
#include "UpdateGuard.h"

namespace {
// Tiempo máximo que se espera al actualizador para saber si hay versión nueva. Pasado esto el launcher sigue como si no hubiera nada.
constexpr int kCheckTimeoutMs = 8000;
}  // namespace

class PrismExternalUpdater::Private {
   public:
    QDir appDir;
    QDir dataDir;
    std::unique_ptr<QSettings> settings;

    // Versión normal pendiente de instalar porque hay una partida en curso
    QString pendingTag;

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
    priv->parent = parent;

    // Freno anti-bucle: si esta versión ya alcanzó la que se quiso instalar, la actualización funcionó y no queda nada pendiente
    UpdateGuard::clearIfInstalled(*priv->settings, Version(BuildConfig.printableVersionString()));

    // Si hay una partida en curso cuando llega una versión obligatoria, se instala al cerrar Minecraft
    connect(APPLICATION, &Application::updateAllowedChanged, this, &PrismExternalUpdater::updatesAllowedChanged);

    priv->timeout.setSingleShot(true);
    connect(&priv->timeout, &QTimer::timeout, this,
            [this] { failCheck(tr("The update check took more than %1 seconds.").arg(kCheckTimeoutMs / 1000)); });

    // FDZ Launcher: se busca versión nueva en cada inicio. auto_check, update_interval y last_check del cfg ya no se usan.
    // Excepción: si el jugador eligió "Jugar con la versión actual" tras un fallo, el actualizador abre el launcher con esta variable
    // y esa sesión no repite el intento (se vuelve a intentar en el próximo inicio).
    if (qEnvironmentVariableIsSet("FDZLAUNCHER_SKIP_UPDATE_CHECK")) {
        qInfo() << "FDZLAUNCHER_SKIP_UPDATE_CHECK is set: not checking for updates in this session";
    } else {
        QTimer::singleShot(0, this, [this] { checkForUpdates(false); });
    }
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

    // Se le pasa la versión exacta para que compare con lo que de verdad está instalado (con sufijo de pre-release incluido).
    // Las pre-releases siempre se consideran; el actualizador decide cuál toca y el launcher cómo ofrecerla.
    QStringList args = { "--check-only", "--dir", priv->dataDir.absolutePath(), "--fdzlauncher-version", BuildConfig.printableVersionString(),
                         "--debug" };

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
                auto [thirdLine, remainder3] = StringUtils::splitFirst(remainder2, '\n');
                auto [fourthLine, releaseNotes] = StringUtils::splitFirst(remainder3, '\n');
                auto versionName = StringUtils::splitFirst(firstLine, ": ").second.trimmed();
                auto versionTag = StringUtils::splitFirst(secondLine, ": ").second.trimmed();
                auto releaseTimestamp = QDateTime::fromString(StringUtils::splitFirst(thirdLine, ": ").second.trimmed(), Qt::ISODate);
                const bool preRelease = StringUtils::splitFirst(fourthLine, ": ").second.trimmed() == "true";
                qDebug() << "Update available:" << versionName << versionTag << releaseTimestamp << "pre-release:" << preRelease;
                qDebug() << "Update release notes:" << releaseNotes;

                if (versionTag.isEmpty()) {
                    qWarning() << "The updater reported an update without a version tag; ignoring it.";
                    break;
                }
                offerUpdate(versionTag, preRelease, triggeredByUser);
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

// Las pre-releases ya no dependen de una opción: siempre se ofrecen, como aviso opcional.
bool PrismExternalUpdater::getBetaAllowed()
{
    return true;
}

void PrismExternalUpdater::setAutomaticallyChecksForUpdates([[maybe_unused]] bool check) {}

void PrismExternalUpdater::setUpdateCheckInterval([[maybe_unused]] double seconds) {}

void PrismExternalUpdater::setBetaAllowed([[maybe_unused]] bool allowed) {}

void PrismExternalUpdater::offerUpdate(const QString& versionTag, bool preRelease, bool triggeredByUser)
{
    // Freno anti-bucle. El jugador que pulsa "Buscar actualizaciones" lo salta (y lo reinicia); en los inicios se respeta.
    if (triggeredByUser) {
        UpdateGuard::reset(*priv->settings);
    } else {
        switch (UpdateGuard::check(*priv->settings, versionTag, Version(BuildConfig.printableVersionString()))) {
            case UpdateGuard::Decision::Proceed:
                break;
            case UpdateGuard::Decision::Blocked:
                qWarning() << "Update to" << versionTag << "was already tried and the installed version is still"
                           << BuildConfig.printableVersionString() << "- not forcing it again";
                return;
            case UpdateGuard::Decision::BlockedFirstTime:
                qCritical() << "Update to" << versionTag << "did not take effect: the installed version is still"
                            << BuildConfig.printableVersionString() << "after running the installer. Not forcing it again."
                            << "Check the updater log (logs/fdzlauncher_update.log).";
                QMessageBox::warning(priv->parent, BuildConfig.LAUNCHER_DISPLAYNAME,
                                     tr("The update to version %1 could not be installed automatically.\n\n"
                                        "%2 will keep working with version %3. You can try again from Help > Check for updates.")
                                         .arg(versionTag, BuildConfig.LAUNCHER_DISPLAYNAME, BuildConfig.printableVersionString()));
                return;
        }
    }

    if (!preRelease) {
        // Versión normal: obligatoria. Sin diálogo y sin opción de omitir; el actualizador muestra solo el progreso.
        qInfo() << "Mandatory update to" << versionTag;
        installWhenPossible(versionTag);
        return;
    }

    // Pre-release: opcional. Si el jugador la omitió, no se le vuelve a ofrecer en los inicios (sí si pulsa "Buscar actualizaciones").
    priv->settings->beginGroup("skip");
    const bool skipped = priv->settings->value(versionTag, false).toBool();
    priv->settings->endGroup();
    if (skipped && !triggeredByUser) {
        qInfo() << "Pre-release" << versionTag << "was skipped by the player, not offering it again";
        return;
    }

    QMessageBox box(QMessageBox::Question, tr("Test version available"),
                    tr("A test version of %1 is available: %2\nYou have version %3.\n\nDo you want to update?")
                        .arg(BuildConfig.LAUNCHER_DISPLAYNAME, versionTag, BuildConfig.printableVersionString()),
                    QMessageBox::NoButton, priv->parent);
    auto updateButton = box.addButton(tr("Update"), QMessageBox::AcceptRole);
    box.addButton(tr("Skip"), QMessageBox::RejectRole);
    box.setDefaultButton(updateButton);
    box.setMinimumWidth(460);
    box.adjustSize();
    box.exec();
    const bool update = box.clickedButton() == updateButton;
    qDebug() << "Pre-release offer for" << versionTag << "-> update:" << update;

    priv->settings->beginGroup("skip");
    if (update) {
        priv->settings->remove(versionTag);
    } else {
        priv->settings->setValue(versionTag, true);
    }
    priv->settings->endGroup();
    priv->settings->sync();

    if (update) {
        installWhenPossible(versionTag);
    }
}

void PrismExternalUpdater::installWhenPossible(const QString& versionTag)
{
    if (APPLICATION->updatesAreAllowed()) {
        performUpdate(versionTag);
        return;
    }

    // Hay una partida en curso: no se toca nada hasta que termine
    qInfo() << "Minecraft is running; the update to" << versionTag << "will be installed when it closes";
    const bool alreadyWaiting = !priv->pendingTag.isEmpty();
    priv->pendingTag = versionTag;
    if (!alreadyWaiting || priv->triggeredByUser) {
        auto box = new QMessageBox(QMessageBox::Information, tr("Update pending"), tr("The launcher will update when you close Minecraft."),
                                   QMessageBox::Ok, priv->parent);
        box->setAttribute(Qt::WA_DeleteOnClose);
        box->setMinimumWidth(460);
        box->adjustSize();
        box->open();  // sin bloquear: la partida y el launcher siguen funcionando
    }
}

void PrismExternalUpdater::updatesAllowedChanged(bool allowed)
{
    if (!allowed || priv->pendingTag.isEmpty()) {
        return;
    }
    auto versionTag = priv->pendingTag;
    priv->pendingTag.clear();
    qInfo() << "Minecraft closed; installing the pending update to" << versionTag;
    performUpdate(versionTag);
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

    QStringList args = { "--dir",
                         priv->dataDir.absolutePath(),
                         "--fdzlauncher-version",
                         BuildConfig.printableVersionString(),
                         "--install-version",
                         versionTag };

    proc.setProgram(priv->appDir.absoluteFilePath(exeName));
    proc.setArguments(args);
    auto result = proc.startDetached();
    if (!result) {
        // Si el actualizador no arranca, el launcher sigue abierto con la versión instalada
        qWarning() << "Failed to start updater:" << proc.error() << proc.errorString();
        return;
    }
    QCoreApplication::exit();
}
