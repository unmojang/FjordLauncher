// SPDX-License-Identifier: GPL-3.0-only
/*
 *  FDZ Launcher - lector del formato de pack
 *
 *  Cada pack del repo de modpacks (`packs/<id>/`) usa un subconjunto del formato packwiz más un
 *  archivo propio:
 *
 *    pack.toml       nombre, versión del pack y dónde está index.toml (con su hash)
 *    index.toml      lista de archivos con su hash; `metafile = true` marca un .pw.toml de mod;
 *                    `preserve = true` marca los que se instalan solo la primera vez
 *    <mod>.pw.toml   un mod: nombre de archivo, lado (client/server/both) y URL + hash de descarga
 *    fdz.json        datos propios de FDZ: nombre, descripción, versión de Minecraft y loader, RAM...
 *
 *  Todo lo de aquí es lectura pura (sin red ni disco) para poder probarlo solo. Los datos vienen de un
 *  servidor, así que las rutas y URLs se validan antes de que otra parte del launcher las use.
 */

#pragma once

#include <QByteArray>
#include <QCryptographicHash>
#include <QList>
#include <QString>
#include <QStringList>
#include <QUrl>

namespace FdzPack {

/** Hash de un archivo: algoritmo + valor ya decodificado. */
struct Hash {
    QCryptographicHash::Algorithm algorithm = QCryptographicHash::Sha256;
    QByteArray bytes;

    bool isValid() const { return !bytes.isEmpty(); }
    QString hex() const { return QString::fromLatin1(bytes.toHex()); }
};

/**
 * Convierte ("sha256", "ab12...") en un Hash. Acepta sha1, sha256, sha512 y md5, y comprueba que el
 * largo del valor corresponda. murmur2 (que packwiz usa para CurseForge) no se acepta: los packs de FDZ
 * siempre llevan un hash de los otros.
 */
bool parseHash(const QString& format, const QString& value, Hash& out, QString& error);

/**
 * true si `path` sirve como ruta dentro de la carpeta del juego: relativa, con `/`, sin `..` ni `.`,
 * sin unidades ni rutas absolutas, sin nombres reservados de Windows (con, nul, aux...) ni segmentos
 * que terminen en punto o espacio.
 */
bool isSafeRelativePath(const QString& path);

/** pack.toml */
struct PackToml {
    QString name;
    QString version;
    QString indexFile;  // ruta de index.toml relativa a la carpeta del pack
    Hash indexHash;
};

/** Un archivo listado en index.toml. */
struct IndexEntry {
    QString file;
    Hash hash;
    bool metafile = false;  // true: es un .pw.toml que describe un mod
    bool preserve = false;  // true: solo se instala si todavía no existe
};

/** index.toml */
struct IndexToml {
    QList<IndexEntry> files;
};

/** Un mod, de su .pw.toml. */
struct ModMeta {
    QString name;
    QString filename;  // nombre del jar, sin carpetas
    QString side;      // "client", "server" o "both" (vacío = both)
    QUrl url;
    Hash hash;

    /** Los mods solo de servidor no se instalan en el cliente. */
    bool installsOnClient() const { return side != "server"; }

    /** Dónde queda el jar: la carpeta del .pw.toml + filename (como hace packwiz). */
    static QString installPath(const QString& metafilePath, const QString& filename);
};

/** El servidor de juego del pack, para dejarlo en la lista de multijugador (ver FdzServersDat.h). */
struct ServerInfo {
    QString name;
    QString address;                 // "host" o "host:puerto"
    QStringList previousAddresses;   // direcciones que tuvo antes: sirven para actualizar la entrada si cambia

    bool isValid() const { return !address.isEmpty(); }
};

/** true si es un "host" o "host:puerto" razonable (sin espacios ni caracteres raros). */
bool isValidServerAddress(const QString& address);

/** Qué pasa con el mundo del pack en el PC del jugador (ver FdzWorlds.h). */
enum class WorldPolicy {
    FirstTime,  // "primera-vez": se instala una vez; después el mundo es del jugador
    Replace     // "reemplazar": cada vez que el pack publique una versión nueva del mundo, se reemplaza (con respaldo)
};

/** Un mundo del pack: un .zip dentro de la carpeta del pack, con la carpeta del mundo en la raíz (level.dat al lado). */
struct WorldFile {
    QString name;  // nombre de la carpeta en saves/
    QString file;  // ruta del .zip relativa a la carpeta del pack
    Hash sha256;
};

/** Nombre de carpeta de mundo aceptable: letras, números, espacio, punto, guion y guion bajo. */
bool isValidWorldName(const QString& name);

/** fdz.json: datos propios de FDZ de un pack. */
struct PackMeta {
    static constexpr int kFormat = 1;

    QString id;
    QString name;
    QString description;
    QString icon;  // ruta relativa a la carpeta del pack
    QString version;
    QString minecraft;
    QString loaderType;  // neoforge, forge, fabric o quilt
    QString loaderVersion;
    int ramMinMb = 0;  // mínimo de RAM para este pack (0 = sin mínimo)
    ServerInfo server;  // vacío si el pack no tiene servidor
    WorldPolicy worldPolicy = WorldPolicy::FirstTime;
    QList<WorldFile> worlds;  // vacío si el pack no trae mundo
    QString notes;     // notas de la última actualización
    QString updated;
};

bool parsePackToml(const QByteArray& data, PackToml& out, QString& error);
bool parseIndexToml(const QByteArray& data, IndexToml& out, QString& error);
bool parseModToml(const QByteArray& data, ModMeta& out, QString& error);
bool parsePackMeta(const QByteArray& data, PackMeta& out, QString& error);

/** URL de un archivo del pack: `<carpeta del pack>/<ruta>` con la ruta codificada. */
QUrl fileUrl(const QUrl& packFolder, const QString& relativePath);

}  // namespace FdzPack
