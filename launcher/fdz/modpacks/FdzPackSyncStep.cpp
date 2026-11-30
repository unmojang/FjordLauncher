// SPDX-License-Identifier: GPL-3.0-only
/*
 *  FDZ Launcher - paso de lanzamiento que sincroniza el modpack (ver FdzPackSyncStep.h)
 */

#include "FdzPackSyncStep.h"

#include <launch/LaunchTask.h>

#include "BuildConfig.h"
#include "FileSystem.h"
#include "SysInfo.h"
#include "fdz/modpacks/FdzInstanceCreationTask.h"
#include "fdz/modpacks/FdzPackIndex.h"
#include "fdz/modpacks/FdzServersDat.h"
#include "minecraft/MinecraftInstance.h"
#include "minecraft/PackProfile.h"

FdzPackSyncStep::FdzPackSyncStep(LaunchTask* parent) : LaunchStep(parent)
{
    m_instance = m_parent->instance();
    if (!m_instance)
        return;

    const QString id = m_instance->getManagedPackID();
    const QUrl folder = FdzPackIndex::packUrl(QUrl(BuildConfig.FDZ_PACKS_URL), id);
    m_task.reset(new FdzPackSyncTask(id, folder, m_instance->gameRoot(), FS::PathCombine(m_instance->instanceRoot(), "fdz-estado.json")));
}

void FdzPackSyncStep::executeTask()
{
    if (!m_task) {
        emitFailed(tr("No se pudo preparar la sincronización del modpack."));
        return;
    }
    if (m_state == Task::State::AbortedByUser) {
        emitFailed(tr("Task aborted."));
        return;
    }
    connect(m_task.get(), &Task::finished, this, &FdzPackSyncStep::onFinished);
    propagateFromOther(m_task.get());
    emit progressReportingRequest();
}

void FdzPackSyncStep::proceed()
{
    if (m_task)
        m_task->start();
}

void FdzPackSyncStep::onFinished()
{
    if (!m_task->wasSuccessful()) {
        const QString reason = m_task->failReason();
        m_task.reset();
        emit logLine(reason, MessageLevel::Fatal);
        emitFailed(reason);
        return;
    }

    switch (m_task->outcome()) {
        case FdzPackSyncTask::Outcome::KeptInstalled:
            emit logLine(tr("No se pudo actualizar el modpack: %1\nSe juega con la versión instalada.").arg(m_task->warning()),
                         MessageLevel::Warning);
            break;
        case FdzPackSyncTask::Outcome::Updated:
            emit logLine(tr("Modpack actualizado a la versión %1.").arg(m_task->state().version), MessageLevel::Launcher);
            break;
        default:
            emit logLine(tr("Modpack al día (versión %1).").arg(m_task->state().version), MessageLevel::Launcher);
            break;
    }

    for (const QString& error : m_task->worldErrors())
        emit logLine(tr("No se pudo instalar un mundo del modpack: %1\nSe vuelve a intentar la próxima vez que juegues.").arg(error),
                     MessageLevel::Warning);

    if (m_task->hasMeta()) {
        applyToInstance(m_task->meta());

        // El servidor del pack va a la lista de multijugador al actualizar (no en cada arranque: si el jugador
        // borra la entrada, no se le vuelve a poner hasta la próxima actualización).
        const FdzPack::ServerInfo& server = m_task->meta().server;
        if (m_task->outcome() == FdzPackSyncTask::Outcome::Updated && server.isValid()) {
            switch (FdzPack::ensureServerInFile(FS::PathCombine(m_instance->gameRoot(), "servers.dat"), server)) {
                case FdzPack::ServersFileResult::Added:
                    emit logLine(tr("Se agregó el servidor %1 a la lista de multijugador.").arg(server.name), MessageLevel::Launcher);
                    break;
                case FdzPack::ServersFileResult::Updated:
                    emit logLine(tr("Se actualizó la dirección del servidor %1 en la lista de multijugador.").arg(server.name),
                                 MessageLevel::Launcher);
                    break;
                case FdzPack::ServersFileResult::Failed:
                    emit logLine(tr("No se pudo agregar el servidor %1 a la lista de multijugador.").arg(server.name), MessageLevel::Warning);
                    break;
                case FdzPack::ServersFileResult::Unchanged:
                    break;
            }
        }
    }
    m_task.reset();
    emitSucceeded();
}

void FdzPackSyncStep::applyToInstance(const FdzPack::PackMeta& meta)
{
    auto* components = m_instance->getPackProfile();

    if (components->getComponentVersion("net.minecraft") != meta.minecraft)
        components->setComponentVersion("net.minecraft", meta.minecraft, true);

    const QString loaderUid = FdzPack::loaderComponentUid(meta.loaderType);
    bool otherLoader = false;
    for (const QString& type : { "neoforge", "forge", "fabric", "quilt" }) {
        const QString uid = FdzPack::loaderComponentUid(type);
        if (uid != loaderUid && !components->getComponentVersion(uid).isEmpty())
            otherLoader = true;
    }
    if (otherLoader) {
        // Cambiar de loader dejaría el anterior instalado y el juego roto; un pack nuevo es otro pack.
        emit logLine(tr("El modpack cambió de loader; no se puede aplicar a la instancia ya instalada."), MessageLevel::Warning);
    } else if (!loaderUid.isEmpty() && components->getComponentVersion(loaderUid) != meta.loaderVersion) {
        components->setComponentVersion(loaderUid, meta.loaderVersion);
    }

    if (m_instance->getManagedPackVersionName() != meta.version)
        m_instance->setManagedPack("fdz", meta.id, meta.name, meta.version, meta.version);

    // La RAM la puede haber cambiado el jugador: solo se sube si el pack subió su mínimo.
    auto* settings = m_instance->settings();
    if (!settings->get("OverrideMemory").toBool()) {
        const FdzPack::Memory memory = FdzPack::memoryForPack(meta.ramMinMb, SysInfo::defaultMaxJvmMem());
        settings->set("OverrideMemory", true);
        settings->set("MinMemAlloc", memory.minMb);
        settings->set("MaxMemAlloc", memory.maxMb);
    } else {
        const int current = settings->get("MaxMemAlloc").toInt();
        const int wanted = FdzPack::maxMemoryAfterUpdate(current, meta.ramMinMb);
        if (wanted != current) {
            emit logLine(tr("El modpack necesita al menos %1 MB de RAM; se subió el máximo de %2 MB.").arg(wanted).arg(current),
                         MessageLevel::Launcher);
            settings->set("MaxMemAlloc", wanted);
        }
    }
}

bool FdzPackSyncStep::canAbort() const
{
    return m_task ? m_task->canAbort() : true;
}

bool FdzPackSyncStep::abort()
{
    if (m_task && m_task->canAbort())
        return m_task->abort();
    return Task::abort();
}
