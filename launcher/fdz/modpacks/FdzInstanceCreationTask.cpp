// SPDX-License-Identifier: GPL-3.0-only
/*
 *  FDZ Launcher - crear la instancia de un modpack (ver FdzInstanceCreationTask.h)
 */

#include "FdzInstanceCreationTask.h"

#include <QDebug>
#include <QDir>
#include <algorithm>

#include "FileSystem.h"
#include "SysInfo.h"
#include "fdz/modpacks/FdzServersDat.h"
#include "minecraft/MinecraftInstance.h"
#include "minecraft/PackProfile.h"
#include "settings/INISettingsObject.h"

namespace FdzPack {

QString loaderComponentUid(const QString& loaderType)
{
    if (loaderType == "neoforge")
        return "net.neoforged";
    if (loaderType == "forge")
        return "net.minecraftforge";
    if (loaderType == "fabric")
        return "net.fabricmc.fabric-loader";
    if (loaderType == "quilt")
        return "org.quiltmc.quilt-loader";
    return QString();
}

Memory memoryForPack(int packMinMb, int defaultMaxMb)
{
    constexpr int kJvmMinMb = 512;
    Memory memory;
    memory.maxMb = std::max(packMinMb, defaultMaxMb);
    memory.minMb = std::min(kJvmMinMb, memory.maxMb);
    return memory;
}

int maxMemoryAfterUpdate(int currentMaxMb, int packMinMb)
{
    return std::max(currentMaxMb, packMinMb);
}

int clampMemory(int requestedMb, int packMinMb, int totalRamMb)
{
    const int low = std::max(packMinMb, 0);
    const int high = totalRamMb > 0 ? std::max(totalRamMb, low) : std::max(requestedMb, low);
    return std::clamp(requestedMb, low, high);
}

}  // namespace FdzPack

FdzInstanceCreationTask::FdzInstanceCreationTask(const QString& packId, const QUrl& packFolder)
    : InstanceTask(), m_packId(packId), m_packFolder(packFolder)
{}

bool FdzInstanceCreationTask::abort()
{
    if (m_sync && m_sync->isRunning())
        return m_sync->abort();
    return Task::abort();
}

void FdzInstanceCreationTask::executeTask()
{
    const QString gameRoot = FS::PathCombine(m_stagingPath, "minecraft");
    if (!FS::ensureFolderPathExists(gameRoot)) {
        emitFailed(tr("No se pudo crear la carpeta del modpack."));
        return;
    }

    setStatus(tr("Instalando el modpack..."));
    m_sync = makeShared<FdzPackSyncTask>(m_packId, m_packFolder, gameRoot, FS::PathCombine(m_stagingPath, "fdz-estado.json"));
    connect(m_sync.get(), &Task::succeeded, this, &FdzInstanceCreationTask::onSynced);
    connect(m_sync.get(), &Task::failed, this, &FdzInstanceCreationTask::emitFailed);
    connect(m_sync.get(), &Task::aborted, this, &FdzInstanceCreationTask::emitAborted);
    connect(m_sync.get(), &Task::status, this, &FdzInstanceCreationTask::setStatus);
    connect(m_sync.get(), &Task::progress, this, &FdzInstanceCreationTask::setProgress);
    connect(m_sync.get(), &Task::stepProgress, this, &FdzInstanceCreationTask::propagateStepProgress);
    m_sync->start();
}

void FdzInstanceCreationTask::onSynced()
{
    if (!m_sync->hasMeta()) {
        emitFailed(tr("El modpack no trae sus datos (fdz.json)."));
        return;
    }
    for (const QString& error : m_sync->worldErrors())
        qWarning() << "No se pudo instalar un mundo del modpack:" << error;  // se reintenta en el primer arranque
    const FdzPack::PackMeta& meta = m_sync->meta();
    const QString loaderUid = FdzPack::loaderComponentUid(meta.loaderType);
    if (loaderUid.isEmpty()) {
        emitFailed(tr("El modpack usa un loader desconocido: %1").arg(meta.loaderType));
        return;
    }

    auto settings = std::make_unique<INISettingsObject>(FS::PathCombine(m_stagingPath, "instance.cfg"));
    auto instance = std::make_unique<MinecraftInstance>(m_globalSettings, std::move(settings), m_stagingPath);

    auto* components = instance->getPackProfile();
    components->buildingFromScratch();
    components->setComponentVersion("net.minecraft", meta.minecraft, true);
    components->setComponentVersion(loaderUid, meta.loaderVersion);

    instance->setName(meta.name);
    instance->setManagedPack("fdz", meta.id, meta.name, meta.version, meta.version);

    const FdzPack::Memory memory = FdzPack::memoryForPack(meta.ramMinMb, SysInfo::defaultMaxJvmMem());
    instance->settings()->set("OverrideMemory", true);
    instance->settings()->set("MinMemAlloc", memory.minMb);
    instance->settings()->set("MaxMemAlloc", memory.maxMb);

    instance->saveNow();

    // El servidor del pack queda en la lista de multijugador desde el primer arranque.
    if (meta.server.isValid()) {
        const auto result = FdzPack::ensureServerInFile(FS::PathCombine(m_stagingPath, "minecraft", "servers.dat"), meta.server);
        if (result == FdzPack::ServersFileResult::Failed)
            qWarning() << "No se pudo agregar el servidor del modpack a servers.dat";
    }

    setName(meta.name);  // así la carpeta de la instancia se llama como el pack
    emitSucceeded();
}
