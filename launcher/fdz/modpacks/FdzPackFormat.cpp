// SPDX-License-Identifier: GPL-3.0-only
/*
 *  FDZ Launcher - lector del formato de pack (ver FdzPackFormat.h)
 */

#include "FdzPackFormat.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>

#include <toml++/toml.h>

#include "FdzPackIndex.h"

namespace FdzPack {

namespace {

template <typename NodeView>
QString str(const NodeView& view)
{
    return QString::fromStdString(view.value_or(std::string()));
}

// Lee un TOML o devuelve false con el motivo en español.
bool parseToml(const QByteArray& data, toml::table& out, QString& error)
{
    try {
        out = toml::parse(std::string_view(data.constData(), static_cast<size_t>(data.size())));
        return true;
    } catch (const toml::parse_error& e) {
        error = QObject::tr("Archivo TOML mal formado: %1").arg(QString::fromUtf8(e.description().data(), static_cast<int>(e.description().size())));
        return false;
    }
}

bool isWindowsReservedName(const QString& segment)
{
    static const QSet<QString> reserved{ "con",  "prn",  "aux",  "nul",  "com1", "com2", "com3", "com4", "com5", "com6", "com7",
                                         "com8", "com9", "lpt1", "lpt2", "lpt3", "lpt4", "lpt5", "lpt6", "lpt7", "lpt8", "lpt9" };
    // Windows reserva el nombre aunque tenga extensión (con.txt sigue siendo CON).
    return reserved.contains(segment.section('.', 0, 0).toLower());
}

bool isHttpsUrl(const QUrl& url)
{
    return url.isValid() && url.scheme() == "https" && !url.host().isEmpty();
}

}  // namespace

bool parseHash(const QString& format, const QString& value, Hash& out, QString& error)
{
    struct Known {
        const char* name;
        QCryptographicHash::Algorithm algorithm;
        int hexLength;
    };
    static const Known known[] = {
        { "sha1", QCryptographicHash::Sha1, 40 },
        { "sha256", QCryptographicHash::Sha256, 64 },
        { "sha512", QCryptographicHash::Sha512, 128 },
        { "md5", QCryptographicHash::Md5, 32 },
    };

    const QString lowered = format.toLower();
    for (const auto& k : known) {
        if (lowered != QLatin1String(k.name))
            continue;
        static const QRegularExpression hexOnly("^[0-9a-fA-F]+$");
        if (value.size() != k.hexLength || !hexOnly.match(value).hasMatch()) {
            error = QObject::tr("El hash %1 no tiene el formato %2.").arg(value.left(16), format);
            return false;
        }
        out.algorithm = k.algorithm;
        out.bytes = QByteArray::fromHex(value.toLatin1());
        return true;
    }
    error = QObject::tr("Formato de hash no soportado: %1").arg(format);
    return false;
}

bool isSafeRelativePath(const QString& path)
{
    if (path.isEmpty() || path.size() > 240)
        return false;
    if (path.contains('\\') || path.contains(':') || path.startsWith('/'))
        return false;
    for (const QChar c : path) {
        if (c.unicode() < 0x20)
            return false;
    }
    const QStringList segments = path.split('/');
    for (const QString& segment : segments) {
        if (segment.isEmpty() || segment == "." || segment == "..")
            return false;
        // Windows quita puntos y espacios del final, lo que permitiría esconder otro nombre.
        if (segment.endsWith('.') || segment.endsWith(' '))
            return false;
        if (isWindowsReservedName(segment))
            return false;
    }
    return true;
}

bool isValidServerAddress(const QString& address)
{
    // host (letras, números, puntos y guiones) o [ipv6], con puerto opcional.
    static const QRegularExpression re(R"(^([A-Za-z0-9]([A-Za-z0-9.-]{0,251}[A-Za-z0-9])?|\[[0-9A-Fa-f:]{2,45}\])(:[0-9]{1,5})?$)");
    const auto match = re.match(address);
    if (!match.hasMatch())
        return false;
    if (match.captured(3).isEmpty())
        return true;
    const int port = match.captured(3).mid(1).toInt();
    return port >= 1 && port <= 65535;
}

bool isValidWorldName(const QString& name)
{
    static const QRegularExpression re("^[A-Za-z0-9][A-Za-z0-9 _.-]{0,63}$");
    // Windows recorta los puntos y espacios del final, y reserva ciertos nombres.
    return re.match(name).hasMatch() && !name.endsWith('.') && !name.endsWith(' ') && !isWindowsReservedName(name);
}

QString ModMeta::installPath(const QString& metafilePath, const QString& filename)
{
    const int slash = metafilePath.lastIndexOf('/');
    return slash < 0 ? filename : metafilePath.left(slash + 1) + filename;
}

bool parsePackToml(const QByteArray& data, PackToml& out, QString& error)
{
    toml::table tbl;
    if (!parseToml(data, tbl, error))
        return false;

    out = PackToml();
    out.name = str(tbl["name"]);
    out.version = str(tbl["version"]);
    out.indexFile = str(tbl["index"]["file"]);
    if (out.name.isEmpty() || out.version.isEmpty()) {
        error = QObject::tr("pack.toml no tiene nombre o versión.");
        return false;
    }
    if (!isSafeRelativePath(out.indexFile)) {
        error = QObject::tr("pack.toml apunta a un índice con una ruta no válida.");
        return false;
    }
    return parseHash(str(tbl["index"]["hash-format"]), str(tbl["index"]["hash"]), out.indexHash, error);
}

bool parseIndexToml(const QByteArray& data, IndexToml& out, QString& error)
{
    toml::table tbl;
    if (!parseToml(data, tbl, error))
        return false;

    out = IndexToml();
    const QString defaultFormat = str(tbl["hash-format"]);
    const toml::array* files = tbl["files"].as_array();
    if (!files) {
        // Un pack sin archivos es válido (index vacío).
        return true;
    }

    QSet<QString> seen;
    for (const toml::node& node : *files) {
        const toml::table* entry = node.as_table();
        if (!entry) {
            error = QObject::tr("index.toml tiene una entrada que no es una tabla.");
            return false;
        }
        IndexEntry item;
        item.file = str((*entry)["file"]);
        if (!isSafeRelativePath(item.file)) {
            error = QObject::tr("index.toml tiene una ruta no válida: %1").arg(item.file);
            return false;
        }
        // Mayúsculas y minúsculas son la misma ruta en Windows.
        if (seen.contains(item.file.toLower())) {
            error = QObject::tr("index.toml repite el archivo %1.").arg(item.file);
            return false;
        }
        seen.insert(item.file.toLower());

        const QString format = (*entry)["hash-format"] ? str((*entry)["hash-format"]) : defaultFormat;
        if (!parseHash(format, str((*entry)["hash"]), item.hash, error))
            return false;

        item.metafile = (*entry)["metafile"].value_or(false);
        item.preserve = (*entry)["preserve"].value_or(false);
        out.files.append(item);
    }
    return true;
}

bool parseModToml(const QByteArray& data, ModMeta& out, QString& error)
{
    toml::table tbl;
    if (!parseToml(data, tbl, error))
        return false;

    out = ModMeta();
    out.name = str(tbl["name"]);
    out.filename = str(tbl["filename"]);
    out.side = str(tbl["side"]).toLower();

    // filename es solo el nombre del jar; las carpetas las decide dónde está el .pw.toml.
    if (out.filename.contains('/') || !isSafeRelativePath(out.filename)) {
        error = QObject::tr("El mod %1 tiene un nombre de archivo no válido: %2").arg(out.name, out.filename);
        return false;
    }
    if (!out.side.isEmpty() && out.side != "both" && out.side != "client" && out.side != "server") {
        error = QObject::tr("El mod %1 tiene un lado desconocido: %2").arg(out.name, out.side);
        return false;
    }

    out.url = QUrl(str(tbl["download"]["url"]), QUrl::StrictMode);
    if (!isHttpsUrl(out.url)) {
        error = QObject::tr("El mod %1 no tiene una URL de descarga https válida.").arg(out.name);
        return false;
    }
    return parseHash(str(tbl["download"]["hash-format"]), str(tbl["download"]["hash"]), out.hash, error);
}

bool parsePackMeta(const QByteArray& data, PackMeta& out, QString& error)
{
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(data, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        error = QObject::tr("fdz.json no es un JSON válido.");
        return false;
    }
    const QJsonObject root = doc.object();
    const int format = root.value("formato").toInt(0);
    if (format < 1) {
        error = QObject::tr("fdz.json no indica su formato.");
        return false;
    }
    if (format > PackMeta::kFormat) {
        error = QObject::tr("fdz.json es de un formato más nuevo. Actualiza el launcher.");
        return false;
    }

    out = PackMeta();
    out.id = root.value("id").toString();
    out.name = root.value("nombre").toString();
    out.description = root.value("descripcion").toString();
    out.icon = root.value("icono").toString();
    out.version = root.value("version").toString();
    out.minecraft = root.value("minecraft").toString();
    out.notes = root.value("notas").toString();
    out.updated = root.value("actualizado").toString();
    out.ramMinMb = root.value("ram-minima-mb").toInt(0);

    // "mundos" es opcional; si está, la política es obligatoria y cada mundo tiene que estar completo.
    if (root.contains("mundos")) {
        const QJsonObject worlds = root.value("mundos").toObject();
        const QString policy = worlds.value("politica").toString();
        if (policy == "primera-vez") {
            out.worldPolicy = WorldPolicy::FirstTime;
        } else if (policy == "reemplazar") {
            out.worldPolicy = WorldPolicy::Replace;
        } else {
            error = QObject::tr("fdz.json tiene una política de mundos desconocida: %1").arg(policy);
            return false;
        }
        QSet<QString> seen;
        for (const auto& value : worlds.value("archivos").toArray()) {
            const QJsonObject item = value.toObject();
            WorldFile world;
            world.name = item.value("nombre").toString();
            world.file = item.value("archivo").toString();
            if (!isValidWorldName(world.name) || seen.contains(world.name.toLower())) {
                error = QObject::tr("fdz.json tiene un nombre de mundo no válido o repetido: %1").arg(world.name);
                return false;
            }
            seen.insert(world.name.toLower());
            if (!isSafeRelativePath(world.file) || !world.file.endsWith(".zip", Qt::CaseInsensitive)) {
                error = QObject::tr("El mundo %1 apunta a un archivo no válido.").arg(world.name);
                return false;
            }
            if (!parseHash("sha256", item.value("sha256").toString(), world.sha256, error))
                return false;
            out.worlds.append(world);
        }
    }

    // "servidor" es opcional; si está, tiene que estar bien (una dirección rota no debe terminar en servers.dat).
    if (root.contains("servidor")) {
        const QJsonObject server = root.value("servidor").toObject();
        out.server.address = server.value("direccion").toString().trimmed();
        out.server.name = server.value("nombre").toString().trimmed();
        if (!isValidServerAddress(out.server.address)) {
            error = QObject::tr("fdz.json tiene una dirección de servidor no válida.");
            return false;
        }
        if (out.server.name.isEmpty() || out.server.name.size() > 100) {
            error = QObject::tr("fdz.json tiene un nombre de servidor no válido.");
            return false;
        }
        for (const auto& value : server.value("direcciones-anteriores").toArray()) {
            const QString previous = value.toString().trimmed();
            if (!isValidServerAddress(previous)) {
                error = QObject::tr("fdz.json tiene una dirección anterior de servidor no válida.");
                return false;
            }
            out.server.previousAddresses.append(previous);
        }
    }

    const QJsonObject loader = root.value("loader").toObject();
    out.loaderType = loader.value("tipo").toString().toLower();
    out.loaderVersion = loader.value("version").toString();

    if (!FdzPackIndex::isValidId(out.id)) {
        error = QObject::tr("fdz.json tiene un id no válido.");
        return false;
    }
    if (out.name.isEmpty() || out.version.isEmpty() || out.minecraft.isEmpty()) {
        error = QObject::tr("fdz.json no tiene nombre, versión o versión de Minecraft.");
        return false;
    }
    static const QSet<QString> loaders{ "neoforge", "forge", "fabric", "quilt" };
    if (!loaders.contains(out.loaderType) || out.loaderVersion.isEmpty()) {
        error = QObject::tr("fdz.json no tiene un loader válido.");
        return false;
    }
    if (!out.icon.isEmpty() && !isSafeRelativePath(out.icon)) {
        error = QObject::tr("fdz.json tiene una ruta de ícono no válida.");
        return false;
    }
    if (out.ramMinMb < 0 || out.ramMinMb > 1024 * 1024) {
        error = QObject::tr("fdz.json tiene un mínimo de RAM fuera de rango.");
        return false;
    }
    return true;
}

QUrl fileUrl(const QUrl& packFolder, const QString& relativePath)
{
    if (!isSafeRelativePath(relativePath))
        return QUrl();
    QUrl url = packFolder;
    QString path = url.path();
    if (!path.endsWith('/'))
        path += '/';
    url.setPath(path + relativePath, QUrl::DecodedMode);
    return url;
}

}  // namespace FdzPack
