// SPDX-License-Identifier: GPL-3.0-only
/*
 *  FDZ Launcher - ventanita con las noticias de un modpack (ver FdzNewsDialog.h)
 */

#include "FdzNewsDialog.h"

#include <QDialogButtonBox>
#include <QTextBrowser>
#include <QVBoxLayout>

#include "FdzPalette.h"

FdzNewsDialog::FdzNewsDialog(const QString& packName, const QList<FdzPack::NewsItem>& news, QWidget* parent) : QDialog(parent)
{
    setWindowTitle(tr("Noticias de %1").arg(packName));
    resize(560, 460);

    auto* layout = new QVBoxLayout(this);
    auto* browser = new QTextBrowser(this);
    browser->setOpenLinks(false);  // las noticias son texto; ningún enlace del servidor se abre solo
    browser->setHtml(FdzPack::newsToHtml(news, Fdz::kMuted.name()));
    layout->addWidget(browser);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);
}
