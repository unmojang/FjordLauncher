// SPDX-License-Identifier: GPL-3.0-only
/*
 *  FDZ Launcher - ventanita con las noticias de un modpack (ver fdz/modpacks/FdzNews.h)
 */

#pragma once

#include <QDialog>
#include <QList>

#include "fdz/modpacks/FdzNews.h"

class FdzNewsDialog : public QDialog {
    Q_OBJECT
   public:
    FdzNewsDialog(const QString& packName, const QList<FdzPack::NewsItem>& news, QWidget* parent);
};
