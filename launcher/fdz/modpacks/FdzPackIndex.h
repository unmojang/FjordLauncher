// SPDX-License-Identifier: GPL-3.0-only
/*
 *  FDZ Launcher - índice general de modpacks
 *
 *  El repo de modpacks (servido con GitHub Pages) publica un `index.json` con la lista de packs:
 *
 *    {
 *      "formato": 1,
 *      "packs": [
 *        { "id": "keo-1211", "nombre": "...", "descripcion": "...", "icono": "icon.png",
 *          "version": "1.4.0", "minecraft": "1.21.1",
 *          "loader": { "tipo": "neoforge", "version": "21.1.266" },
 *          "actualizado": "2026-11-29", "notas": "Se agregó X" },
 *        { "id": "h-7f3a9c", "oculto": true, "codigo-hash": "<sha256 del código>" }
 *      ]
 *    }
 *
 *  Cada pack vive en `packs/<id>/` dentro del sitio. Los packs ocultos solo traen id, `oculto` y el hash
 *  de su código; el resto de sus datos está dentro de su carpeta.
 *
 *  La lectura (FdzPackIndex::parse) no toca la red ni el disco, así que se prueba sola. FdzPackIndexTask
 *  baja el índice y, si no hay conexión, usa la última copia buena guardada en disco.
 */

#pragma once

#include <QList>
#include <QString>
#include <QUrl>

#include "net/NetJob.h"
#include "tasks/Task.h"

namespace FdzPack {
struct PackMeta;
}

struct FdzPackEntry {
    QString id;
    QString name;
    QString description;
    QString icon;  // ruta relativa a la carpeta del pack
    QString version;
    QString minecraft;
    QString loaderType;  // neoforge, forge, fabric o quilt
    QString loaderVersion;
    QString updated;
    QString notes;  // novedades de la última versión (texto corto)
    bool hidden = false;
    QString codeHash;  // sha256 en hexadecimal; solo en packs ocultos
};

class FdzPackIndex {
   public:
    /** Versión del formato de index.json que entiende este launcher. */
    static constexpr int kFormat = 1;

    /**
     * Lee un index.json. Falla (false y `error` en español) si no es JSON, si falta el formato o si es
     * de una versión más nueva. Las entradas sueltas que estén mal se saltan sin invalidar el resto.
     */
    static bool parse(const QByteArray& data, FdzPackIndex& out, QString& error);

    /** Los ids se usan en URLs y rutas de disco: solo minúsculas, números y guiones. */
    static bool isValidId(const QString& id);

    /** Carpeta del pack dentro del sitio: `<sitio>/packs/<id>/`. */
    static QUrl packUrl(const QUrl& site, const QString& id);

    const FdzPackEntry* find(const QString& id) const;

    /**
     * Hash (sha256 en hexadecimal) con el que se compara un código de acceso: el del código sin espacios a los
     * lados y en minúsculas, así da igual cómo lo escriba el jugador. Un código vacío no tiene hash.
     */
    static QString codeHash(const QString& code);

    /** El pack oculto que se abre con este código, o nullptr. Como el repo es público, esto solo esconde, no protege. */
    const FdzPackEntry* findHiddenByCode(const QString& code) const;

    /**
     * Completa un pack oculto con los datos de su fdz.json (la entrada del índice solo trae el id y el hash del
     * código), para mostrarlo como cualquier otro pack una vez desbloqueado.
     */
    static FdzPackEntry hiddenEntryFromMeta(const FdzPackEntry& stub, const FdzPack::PackMeta& meta);

    QList<FdzPackEntry> packs;
};

class FdzPackIndexTask : public Task {
    Q_OBJECT
   public:
    /** Con `site` vacío usa el sitio de modpacks de la compilación (BuildConfig.FDZ_PACKS_URL). */
    explicit FdzPackIndexTask(const QUrl& site = QUrl());
    ~FdzPackIndexTask() override = default;

    bool canAbort() const override { return true; }
    bool abort() override;

    const FdzPackIndex& index() const { return m_index; }
    /** true si no se pudo consultar el repo y se está usando la última copia guardada. */
    bool fromCache() const { return m_fromCache; }
    QUrl site() const { return m_site; }

   protected:
    void executeTask() override;

   private:
    static QString cachePath();
    void useCacheOrFail(const QString& reason);

    QUrl m_site;
    FdzPackIndex m_index;
    bool m_fromCache = false;
    bool m_timedOut = false;
    NetJob::Ptr m_job;
    QByteArray* m_response = nullptr;
};
