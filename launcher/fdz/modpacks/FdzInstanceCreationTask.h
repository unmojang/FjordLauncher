// SPDX-License-Identifier: GPL-3.0-only
/*
 *  FDZ Launcher - crear la instancia de un modpack
 *
 *  El jugador no arma nada: al elegir un pack que no tiene, FdzInstanceCreationTask sincroniza los
 *  archivos del pack (FdzPackSyncTask) dentro de una instancia nueva y la deja lista:
 *    - versión de Minecraft y del loader (NeoForge, Forge, Fabric o Quilt) según fdz.json,
 *    - marcada como pack gestionado ("fdz") con el id y la versión del pack,
 *    - con la RAM por defecto del pack (ver memoryForPack).
 *  Las librerías y los assets del juego, y Java, se descargan en el primer arranque como en cualquier
 *  instancia. Se usa con InstanceList::wrapInstanceTask, que la mueve a su lugar al terminar.
 */

#pragma once

#include <QString>
#include <QUrl>

#include "InstanceTask.h"
#include "fdz/modpacks/FdzPackSync.h"

namespace FdzPack {

/** Componente del PackProfile para un loader de fdz.json ("neoforge" -> "net.neoforged"); vacío si no se conoce. */
QString loaderComponentUid(const QString& loaderType);

struct Memory {
    int minMb = 0;
    int maxMb = 0;
};

/**
 * RAM de la instancia: la que el launcher usaría por defecto en este PC (`defaultMaxMb`), pero nunca
 * menos que el mínimo que fija el pack. La mínima de la JVM es la de siempre (512 MB) salvo que el
 * máximo sea menor. El jugador puede cambiarla después; solo se vuelve a subir si el pack sube su mínimo.
 */
Memory memoryForPack(int packMinMb, int defaultMaxMb);

/** RAM máxima tras actualizar el pack: la que tenga el jugador, salvo que el pack ahora pida más. Nunca baja. */
int maxMemoryAfterUpdate(int currentMaxMb, int packMinMb);

/**
 * RAM máxima que el jugador puede elegir: entre el mínimo del pack y la RAM del PC (si no se conoce, sin
 * tope). Si el PC tiene menos que el mínimo del pack, manda el mínimo.
 */
int clampMemory(int requestedMb, int packMinMb, int totalRamMb);

}  // namespace FdzPack

class FdzInstanceCreationTask : public InstanceTask {
    Q_OBJECT
   public:
    /** `packFolder` es `<sitio>/packs/<id>/` (FdzPackIndex::packUrl). */
    FdzInstanceCreationTask(const QString& packId, const QUrl& packFolder);
    ~FdzInstanceCreationTask() override = default;

    bool canAbort() const override { return true; }
    bool abort() override;

   protected:
    void executeTask() override;

   private:
    void onSynced();

    QString m_packId;
    QUrl m_packFolder;
    shared_qobject_ptr<FdzPackSyncTask> m_sync;
};
