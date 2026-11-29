// SPDX-License-Identifier: GPL-3.0-only
/*
 *  FDZ Launcher - tema global morado y negro
 */

#pragma once

#include "ui/themes/FusionTheme.h"

class FdzTheme : public FusionTheme {
   public:
    virtual ~FdzTheme() {}

    QString id() override;
    QString name() override;
    QString tooltip() override;
    bool hasStyleSheet() override;
    QString appStyleSheet() override;
    QPalette colorScheme() override;
    double fadeAmount() override;
    QColor fadeColor() override;
};
