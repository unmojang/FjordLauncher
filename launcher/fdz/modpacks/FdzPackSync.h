// SPDX-License-Identifier: GPL-3.0-only
/*
 *  FDZ Launcher - sincronización de un pack con el repo de modpacks
 *
 *  FdzPackSyncTask deja la carpeta del juego igual a la versión publicada del pack, bajando solo lo que
 *  cambió:
 *
 *    1. Pide pack.toml (10 s de espera). Si no se puede y el pack ya estaba instalado, sigue con lo
 *       instalado (jugar sin conexión). Si no estaba instalado, es un error.
 *    2. Si la versión y el índice son los mismos que los instalados, solo repara: vuelve a bajar lo que
 *       falte o haya cambiado, sin pedir el índice otra vez.
 *    3. Si no, baja index.toml (verificado contra pack.toml), los .pw.toml que cambiaron y fdz.json.
 *    4. Compara con lo instalado (FdzPackState) y baja a una carpeta temporal solo lo que falta o cambió,
 *       con su hash verificado. Nada toca la carpeta del juego hasta que todo se bajó bien.
 *    5. Mueve los archivos, borra los que el pack ya no tiene (solo los que él había instalado) y recién
 *       entonces escribe el estado.
 *
 *  Los archivos del repo se piden con `?v=<hash>` en la URL: el contenido se identifica por su hash, así
 *  que nunca se recibe una copia vieja de la caché de GitHub Pages (10 minutos).
 *
 *  planSync es la parte que decide qué hacer; se prueba aparte, con una carpeta temporal.
 */

#pragma once

#include <QStringList>

#include <functional>

#include "FdzPackState.h"
#include "FdzWorlds.h"
#include "net/NetJob.h"
#include "tasks/Task.h"

namespace FdzPack {

/**
 * Rutas que ningún pack puede escribir ni borrar: datos del jugador (partidas, capturas, logs) y
 * servers.dat, que tiene su propio paso. Se comprueba sin distinguir mayúsculas.
 */
bool isProtectedPath(const QString& path);

/** Hash de un archivo del disco; vacío si no se pudo leer. */
QByteArray hashFile(const QString& filename, QCryptographicHash::Algorithm algorithm);

struct SyncPlan {
    QList<FileRecord> keep;      // ya están bien (con sus medidas al día)
    QList<FileRecord> download;  // faltan o cambiaron
    QStringList remove;          // rutas que el pack tenía y ya no tiene
};

/**
 * Compara lo que el pack quiere (`desired`) con la carpeta del juego y con lo que se instaló antes.
 *  - Un archivo "primera vez" (preserve) se baja solo si no existe; si existe se deja como está.
 *  - Los demás se dejan si sus medidas coinciden con las guardadas, o si su hash es el esperado; si no, se bajan.
 *  - Se borra solo lo que el estado anterior había instalado y el pack ya no lista (nunca un archivo "primera vez").
 */
SyncPlan planSync(const QList<FileRecord>& desired, const InstalledState& previous, const QString& gameRoot);

}  // namespace FdzPack

class FdzPackSyncTask : public Task {
    Q_OBJECT
   public:
    enum class Outcome {
        None,
        UpToDate,      // no había nada que hacer
        Updated,       // se instaló, actualizó o reparó algo
        KeptInstalled  // no se pudo consultar o actualizar; se usa lo ya instalado (ver warning())
    };

    /**
     * `packFolder` es `<sitio>/packs/<id>/`; `gameRoot` la carpeta del juego de la instancia;
     * `stateFile` el fdz-estado.json de la instancia.
     */
    FdzPackSyncTask(const QString& packId, const QUrl& packFolder, const QString& gameRoot, const QString& stateFile);
    ~FdzPackSyncTask() override = default;

    bool canAbort() const override { return true; }
    bool abort() override;

    Outcome outcome() const { return m_outcome; }
    /** Por qué se siguió con lo instalado (solo con KeptInstalled). */
    QString warning() const { return m_warning; }
    /** Estado de la instalación al terminar (la versión que quedó). */
    const FdzPack::InstalledState& state() const { return m_state; }
    /**
     * Mundos que no se pudieron instalar (con el motivo). No impiden jugar: el resto del pack ya quedó
     * instalado y el mundo se vuelve a intentar en el próximo arranque.
     */
    const QStringList& worldErrors() const { return m_worldErrors; }
    /** fdz.json de la versión instalada; vacío si no se pudo leer. */
    bool hasMeta() const { return m_hasMeta; }
    const FdzPack::PackMeta& meta() const { return m_meta; }

   protected:
    void executeTask() override;

   private:
    using OkFn = std::function<void(const QByteArray&)>;
    using FailFn = std::function<void(const QString&)>;

    void fetch(const QString& relativePath, const QString& cacheBuster, int timeoutMs, const OkFn& ok, const FailFn& fail);
    void onPackToml(const QByteArray& data);
    void fetchIndex();
    void onIndex(const QByteArray& data);
    void fetchMetafiles();
    void fetchMeta();
    void startPlan();
    void download();
    void apply();
    void installWorlds(const QList<FdzPack::FileRecord>& installedFiles);
    void finish(const QList<FdzPack::FileRecord>& installed);
    void giveUp(const QString& reason);  // seguir con lo instalado, o fallar si no hay nada instalado
    void cleanStaging();

    QString m_id;
    QUrl m_folder;
    QString m_gameRoot;
    QString m_stateFile;

    FdzPack::InstalledState m_previous;
    bool m_hasPrevious = false;
    FdzPack::InstalledState m_state;
    FdzPack::PackToml m_pack;
    FdzPack::IndexToml m_index;
    QList<FdzPack::FileRecord> m_desired;
    QList<FdzPack::SkippedMeta> m_skipped;
    QString m_metaText;
    FdzPack::PackMeta m_meta;
    bool m_hasMeta = false;
    bool m_sameVersion = false;
    FdzPack::SyncPlan m_plan;
    FdzPack::WorldPlan m_worldPlan;
    QStringList m_worldErrors;

    Outcome m_outcome = Outcome::None;
    QString m_warning;
    bool m_timedOut = false;
    bool m_aborted = false;

    NetJob::Ptr m_job;
    QList<NetJob::Ptr> m_retired;  // trabajos terminados: se guardan hasta el final para no destruirlos desde su propia señal
};
