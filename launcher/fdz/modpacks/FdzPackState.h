// SPDX-License-Identifier: GPL-3.0-only
/*
 *  FDZ Launcher - estado de un pack instalado
 *
 *  Cada instancia gestionada guarda en `fdz-estado.json` (junto a instance.cfg, fuera de la carpeta del
 *  juego) qué versión del pack tiene y la lista exacta de archivos que instaló, con su origen y su hash.
 *  Con eso la sincronización de cada arranque:
 *    - sabe qué archivos son suyos (solo borra esos; las partidas, capturas y demás datos del jugador
 *      no aparecen nunca en la lista, así que no se tocan),
 *    - repara lo que falte o haya cambiado sin volver a pedir el índice,
 *    - y puede seguir jugando sin conexión con lo que ya está instalado.
 *
 *  Formato:
 *    { "formato": 1, "pack": "keo-1211", "version": "1.4.0", "indice": "<hash de index.toml>",
 *      "completo": true, "meta": "<texto de fdz.json>",
 *      "archivos": [ { "ruta": "mods/x.jar", "url": "https://...", "algoritmo": "sha512", "hash": "...",
 *                      "tamano": 123, "modificado": 1700000000000, "primera-vez": false,
 *                      "fuente": "mods/x.pw.toml", "fuente-hash": "..." } ],
 *      "omitidos": [ { "fuente": "mods/solo-servidor.pw.toml", "hash": "..." } ] }
 */

#pragma once

#include <QList>
#include <QMap>
#include <QString>

#include "FdzPackFormat.h"

namespace FdzPack {

/** Un archivo que el pack quiere tener (o que ya instaló) dentro de la carpeta del juego. */
struct FileRecord {
    QString path;  // relativa a la carpeta del juego
    QUrl url;
    Hash hash;
    bool preserve = false;  // se instala solo si no existe; después no se verifica ni se borra
    // Archivo del índice del que sale (un .pw.toml) y su hash, para no volver a bajarlo si no cambió.
    QString source;
    QString sourceHash;
    // Medidas del archivo cuando se instaló: si no cambian, no hace falta volver a calcular su hash.
    qint64 size = -1;
    qint64 modified = -1;  // milisegundos desde 1970
};

struct SkippedMeta {
    QString source;
    QString hash;
};

struct InstalledState {
    static constexpr int kFormat = 1;

    QString packId;
    QString version;
    QString indexHash;  // hex del hash de index.toml con el que se instaló
    bool complete = false;
    QString metaText;  // texto de fdz.json de esta versión (para jugar sin conexión)
    QList<FileRecord> files;
    QList<SkippedMeta> skipped;  // mods que no van en el cliente (solo servidor)
    // Mundos que el pack ya dejó en saves/: nombre -> sha256 (hex) del .zip instalado. Con "primera vez" sirve para no
    // volver a instalarlo aunque el jugador lo borre; con "reemplazar", para saber si el pack publicó una versión nueva.
    QMap<QString, QString> worlds;

    /** Mínimo de RAM que fija el pack instalado (de su fdz.json guardado); 0 si no hay o no se entiende. */
    int ramMinimumMb() const;

    const FileRecord* find(const QString& path) const;
    const SkippedMeta* findSkipped(const QString& source) const;

    /** Lee el estado. false si el archivo no existe o no se entiende (se trata como "sin instalar"). */
    static bool load(const QString& filename, InstalledState& out);
    /** Escribe el estado de forma segura (no deja un archivo a medias). false si no se pudo. */
    bool save(const QString& filename) const;

    QByteArray toJson() const;
    static bool fromJson(const QByteArray& data, InstalledState& out);
};

/** "sha512" para QCryptographicHash::Sha512, etc.; vacío si no es uno de los soportados. */
QString hashFormatName(QCryptographicHash::Algorithm algorithm);

}  // namespace FdzPack
