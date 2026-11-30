// SPDX-License-Identifier: GPL-3.0-only
/*
 *  FDZ Launcher - memoria (RAM) de un modpack cerrado
 *
 *  Los modpacks de FDZ no se pueden editar (ver InstancePageProvider), pero el jugador sí puede ajustar
 *  la RAM: esta ventanita cambia el máximo de la instancia entre el mínimo que fija el pack y la RAM del PC.
 */

#pragma once

#include <QDialog>

class BaseInstance;
class QSpinBox;

class FdzMemoryDialog : public QDialog {
    Q_OBJECT
   public:
    FdzMemoryDialog(BaseInstance* instance, QWidget* parent);

    /** Abre la ventana para `instance`. */
    static void edit(BaseInstance* instance, QWidget* parent);

   private:
    void save();

    BaseInstance* m_instance;
    QSpinBox* m_maxMemory = nullptr;
};
