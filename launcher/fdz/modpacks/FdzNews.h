// SPDX-License-Identifier: GPL-3.0-only
/*
 *  FDZ Launcher - noticias de un modpack
 *
 *  Cada pack puede tener un `news.json` en su carpeta (`packs/<id>/news.json`), que escribes a mano:
 *
 *    { "formato": 1,
 *      "noticias": [
 *        { "fecha": "2026-11-29", "titulo": "Nueva temporada", "texto": "El servidor reinicia el sábado..." }
 *      ] }
 *
 *  La ventana muestra el título de la más reciente en el pie y todas en una ventanita al hacer clic.
 *  FdzNewsTask baja el archivo y, si no hay conexión, usa la última copia buena guardada en disco.
 *  La lectura (parseNews) no toca la red ni el disco, así que se prueba sola.
 */

#pragma once

#include <QList>
#include <QString>
#include <QUrl>

#include "net/NetJob.h"
#include "tasks/Task.h"

namespace FdzPack {

struct NewsItem {
    QString date;  // "AAAA-MM-DD"
    QString title;
    QString text;
};

constexpr int kNewsFormat = 1;
constexpr int kMaxNewsItems = 20;  // las más recientes; el resto se ignora

/**
 * Lee un news.json. Las noticias sin título o con una fecha que no es AAAA-MM-DD se saltan sin invalidar las
 * demás. Quedan ordenadas de la más reciente a la más antigua (a igual fecha, la que está antes en el archivo).
 * false (con `error` en español) si no es JSON válido o es de un formato más nuevo.
 */
bool parseNews(const QByteArray& data, QList<NewsItem>& out, QString& error);

/**
 * El texto (HTML) con todas las noticias para mostrarlas en una ventanita. Todo viene de un servidor, así que
 * se escapa: ni un título ni un texto con etiquetas se interpretan como HTML.
 */
QString newsToHtml(const QList<NewsItem>& news, const QString& mutedColor);

}  // namespace FdzPack

class FdzNewsTask : public Task {
    Q_OBJECT
   public:
    /** `packFolder` es `<sitio>/packs/<id>/`. */
    FdzNewsTask(const QString& packId, const QUrl& packFolder);
    ~FdzNewsTask() override = default;

    bool canAbort() const override { return true; }
    bool abort() override;

    const QList<FdzPack::NewsItem>& news() const { return m_news; }
    /** true si no se pudo consultar el repo y se usó la última copia guardada. */
    bool fromCache() const { return m_fromCache; }

   protected:
    void executeTask() override;

   private:
    QString cachePath() const;
    void useCacheOrFail(const QString& reason);

    QString m_id;
    QUrl m_folder;
    QList<FdzPack::NewsItem> m_news;
    bool m_fromCache = false;
    bool m_timedOut = false;
    NetJob::Ptr m_job;
    QByteArray* m_response = nullptr;
};
