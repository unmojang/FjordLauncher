// SPDX-License-Identifier: GPL-3.0-only
/*
 *  FDZ Launcher - sincronización de un pack con el repo de modpacks (ver FdzPackSync.h)
 */

#include "FdzPackSync.h"

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QPointer>
#include <QSet>
#include <QTimer>
#include <QtConcurrent>

#include "Application.h"
#include "FileSystem.h"
#include "net/ChecksumValidator.h"
#include "net/Download.h"

namespace FdzPack {

namespace {

// Tiempo máximo para saber si el pack cambió; si el repo no responde se sigue con lo instalado.
constexpr int kCheckTimeoutMs = 10000;

QString lowerKey(const QString& path)
{
    return path.toLower();
}

}  // namespace

bool isProtectedPath(const QString& path)
{
    const QString lower = path.toLower();
    if (lower == "servers.dat" || lower == "servers.dat_old")
        return true;
    static const QSet<QString> folders{ "saves", "screenshots", "logs", "crash-reports", "server-resource-packs" };
    return folders.contains(lower.section('/', 0, 0));
}

QByteArray hashFile(const QString& filename, QCryptographicHash::Algorithm algorithm)
{
    QFile file(filename);
    if (!file.open(QIODevice::ReadOnly))
        return QByteArray();
    QCryptographicHash hash(algorithm);
    if (!hash.addData(&file))
        return QByteArray();
    return hash.result();
}

SyncPlan planSync(const QList<FileRecord>& desired, const InstalledState& previous, const QString& gameRoot)
{
    SyncPlan plan;
    const QDir root(gameRoot);

    QSet<QString> wanted;
    for (const FileRecord& want : desired) {
        wanted.insert(lowerKey(want.path));

        const QString local = root.absoluteFilePath(want.path);
        const QFileInfo info(local);
        const bool exists = info.isFile();

        if (want.preserve) {
            // "Solo la primera vez": si ya existe es del jugador y no se toca.
            if (exists)
                plan.keep.append(want);
            else
                plan.download.append(want);
            continue;
        }
        if (!exists) {
            plan.download.append(want);
            continue;
        }

        const qint64 size = info.size();
        const qint64 modified = info.lastModified().toMSecsSinceEpoch();
        const FileRecord* old = previous.find(want.path);
        FileRecord record = want;
        record.size = size;
        record.modified = modified;

        // Mismo archivo que se instaló antes, sin tocar desde entonces: no hace falta calcular su hash.
        if (old && !old->preserve && old->hash.algorithm == want.hash.algorithm && old->hash.bytes == want.hash.bytes &&
            old->size == size && old->modified == modified) {
            plan.keep.append(record);
            continue;
        }
        if (hashFile(local, want.hash.algorithm) == want.hash.bytes)
            plan.keep.append(record);
        else
            plan.download.append(want);
    }

    for (const FileRecord& old : previous.files) {
        if (old.preserve || wanted.contains(lowerKey(old.path)))
            continue;
        if (!isSafeRelativePath(old.path) || isProtectedPath(old.path))
            continue;
        plan.remove.append(old.path);
    }
    return plan;
}

}  // namespace FdzPack

// ---------------------------------------------------------------------------

using namespace FdzPack;

FdzPackSyncTask::FdzPackSyncTask(const QString& packId, const QUrl& packFolder, const QString& gameRoot, const QString& stateFile)
    : Task(), m_id(packId), m_folder(packFolder), m_gameRoot(gameRoot), m_stateFile(stateFile)
{}

bool FdzPackSyncTask::abort()
{
    m_aborted = true;
    if (m_job && m_job->isRunning()) {
        m_job->abort();
        return true;
    }
    return Task::abort();
}

void FdzPackSyncTask::executeTask()
{
    m_hasPrevious = InstalledState::load(m_stateFile, m_previous) && m_previous.packId == m_id && m_previous.complete;
    if (!m_hasPrevious)
        m_previous = InstalledState();

    setStatus(tr("Buscando actualizaciones del modpack..."));
    fetch("pack.toml", QString(), kCheckTimeoutMs, [this](const QByteArray& data) { onPackToml(data); },
          [this](const QString& reason) { giveUp(reason); });
}

void FdzPackSyncTask::fetch(const QString& relativePath, const QString& cacheBuster, int timeoutMs, const OkFn& ok, const FailFn& fail)
{
    QUrl url = fileUrl(m_folder, relativePath);
    if (url.isEmpty()) {
        fail(tr("Ruta no válida en el pack: %1").arg(relativePath));
        return;
    }
    if (!cacheBuster.isEmpty())
        url.setQuery("v=" + QString::fromLatin1(QUrl::toPercentEncoding(cacheBuster)));

    auto [download, response] = Net::Download::makeByteArray(url);
    if (m_job)
        m_retired.append(m_job);
    m_timedOut = false;
    m_job.reset(new NetJob(tr("Modpack: %1").arg(relativePath), APPLICATION->network()));
    m_job->addNetAction(download);

    QByteArray* body = response;  // vive mientras viva la descarga, que la guarda el trabajo
    connect(m_job.get(), &NetJob::succeeded, this, [body, ok] { ok(*body); });
    connect(m_job.get(), &NetJob::failed, this, [fail](QString reason) { fail(reason); });
    connect(m_job.get(), &NetJob::aborted, this, [this, fail] {
        if (m_timedOut) {
            m_timedOut = false;
            fail(tr("El repositorio de modpacks tardó demasiado en responder."));
        } else {
            cleanStaging();
            emitAborted();
        }
    });

    if (timeoutMs > 0) {
        QPointer<NetJob> guard(m_job.get());
        QTimer::singleShot(timeoutMs, this, [this, guard] {
            if (guard && guard.data() == m_job.get() && guard->isRunning()) {
                m_timedOut = true;
                guard->abort();
            }
        });
    }
    m_job->start();
}

void FdzPackSyncTask::onPackToml(const QByteArray& data)
{
    QString error;
    if (!parsePackToml(data, m_pack, error)) {
        giveUp(error);
        return;
    }

    m_sameVersion = m_hasPrevious && m_previous.version == m_pack.version && m_previous.indexHash == m_pack.indexHash.hex();
    if (m_sameVersion) {
        // Misma versión: la lista de archivos ya está en el estado; solo hay que repararla si hace falta.
        m_desired = m_previous.files;
        m_skipped = m_previous.skipped;
        m_metaText = m_previous.metaText;
        m_hasMeta = parsePackMeta(m_metaText.toUtf8(), m_meta, error);
        startPlan();
        return;
    }
    fetchIndex();
}

void FdzPackSyncTask::fetchIndex()
{
    setStatus(tr("Descargando la lista de archivos del modpack..."));
    fetch(m_pack.indexFile, m_pack.indexHash.hex().left(16), 0, [this](const QByteArray& data) { onIndex(data); },
          [this](const QString& reason) { giveUp(reason); });
}

void FdzPackSyncTask::onIndex(const QByteArray& data)
{
    // pack.toml fija el hash de index.toml: así se sabe que son de la misma publicación.
    if (QCryptographicHash::hash(data, m_pack.indexHash.algorithm) != m_pack.indexHash.bytes) {
        giveUp(tr("El índice del modpack no coincide con su hash."));
        return;
    }
    QString error;
    if (!parseIndexToml(data, m_index, error)) {
        giveUp(error);
        return;
    }

    m_desired.clear();
    m_skipped.clear();
    for (const IndexEntry& entry : m_index.files) {
        if (isProtectedPath(entry.file)) {
            giveUp(tr("El modpack intenta escribir en una ruta protegida: %1").arg(entry.file));
            return;
        }
        if (entry.metafile) {
            continue;  // los mods se resuelven en fetchMetafiles
        }
        FileRecord record;
        record.path = entry.file;
        record.url = fileUrl(m_folder, entry.file);
        record.url.setQuery("v=" + entry.hash.hex().left(16));
        record.hash = entry.hash;
        record.preserve = entry.preserve;
        m_desired.append(record);
    }
    fetchMetafiles();
}

void FdzPackSyncTask::fetchMetafiles()
{
    struct Pending {
        IndexEntry entry;
        QByteArray* data;
    };
    auto pending = std::make_shared<QList<Pending>>();

    if (m_job)
        m_retired.append(m_job);
    m_job.reset(new NetJob(tr("Mods del modpack"), APPLICATION->network()));

    for (const IndexEntry& entry : m_index.files) {
        if (!entry.metafile)
            continue;
        const QString hex = entry.hash.hex();

        // Si el .pw.toml no cambió desde la última vez, se reutiliza lo que ya se sabía del mod.
        if (m_hasPrevious) {
            if (const SkippedMeta* skipped = m_previous.findSkipped(entry.file); skipped && skipped->hash == hex) {
                m_skipped.append(*skipped);
                continue;
            }
            bool reused = false;
            for (const FileRecord& old : m_previous.files) {
                if (old.source == entry.file && old.sourceHash == hex) {
                    FileRecord record = old;
                    record.size = -1;
                    record.modified = -1;
                    m_desired.append(record);
                    reused = true;
                }
            }
            if (reused)
                continue;
        }

        QUrl url = fileUrl(m_folder, entry.file);
        url.setQuery("v=" + hex.left(16));
        auto [download, response] = Net::Download::makeByteArray(url);
        m_job->addNetAction(download);
        pending->append({ entry, response });
    }

    if (pending->isEmpty()) {
        fetchMeta();
        return;
    }

    setStatus(tr("Consultando %1 mods del modpack...").arg(pending->size()));
    connect(m_job.get(), &NetJob::progress, this, &FdzPackSyncTask::setProgress);
    connect(m_job.get(), &NetJob::failed, this, [this](QString reason) { giveUp(reason); });
    connect(m_job.get(), &NetJob::aborted, this, [this] {
        cleanStaging();
        emitAborted();
    });
    connect(m_job.get(), &NetJob::succeeded, this, [this, pending] {
        for (const Pending& item : *pending) {
            const QString hex = item.entry.hash.hex();
            // Cada .pw.toml tiene que ser exactamente el que lista el índice.
            if (QCryptographicHash::hash(*item.data, item.entry.hash.algorithm) != item.entry.hash.bytes) {
                giveUp(tr("El archivo %1 no coincide con su hash.").arg(item.entry.file));
                return;
            }
            ModMeta mod;
            QString error;
            if (!parseModToml(*item.data, mod, error)) {
                giveUp(tr("%1: %2").arg(item.entry.file, error));
                return;
            }
            if (!mod.installsOnClient()) {
                m_skipped.append({ item.entry.file, hex });
                continue;
            }
            FileRecord record;
            record.path = ModMeta::installPath(item.entry.file, mod.filename);
            if (isProtectedPath(record.path)) {
                giveUp(tr("El modpack intenta escribir en una ruta protegida: %1").arg(record.path));
                return;
            }
            record.url = mod.url;
            record.hash = mod.hash;
            record.source = item.entry.file;
            record.sourceHash = hex;
            m_desired.append(record);
        }
        fetchMeta();
    });
    m_job->start();
}

void FdzPackSyncTask::fetchMeta()
{
    // Dos entradas no pueden terminar en la misma ruta.
    QSet<QString> seen;
    for (const FileRecord& record : m_desired) {
        if (seen.contains(lowerKey(record.path))) {
            giveUp(tr("El modpack instala dos veces el mismo archivo: %1").arg(record.path));
            return;
        }
        seen.insert(lowerKey(record.path));
    }

    fetch("fdz.json", m_pack.version + "-" + m_pack.indexHash.hex().left(16), 0,
          [this](const QByteArray& data) {
              QString error;
              PackMeta meta;
              if (!parsePackMeta(data, meta, error)) {
                  giveUp(error);
                  return;
              }
              if (meta.id != m_id || meta.version != m_pack.version) {
                  giveUp(tr("Los datos del modpack no corresponden a la versión publicada."));
                  return;
              }
              m_meta = meta;
              m_hasMeta = true;
              m_metaText = QString::fromUtf8(data);
              startPlan();
          },
          [this](const QString& reason) { giveUp(reason); });
}

void FdzPackSyncTask::startPlan()
{
    setStatus(tr("Comprobando los archivos del modpack..."));
    m_plan = planSync(m_desired, m_hasPrevious ? m_previous : InstalledState(), m_gameRoot);
    m_worldPlan = m_hasMeta ? planWorlds(m_meta, m_hasPrevious ? m_previous.worlds : QMap<QString, QString>(), m_gameRoot) : WorldPlan();

    if (m_plan.download.isEmpty() && m_worldPlan.actions.isEmpty()) {
        apply();
        return;
    }
    download();
}

void FdzPackSyncTask::download()
{
    cleanStaging();
    const QString staging = QFileInfo(m_stateFile).dir().absoluteFilePath(".fdz-staging");
    QDir().mkpath(staging);

    if (m_job)
        m_retired.append(m_job);
    m_job.reset(new NetJob(tr("Archivos del modpack"), APPLICATION->network()));
    for (int i = 0; i < m_plan.download.size(); ++i) {
        const FileRecord& record = m_plan.download[i];
        auto download = Net::Download::makeFile(record.url, QDir(staging).absoluteFilePath(QString::number(i) + ".part"),
                                                Net::Download::Option::AutoRetry);
        download->addValidator(new Net::ChecksumValidator(record.hash.algorithm, record.hash.bytes));
        m_job->addNetAction(download);
    }
    // Los mundos van en el mismo trabajo: el .zip de cada uno, verificado con su sha256.
    for (int i = 0; i < m_worldPlan.actions.size(); ++i) {
        const WorldFile& world = m_worldPlan.actions[i].world;
        QUrl url = fileUrl(m_folder, world.file);
        url.setQuery("v=" + world.sha256.hex().left(16));
        auto download = Net::Download::makeFile(url, QDir(staging).absoluteFilePath("mundo-" + QString::number(i) + ".zip"),
                                                Net::Download::Option::AutoRetry);
        download->addValidator(new Net::ChecksumValidator(world.sha256.algorithm, world.sha256.bytes));
        m_job->addNetAction(download);
    }

    setStatus(m_worldPlan.actions.isEmpty() ? tr("Descargando %1 archivos del modpack...").arg(m_plan.download.size())
                                            : tr("Descargando %1 archivos y %2 mundos del modpack...")
                                                  .arg(m_plan.download.size())
                                                  .arg(m_worldPlan.actions.size()));
    connect(m_job.get(), &NetJob::progress, this, &FdzPackSyncTask::setProgress);
    connect(m_job.get(), &NetJob::stepProgress, this, &FdzPackSyncTask::propagateStepProgress);
    connect(m_job.get(), &NetJob::succeeded, this, [this] { apply(); });
    connect(m_job.get(), &NetJob::failed, this, [this](QString reason) { giveUp(reason); });
    connect(m_job.get(), &NetJob::aborted, this, [this] {
        cleanStaging();
        emitAborted();
    });
    m_job->start();
}

void FdzPackSyncTask::apply()
{
    setStatus(tr("Instalando los archivos del modpack..."));
    const QDir root(m_gameRoot);
    const QString staging = QFileInfo(m_stateFile).dir().absoluteFilePath(".fdz-staging");

    if (m_sameVersion && m_plan.download.isEmpty() && m_plan.remove.isEmpty() && m_worldPlan.actions.isEmpty() &&
        !m_worldPlan.installedChanged) {
        m_state = m_previous;
        m_outcome = Outcome::UpToDate;
        emitSucceeded();
        return;
    }

    // Todo se bajó bien: recién ahora se toca la carpeta del juego.
    QList<FileRecord> installed = m_plan.keep;
    for (int i = 0; i < m_plan.download.size(); ++i) {
        FileRecord record = m_plan.download[i];
        const QString source = QDir(staging).absoluteFilePath(QString::number(i) + ".part");
        const QString dest = root.absoluteFilePath(record.path);
        if (!FS::ensureFilePathExists(dest)) {
            emitFailed(tr("No se pudo crear la carpeta de %1.").arg(record.path));
            return;
        }
        if (QFile::exists(dest) && !QFile::remove(dest)) {
            emitFailed(tr("No se pudo reemplazar %1. ¿Está abierto el juego?").arg(record.path));
            return;
        }
        if (!QFile::rename(source, dest)) {
            emitFailed(tr("No se pudo instalar %1.").arg(record.path));
            return;
        }
        const QFileInfo info(dest);
        record.size = info.size();
        record.modified = info.lastModified().toMSecsSinceEpoch();
        installed.append(record);
    }

    for (const QString& path : m_plan.remove) {
        const QString file = root.absoluteFilePath(path);
        if (QFile::exists(file) && !QFile::remove(file))
            qWarning() << "No se pudo borrar un archivo que el modpack ya no tiene:" << file;
    }
    installWorlds(installed);
}

void FdzPackSyncTask::installWorlds(const QList<FileRecord>& installedFiles)
{
    if (m_worldPlan.actions.isEmpty()) {
        finish(installedFiles);
        return;
    }

    // Extraer un mundo puede tardar varios segundos: se hace en otro hilo para que la ventana no se congele.
    setStatus(tr("Instalando los mundos del modpack..."));
    struct Result {
        QStringList done;
        QStringList errors;
    };
    const QList<WorldAction> actions = m_worldPlan.actions;
    const QString staging = QFileInfo(m_stateFile).dir().absoluteFilePath(".fdz-staging");
    const QString gameRoot = m_gameRoot;

    auto* watcher = new QFutureWatcher<Result>(this);
    connect(watcher, &QFutureWatcher<Result>::finished, this, [this, watcher, installedFiles] {
        const Result result = watcher->result();
        watcher->deleteLater();
        for (const QString& name : result.done) {
            for (const WorldAction& action : std::as_const(m_worldPlan.actions)) {
                if (action.world.name == name)
                    m_worldPlan.installed.insert(name, action.world.sha256.hex());
            }
        }
        m_worldErrors = result.errors;
        finish(installedFiles);
    });
    watcher->setFuture(QtConcurrent::run([actions, staging, gameRoot]() {
        Result result;
        for (int i = 0; i < actions.size(); ++i) {
            QString error;
            if (installWorld(actions[i], QDir(staging).absoluteFilePath("mundo-" + QString::number(i) + ".zip"), gameRoot, error))
                result.done.append(actions[i].world.name);
            else
                result.errors.append(error);
        }
        return result;
    }));
}

void FdzPackSyncTask::finish(const QList<FileRecord>& installed)
{
    cleanStaging();

    m_state = InstalledState();
    m_state.packId = m_id;
    m_state.version = m_pack.version;
    m_state.indexHash = m_pack.indexHash.hex();
    m_state.complete = true;
    m_state.metaText = m_metaText;
    m_state.files = installed;
    m_state.skipped = m_skipped;
    m_state.worlds = m_worldPlan.installed;
    if (!m_state.save(m_stateFile))
        qWarning() << "No se pudo guardar el estado del modpack en" << m_stateFile;

    m_outcome = Outcome::Updated;
    emitSucceeded();
}

void FdzPackSyncTask::giveUp(const QString& reason)
{
    cleanStaging();
    qWarning() << "Modpack" << m_id << ": no se pudo sincronizar:" << reason;
    m_warning = reason;

    if (m_hasPrevious) {
        // Hay una versión instalada que se puede jugar: sin conexión o con un repo roto, se sigue con ella.
        m_state = m_previous;
        QString ignored;
        m_hasMeta = parsePackMeta(m_previous.metaText.toUtf8(), m_meta, ignored);
        m_outcome = Outcome::KeptInstalled;
        emitSucceeded();
        return;
    }
    emitFailed(tr("No se pudo instalar el modpack.\n%1").arg(reason));
}

void FdzPackSyncTask::cleanStaging()
{
    QDir(QFileInfo(m_stateFile).dir().absoluteFilePath(".fdz-staging")).removeRecursively();
}
