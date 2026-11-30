// SPDX-License-Identifier: GPL-3.0-only
/*
 *  FDZ Launcher - estado de un pack instalado (ver FdzPackState.h)
 */

#include "FdzPackState.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include "FileSystem.h"

namespace FdzPack {

QString hashFormatName(QCryptographicHash::Algorithm algorithm)
{
    switch (algorithm) {
        case QCryptographicHash::Sha1:
            return "sha1";
        case QCryptographicHash::Sha256:
            return "sha256";
        case QCryptographicHash::Sha512:
            return "sha512";
        case QCryptographicHash::Md5:
            return "md5";
        default:
            return QString();
    }
}

int InstalledState::ramMinimumMb() const
{
    PackMeta meta;
    QString ignored;
    if (metaText.isEmpty() || !parsePackMeta(metaText.toUtf8(), meta, ignored))
        return 0;
    return meta.ramMinMb;
}

const FileRecord* InstalledState::find(const QString& path) const
{
    // Windows no distingue mayúsculas en las rutas.
    for (const auto& file : files) {
        if (file.path.compare(path, Qt::CaseInsensitive) == 0)
            return &file;
    }
    return nullptr;
}

const SkippedMeta* InstalledState::findSkipped(const QString& source) const
{
    for (const auto& item : skipped) {
        if (item.source == source)
            return &item;
    }
    return nullptr;
}

QByteArray InstalledState::toJson() const
{
    QJsonObject root;
    root["formato"] = kFormat;
    root["pack"] = packId;
    root["version"] = version;
    root["indice"] = indexHash;
    root["completo"] = complete;
    root["meta"] = metaText;

    QJsonArray filesOut;
    for (const auto& file : files) {
        QJsonObject item;
        item["ruta"] = file.path;
        item["url"] = file.url.toString(QUrl::FullyEncoded);
        item["algoritmo"] = hashFormatName(file.hash.algorithm);
        item["hash"] = file.hash.hex();
        item["tamano"] = file.size;
        item["modificado"] = file.modified;
        item["primera-vez"] = file.preserve;
        if (!file.source.isEmpty()) {
            item["fuente"] = file.source;
            item["fuente-hash"] = file.sourceHash;
        }
        filesOut.append(item);
    }
    root["archivos"] = filesOut;

    QJsonArray skippedOut;
    for (const auto& item : skipped) {
        QJsonObject entry;
        entry["fuente"] = item.source;
        entry["hash"] = item.hash;
        skippedOut.append(entry);
    }
    root["omitidos"] = skippedOut;

    QJsonArray worldsOut;
    for (auto it = worlds.constBegin(); it != worlds.constEnd(); ++it) {
        QJsonObject entry;
        entry["nombre"] = it.key();
        entry["hash"] = it.value();
        worldsOut.append(entry);
    }
    root["mundos"] = worldsOut;

    return QJsonDocument(root).toJson(QJsonDocument::Compact);
}

bool InstalledState::fromJson(const QByteArray& data, InstalledState& out)
{
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(data, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject())
        return false;
    const QJsonObject root = doc.object();
    if (root.value("formato").toInt(0) != kFormat)
        return false;

    InstalledState state;
    state.packId = root.value("pack").toString();
    state.version = root.value("version").toString();
    state.indexHash = root.value("indice").toString();
    state.complete = root.value("completo").toBool(false);
    state.metaText = root.value("meta").toString();

    for (const auto& value : root.value("archivos").toArray()) {
        const QJsonObject item = value.toObject();
        FileRecord file;
        file.path = item.value("ruta").toString();
        file.url = QUrl(item.value("url").toString(), QUrl::StrictMode);
        file.preserve = item.value("primera-vez").toBool(false);
        file.source = item.value("fuente").toString();
        file.sourceHash = item.value("fuente-hash").toString();
        file.size = static_cast<qint64>(item.value("tamano").toDouble(-1));
        file.modified = static_cast<qint64>(item.value("modificado").toDouble(-1));

        // Un estado con una ruta peligrosa o un hash roto no se usa: es más seguro reinstalar.
        QString error;
        if (!isSafeRelativePath(file.path) || !parseHash(item.value("algoritmo").toString(), item.value("hash").toString(), file.hash, error))
            return false;
        state.files.append(file);
    }
    for (const auto& value : root.value("omitidos").toArray()) {
        const QJsonObject item = value.toObject();
        state.skipped.append({ item.value("fuente").toString(), item.value("hash").toString() });
    }
    for (const auto& value : root.value("mundos").toArray()) {
        const QJsonObject item = value.toObject();
        if (isValidWorldName(item.value("nombre").toString()))
            state.worlds.insert(item.value("nombre").toString(), item.value("hash").toString());
    }

    out = state;
    return true;
}

bool InstalledState::load(const QString& filename, InstalledState& out)
{
    QFile file(filename);
    if (!file.open(QIODevice::ReadOnly))
        return false;
    return fromJson(file.readAll(), out);
}

bool InstalledState::save(const QString& filename) const
{
    try {
        FS::write(filename, toJson());
        return true;
    } catch (const Exception&) {
        return false;
    }
}

}  // namespace FdzPack
