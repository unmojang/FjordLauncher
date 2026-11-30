// SPDX-License-Identifier: GPL-3.0-only
/*
 *  FDZ Launcher - memoria (RAM) de un modpack cerrado (ver FdzMemoryDialog.h)
 */

#include "FdzMemoryDialog.h"

#include <QDialogButtonBox>
#include <QLabel>
#include <QSpinBox>
#include <QVBoxLayout>
#include <algorithm>

#include "BaseInstance.h"
#include "FileSystem.h"
#include "HardwareInfo.h"
#include "fdz/modpacks/FdzInstanceCreationTask.h"
#include "fdz/modpacks/FdzPackState.h"
#include "settings/SettingsObject.h"

namespace {
constexpr int kStepMb = 256;

int packMinimumMb(BaseInstance* instance)
{
    FdzPack::InstalledState state;
    if (!FdzPack::InstalledState::load(FS::PathCombine(instance->instanceRoot(), "fdz-estado.json"), state))
        return 0;
    return state.ramMinimumMb();
}
}  // namespace

FdzMemoryDialog::FdzMemoryDialog(BaseInstance* instance, QWidget* parent) : QDialog(parent), m_instance(instance)
{
    setWindowTitle(tr("Memoria de %1").arg(instance->name()));

    const int packMin = packMinimumMb(instance);
    const int totalRam = static_cast<int>(HardwareInfo::totalRamMiB());
    const int current = instance->settings()->get("MaxMemAlloc").toInt();
    const int highest = totalRam > 0 ? std::max(totalRam, packMin) : std::max(current, std::max(packMin, 16384));

    auto* layout = new QVBoxLayout(this);

    QString text = tr("Cuánta memoria (RAM) puede usar el juego. Más memoria no siempre es mejor: si le das casi toda la de tu PC, "
                      "el resto del sistema se queda corto.");
    if (packMin > 0)
        text += "\n\n" + tr("Este modpack necesita al menos %1 MB.").arg(packMin);
    if (totalRam > 0)
        text += "\n" + tr("Tu PC tiene %1 MB.").arg(totalRam);
    auto* label = new QLabel(text, this);
    label->setWordWrap(true);
    layout->addWidget(label);

    m_maxMemory = new QSpinBox(this);
    m_maxMemory->setRange(packMin, highest);
    m_maxMemory->setSingleStep(kStepMb);
    m_maxMemory->setSuffix(" MB");
    m_maxMemory->setValue(FdzPack::clampMemory(current, packMin, totalRam));
    layout->addWidget(m_maxMemory);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, [this] {
        save();
        accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);
}

void FdzMemoryDialog::save()
{
    auto* settings = m_instance->settings();
    const int max = m_maxMemory->value();
    settings->set("OverrideMemory", true);
    settings->set("MaxMemAlloc", max);
    settings->set("MinMemAlloc", std::min(settings->get("MinMemAlloc").toInt(), max));
}

void FdzMemoryDialog::edit(BaseInstance* instance, QWidget* parent)
{
    FdzMemoryDialog dialog(instance, parent);
    dialog.exec();
}
