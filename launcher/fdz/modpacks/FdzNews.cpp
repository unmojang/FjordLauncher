// SPDX-License-Identifier: GPL-3.0-only
/*
 *  FDZ Launcher - noticias de un modpack (ver FdzNews.h)
 */

#include "FdzNews.h"

#include <QDebug>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QTimer>
#include <algorithm>

#include "Application.h"
#include "FileSystem.h"
#include "fdz/modpacks/FdzPackFormat.h"
#include "net/Download.h"

namespace FdzPack {

namespace {
constexpr int kMaxTitle = 120;
constexpr int kMaxText = 4000;
}  // namespace

bool parseNews(const QByteArray& data, QList<NewsItem>& out, QString& error)
{
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(data, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        error = QObject::tr("news.json no es un JSON válido.");
        return false;
    }
    const QJsonObject root = doc.object();
    const int format = root.value("formato").toInt(0);
    if (format < 1) {
        error = QObject::tr("news.json no indica su formato.");
        return false;
    }
    if (format > kNewsFormat) {
        error = QObject::tr("news.json es de un formato más nuevo. Actualiza el launcher.");
        return false;
    }

    static const QRegularExpression dateRe(R"(^\d{4}-\d{2}-\d{2}$)");
    QList<NewsItem> items;
    for (const auto& value : root.value("noticias").toArray()) {
        const QJsonObject obj = value.toObject();
        NewsItem item;
        item.date = obj.value("fecha").toString();
        item.title = obj.value("titulo").toString().trimmed();
        item.text = obj.value("texto").toString().trimmed();
        if (item.title.isEmpty() || !dateRe.match(item.date).hasMatch()) {
            qWarning() << "Noticias: se salta una entrada sin título o con una fecha que no es AAAA-MM-DD";
            continue;
        }
        item.title = item.title.left(kMaxTitle);
        item.text = item.text.left(kMaxText);
        items.append(item);
    }
    // Las fechas AAAA-MM-DD se ordenan como texto; el orden estable respeta el del archivo a igual fecha.
    std::stable_sort(items.begin(), items.end(), [](const NewsItem& a, const NewsItem& b) { return a.date > b.date; });
    if (items.size() > kMaxNewsItems)
        items = items.mid(0, kMaxNewsItems);
    out = items;
    return true;
}

QString newsToHtml(const QList<NewsItem>& news, const QString& mutedColor)
{
    QString html;
    for (const NewsItem& item : news) {
        html += QStringLiteral("<h3 style=\"margin-bottom:0\">%1</h3><p style=\"color:%2;margin-top:2px\">%3</p><p>%4</p><hr/>")
                    .arg(item.title.toHtmlEscaped(), mutedColor.toHtmlEscaped(), item.date.toHtmlEscaped(),
                         item.text.toHtmlEscaped().replace('\n', "<br/>"));
    }
    return html;
}

}  // namespace FdzPack

// ---------------------------------------------------------------------------

FdzNewsTask::FdzNewsTask(const QString& packId, const QUrl& packFolder) : Task(), m_id(packId), m_folder(packFolder) {}

QString FdzNewsTask::cachePath() const
{
    return QDir("cache").absoluteFilePath("fdz/news/" + m_id + ".json");
}

bool FdzNewsTask::abort()
{
    if (m_job && m_job->isRunning())
        m_job->abort();
    return Task::abort();
}

void FdzNewsTask::executeTask()
{
    const QUrl url = FdzPack::fileUrl(m_folder, "news.json");
    if (url.isEmpty()) {
        useCacheOrFail(tr("Dirección de noticias no válida."));
        return;
    }

    auto [download, response] = Net::Download::makeByteArray(url);
    m_response = response;
    m_job.reset(new NetJob(tr("Noticias del modpack"), APPLICATION->network()));
    m_job->addNetAction(download);

    connect(m_job.get(), &NetJob::succeeded, this, [this] {
        QList<FdzPack::NewsItem> fresh;
        QString error;
        if (!FdzPack::parseNews(*m_response, fresh, error)) {
            useCacheOrFail(error);
            return;
        }
        m_news = fresh;
        m_fromCache = false;
        try {
            FS::write(cachePath(), *m_response);  // solo se guarda una copia que se pudo leer
        } catch (const Exception& e) {
            qWarning() << "No se pudo guardar la copia de las noticias:" << e.cause();
        }
        emitSucceeded();
    });
    connect(m_job.get(), &NetJob::failed, this, [this](QString reason) { useCacheOrFail(reason); });
    connect(m_job.get(), &NetJob::aborted, this, [this] {
        if (m_timedOut)
            useCacheOrFail(tr("El repositorio de modpacks tardó demasiado en responder."));
        else
            emitAborted();
    });
    constexpr int kNewsTimeoutMs = 10000;  // sin conexión no se espera el tiempo de red normal (60 s)
    QTimer::singleShot(kNewsTimeoutMs, this, [this] {
        if (m_job && m_job->isRunning()) {
            m_timedOut = true;
            m_job->abort();
        }
    });
    m_job->start();
}

void FdzNewsTask::useCacheOrFail(const QString& reason)
{
    qWarning() << "No se pudieron consultar las noticias de" << m_id << ":" << reason;
    QList<FdzPack::NewsItem> cached;
    QString error;
    try {
        if (FdzPack::parseNews(FS::read(cachePath()), cached, error)) {
            m_news = cached;
            m_fromCache = true;
            emitSucceeded();
            return;
        }
    } catch (const Exception&) {
        // no hay copia guardada
    }
    emitFailed(reason);
}
