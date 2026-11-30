// SPDX-License-Identifier: GPL-3.0-only
/*
 *  FDZ Launcher - paso de lanzamiento que sincroniza el modpack
 *
 *  Al pulsar Jugar en un modpack de FDZ ("fdz" como tipo de pack gestionado), antes de preparar el juego
 *  se sincroniza con el repo de modpacks (FdzPackSyncTask): instala lo nuevo, repara lo que falte y
 *  actualiza. Después se aplican a la instancia las versiones de Minecraft y del loader, la versión del
 *  pack y, si el pack subió su mínimo, la RAM. Sin conexión se sigue con lo instalado.
 *
 *  Va antes de MinecraftLoadAndCheck, que es quien lee las versiones de la instancia.
 */

#pragma once

#include <launch/LaunchStep.h>

#include "fdz/modpacks/FdzPackSync.h"

class MinecraftInstance;

class FdzPackSyncStep : public LaunchStep {
    Q_OBJECT
   public:
    explicit FdzPackSyncStep(LaunchTask* parent);
    ~FdzPackSyncStep() override = default;

    void executeTask() override;
    bool canAbort() const override;
    void proceed() override;

   public slots:
    bool abort() override;

   private slots:
    void onFinished();

   private:
    void applyToInstance(const FdzPack::PackMeta& meta);

    MinecraftInstance* m_instance = nullptr;
    shared_qobject_ptr<FdzPackSyncTask> m_task;
};
