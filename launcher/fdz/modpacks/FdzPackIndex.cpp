// SPDX-License-Identifier: GPL-3.0-only
/*
 *  FDZ Launcher - índice general de modpacks (ver FdzPackIndex.h)
 */

#include "FdzPackIndex.h"

#include <QDebug>
#include <QCryptographicHash>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>
#include <QTimer>

#include "Application.h"
#include "BuildConfig.h"
#include "FdzPackFormat.h"
#include "FileSystem.h"
#include "net/Download.h"

namespace {

// Tiempo máximo para consultar el índice antes de seguir con la copia guardada.
constexpr int kIndexTimeoutMs = 10000;

bool isLoaderType(const QString& type)
{
    static const QSet<QString> known{ "neoforge", "forge", "fabric", "quilt" };
    return known.contains(type);
}

bool isSha256Hex(const QString& text)
{
    static const QRegularExpression re("^[0-9a-f]{64}$");
    return re.match(text).hasMatch();
}

// Devuelve false (y deja el motivo en `why`) si la entrada no sirve y hay que saltarla.
bool parseEntry(const QJsonObject& obj, FdzPackEntry& entry, QString& why)
{
    entry.id = obj.value("id").toString();
    if (!FdzPackIndex::isValidId(entry.id)) {
        why = QStringLiteral("id inválido");
        return false;
    }

    entry.hidden = obj.value("oculto").toBool(false);
    entry.name = obj.value("nombre").toString();
    entry.description = obj.value("descripcion").toString();
    entry.icon = obj.value("icono").toString();
    entry.version = obj.value("version").toString();
    entry.minecraft = obj.value("minecraft").toString();
    entry.updated = obj.value("actualizado").toString();
    entry.notes = obj.value("notas").toString();
    // El ícono se pide al servidor con esta ruta: tiene que quedarse dentro de la carpeta del pack.
    if (!entry.icon.isEmpty() && !FdzPack::isSafeRelativePath(entry.icon))
        entry.icon.clear();

    const QJsonObject loader = obj.value("loader").toObject();
    entry.loaderType = loader.value("tipo").toString().toLower();
    entry.loaderVersion = loader.value("version").toString();

    if (entry.hidden) {
        // Un pack oculto solo se puede abrir con su código: sin hash no hay forma de desbloquearlo.
        entry.codeHash = obj.value("codigo-hash").toString().toLower();
        if (!isSha256Hex(entry.codeHash)) {
            why = QStringLiteral("pack oculto sin un codigo-hash válido");
            return false;
        }
        return true;
    }

    if (entry.name.isEmpty() || entry.version.isEmpty() || entry.minecraft.isEmpty()) {
        why = QStringLiteral("faltan nombre, version o minecraft");
        return false;
    }
    if (!isLoaderType(entry.loaderType) || entry.loaderVersion.isEmpty()) {
        why = QStringLiteral("loader no válido");
        return false;
    }
    return true;
}

}  // namespace

bool FdzPackIndex::isValidId(const QString& id)
{
    static const QRegularExpression re("^[a-z0-9][a-z0-9-]{0,63}$");
    return re.match(id).hasMatch();
}

QUrl FdzPackIndex::packUrl(const QUrl& site, const QString& id)
{
    if (!isValidId(id) || !site.isValid() || site.isEmpty())
        return QUrl();
    QUrl url = site;
    QString path = url.path();
    if (!path.endsWith('/'))
        path += '/';
    url.setPath(path + "packs/" + id + "/");
    return url;
}

QString FdzPackIndex::codeHash(const QString& code)
{
    const QString normalized = code.trimmed().toLower();
    if (normalized.isEmpty())
        return QString();
    return QString::fromLatin1(QCryptographicHash::hash(normalized.toUtf8(), QCryptographicHash::Sha256).toHex());
}

const FdzPackEntry* FdzPackIndex::findHiddenByCode(const QString& code) const
{
    const QString hash = codeHash(code);
    if (hash.isEmpty())
        return nullptr;
    for (const auto& pack : packs) {
        if (pack.hidden && pack.codeHash == hash)
            return &pack;
    }
    return nullptr;
}

FdzPackEntry FdzPackIndex::hiddenEntryFromMeta(const FdzPackEntry& stub, const FdzPack::PackMeta& meta)
{
    FdzPackEntry entry = stub;  // conserva el id y el hash del código
    entry.name = meta.name;
    entry.description = meta.description;
    entry.icon = meta.icon;
    entry.version = meta.version;
    entry.minecraft = meta.minecraft;
    entry.loaderType = meta.loaderType;
    entry.loaderVersion = meta.loaderVersion;
    entry.updated = meta.updated;
    entry.notes = meta.notes;
    entry.hidden = true;
    return entry;
}

const FdzPackEntry* FdzPackIndex::find(const QString& id) const
{
    for (const auto& pack : packs) {
        if (pack.id == id)
            return &pack;
    }
    return nullptr;
}

bool FdzPackIndex::parse(const QByteArray& data, FdzPackIndex& out, QString& error)
{
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(data, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        error = QObject::tr("El índice de modpacks no es un JSON válido.");
        return false;
    }

    const QJsonObject root = doc.object();
    const int format = root.value("formato").toInt(0);
    if (format < 1) {
        error = QObject::tr("El índice de modpacks no indica su formato.");
        return false;
    }
    if (format > kFormat) {
        error = QObject::tr("El índice de modpacks es de un formato más nuevo. Actualiza el launcher.");
        return false;
    }

    out.packs.clear();
    QSet<QString> seen;
    const QJsonArray array = root.value("packs").toArray();
    for (const auto& value : array) {
        FdzPackEntry entry;
        QString why;
        if (!parseEntry(value.toObject(), entry, why)) {
            qWarning() << "Índice de modpacks: se salta una entrada (" << why << ")";
            continue;
        }
        if (seen.contains(entry.id)) {
            qWarning() << "Índice de modpacks: id repetido, se salta:" << entry.id;
            continue;
        }
        seen.insert(entry.id);
        out.packs.append(entry);
    }
    return true;
}

// ---------------------------------------------------------------------------

FdzPackIndexTask::FdzPackIndexTask(const QUrl& site) : Task(), m_site(site.isEmpty() ? QUrl(BuildConfig.FDZ_PACKS_URL) : site) {}

QString FdzPackIndexTask::cachePath()
{
    return QDir("cache").absoluteFilePath("fdz/index.json");
}

void FdzPackIndexTask::executeTask()
{
    setStatus(tr("Consultando los modpacks..."));

    QUrl url = m_site;
    QString path = url.path();
    if (!path.endsWith('/'))
        path += '/';
    url.setPath(path + "index.json");

    auto [download, response] = Net::Download::makeByteArray(url);
    m_response = response;

    m_job.reset(new NetJob(tr("Índice de modpacks"), APPLICATION->network()));
    m_job->addNetAction(download);

    connect(m_job.get(), &NetJob::succeeded, this, [this] {
        FdzPackIndex fresh;
        QString error;
        if (!FdzPackIndex::parse(*m_response, fresh, error)) {
            useCacheOrFail(error);
            return;
        }
        m_index = fresh;
        m_fromCache = false;
        try {
            // Solo se guarda una copia que se pudo leer; así la copia de respaldo siempre sirve.
            FS::write(cachePath(), *m_response);
        } catch (const Exception& e) {
            qWarning() << "No se pudo guardar la copia del índice de modpacks:" << e.cause();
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

    // Sin conexión o con conexión muy lenta no se espera el tiempo de red normal (60 s).
    QTimer::singleShot(kIndexTimeoutMs, this, [this] {
        if (m_job && m_job->isRunning()) {
            m_timedOut = true;
            m_job->abort();
        }
    });

    m_job->start();
}

bool FdzPackIndexTask::abort()
{
    if (m_job && m_job->isRunning())
        m_job->abort();
    return Task::abort();
}

void FdzPackIndexTask::useCacheOrFail(const QString& reason)
{
    qWarning() << "No se pudo consultar el índice de modpacks:" << reason;

    FdzPackIndex cached;
    QString error;
    try {
        const QByteArray data = FS::read(cachePath());
        if (FdzPackIndex::parse(data, cached, error)) {
            m_index = cached;
            m_fromCache = true;
            emitSucceeded();
            return;
        }
    } catch (const Exception&) {
        // no hay copia guardada
    }
    emitFailed(tr("No se pudo consultar el repositorio de modpacks y no hay una copia guardada.\n%1").arg(reason));
}
