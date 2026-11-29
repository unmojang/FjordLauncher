// SPDX-License-Identifier: GPL-3.0-only

#include "FdzTranslations.h"

#include <QCoreApplication>
#include <QDebug>
#include <QLocale>
#include <QTranslator>

// Q_INIT_RESOURCE debe ir fuera de cualquier namespace (el código vive en una librería estática)
static void initTranslationResources()
{
    Q_INIT_RESOURCE(fdz_translations);
}

namespace FdzTranslations {

void install(bool setLocale)
{
    initTranslationResources();

    // El último traductor instalado es el primero que se consulta: fdz_es pasa por encima de mmc_es
    const QLatin1String files[] = { QLatin1String(":/fdz/translations/qtbase_es.qm"), QLatin1String(":/fdz/translations/mmc_es.qm"),
                                    QLatin1String(":/fdz/translations/fdz_es.qm") };
    for (const auto& file : files) {
        auto translator = new QTranslator(QCoreApplication::instance());
        if (translator->load(file) && QCoreApplication::installTranslator(translator)) {
            qDebug() << "Traducción incluida cargada:" << file;
        } else {
            qWarning() << "No se pudo cargar la traducción incluida:" << file;
            delete translator;
        }
    }
    if (setLocale) {
        QLocale::setDefault(QLocale(QLocale::Spanish));
    }
}

}  // namespace FdzTranslations
