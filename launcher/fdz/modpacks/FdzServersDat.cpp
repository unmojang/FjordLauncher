// SPDX-License-Identifier: GPL-3.0-only
/*
 *  FDZ Launcher - el servidor del pack en la lista de multijugador (ver FdzServersDat.h)
 */

#include "FdzServersDat.h"

#include <QFile>
#include <QFileInfo>
#include <sstream>

#include <io/stream_reader.h>
#include <io/stream_writer.h>
#include <tag_list.h>
#include <tag_string.h>

#include "FileSystem.h"

namespace FdzPack {

namespace {

QString normalizedAddress(const QString& address)
{
    QString text = address.trimmed().toLower();
    if (text.endsWith(":25565"))
        text.chop(6);  // el puerto por defecto es lo mismo que no ponerlo
    return text;
}

nbt::tag_compound makeEntry(const ServerInfo& server)
{
    nbt::tag_compound entry;
    entry.insert("name", nbt::tag_string(server.name.toStdString()));
    entry.insert("ip", nbt::tag_string(server.address.toStdString()));
    return entry;
}

}  // namespace

bool sameServerAddress(const QString& a, const QString& b)
{
    return normalizedAddress(a) == normalizedAddress(b);
}

ServerMerge mergeServer(nbt::tag_compound& root, const ServerInfo& server)
{
    const bool hasList = root.has_key("servers", nbt::tag_type::List);
    int updateIndex = -1;

    if (hasList) {
        auto& list = root.at("servers").as<nbt::tag_list>();
        // Las listas vacías pueden no tener tipo; una con otro tipo que compuestos no es una lista de servidores.
        if (list.size() > 0 && list.el_type() != nbt::tag_type::Compound)
            return ServerMerge::Unchanged;

        for (size_t i = 0; i < list.size(); ++i) {
            auto& entry = list[i].as<nbt::tag_compound>();
            if (!entry.has_key("ip", nbt::tag_type::String))
                continue;
            const QString ip = QString::fromStdString(entry.at("ip").as<nbt::tag_string>().get());
            if (sameServerAddress(ip, server.address))
                return ServerMerge::Unchanged;  // ya está: no se toca ni el nombre
            if (updateIndex < 0) {
                for (const QString& previous : server.previousAddresses) {
                    if (sameServerAddress(ip, previous)) {
                        updateIndex = static_cast<int>(i);
                        break;
                    }
                }
            }
        }
        if (updateIndex >= 0) {
            list[updateIndex].as<nbt::tag_compound>().put("ip", nbt::tag_string(server.address.toStdString()));
            return ServerMerge::Updated;
        }
    }

    // No hay entrada del pack: va al principio, antes de los servidores del jugador.
    nbt::tag_list rebuilt(nbt::tag_type::Compound);
    rebuilt.push_back(makeEntry(server));
    if (hasList) {
        auto& old = root.at("servers").as<nbt::tag_list>();
        for (size_t i = 0; i < old.size(); ++i)
            rebuilt.push_back(std::move(old[i]));
    }
    root.put("servers", nbt::value(std::move(rebuilt)));
    return ServerMerge::Added;
}

bool loadServersDat(const QString& filename, nbt::tag_compound& out)
{
    try {
        const QByteArray input = FS::read(filename);
        std::istringstream stream(std::string(input.constData(), static_cast<size_t>(input.size())));
        auto pair = nbt::io::read_compound(stream);
        if (!pair.first.empty() || !pair.second)
            return false;
        out = std::move(*pair.second);
        return true;
    } catch (...) {
        return false;
    }
}

ServersFileResult ensureServerInFile(const QString& filename, const ServerInfo& server)
{
    nbt::tag_compound root;
    if (QFileInfo::exists(filename)) {
        // Un servers.dat que no se entiende no se toca: es más seguro no agregar nada que perder la lista del jugador.
        if (!loadServersDat(filename, root))
            return ServersFileResult::Failed;
    }

    const ServerMerge merged = mergeServer(root, server);
    if (merged == ServerMerge::Unchanged)
        return ServersFileResult::Unchanged;

    try {
        std::ostringstream stream;
        nbt::io::write_tag("", root, stream);
        const std::string bytes = stream.str();
        FS::write(filename, QByteArray(bytes.data(), static_cast<qsizetype>(bytes.size())));
    } catch (...) {
        return ServersFileResult::Failed;
    }
    return merged == ServerMerge::Added ? ServersFileResult::Added : ServersFileResult::Updated;
}

}  // namespace FdzPack
