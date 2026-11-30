// SPDX-License-Identifier: GPL-3.0-only
// FDZ Launcher: el servidor del pack en servers.dat (fdz/modpacks/FdzServersDat.h)

#include <QFile>
#include <QTemporaryDir>
#include <QTest>

#include <tag_list.h>
#include <tag_primitive.h>
#include <tag_string.h>

#include "fdz/modpacks/FdzServersDat.h"

using namespace FdzPack;

namespace {

ServerInfo packServer()
{
    ServerInfo server;
    server.name = "FDZ";
    server.address = "play.fdz.example";
    server.previousAddresses = { "1.2.3.4", "old.fdz.example:25570" };
    return server;
}

// Una lista como la de Minecraft con los servidores indicados (nombre, ip).
nbt::tag_compound listWith(const QList<QPair<QString, QString>>& servers)
{
    nbt::tag_list list(nbt::tag_type::Compound);
    for (const auto& s : servers) {
        nbt::tag_compound entry;
        entry.insert("name", nbt::tag_string(s.first.toStdString()));
        entry.insert("ip", nbt::tag_string(s.second.toStdString()));
        entry.insert("hidden", nbt::tag_byte(0));
        list.push_back(std::move(entry));
    }
    nbt::tag_compound root;
    root.insert("servers", nbt::value(std::move(list)));
    return root;
}

QString nameAt(nbt::tag_compound& root, size_t i)
{
    return QString::fromStdString(root.at("servers").as<nbt::tag_list>()[i].as<nbt::tag_compound>().at("name").as<nbt::tag_string>().get());
}

QString ipAt(nbt::tag_compound& root, size_t i)
{
    return QString::fromStdString(root.at("servers").as<nbt::tag_list>()[i].as<nbt::tag_compound>().at("ip").as<nbt::tag_string>().get());
}

size_t countOf(nbt::tag_compound& root)
{
    return root.at("servers").as<nbt::tag_list>().size();
}

}  // namespace

class FdzServersDatTest : public QObject {
    Q_OBJECT
   private slots:
    void sameAddressIgnoresCaseAndDefaultPort()
    {
        QVERIFY(sameServerAddress("Play.FDZ.example", "play.fdz.example"));
        QVERIFY(sameServerAddress("play.fdz.example:25565", "play.fdz.example"));
        QVERIFY(sameServerAddress(" play.fdz.example ", "play.fdz.example"));
        QVERIFY(!sameServerAddress("play.fdz.example:25570", "play.fdz.example"));
        QVERIFY(!sameServerAddress("otro.example", "play.fdz.example"));
    }

    void addsToAnEmptyFile()
    {
        nbt::tag_compound root;
        QCOMPARE(int(mergeServer(root, packServer())), int(ServerMerge::Added));
        QCOMPARE(countOf(root), size_t(1));
        QCOMPARE(nameAt(root, 0), QString("FDZ"));
        QCOMPARE(ipAt(root, 0), QString("play.fdz.example"));
    }

    void addsFirstAndKeepsThePlayersServers()
    {
        nbt::tag_compound root = listWith({ { "Mío", "mio.example" }, { "Amigo", "amigo.example:25570" } });
        QCOMPARE(int(mergeServer(root, packServer())), int(ServerMerge::Added));
        QCOMPARE(countOf(root), size_t(3));
        QCOMPARE(ipAt(root, 0), QString("play.fdz.example"));  // el del pack va primero
        QCOMPARE(nameAt(root, 1), QString("Mío"));
        QCOMPARE(ipAt(root, 2), QString("amigo.example:25570"));
        // y se conservan los demás datos de las entradas del jugador
        QVERIFY(root.at("servers").as<nbt::tag_list>()[1].as<nbt::tag_compound>().has_key("hidden"));
    }

    void doesNothingIfTheServerIsAlreadyThere()
    {
        // el jugador la renombró: el nombre no se toca
        nbt::tag_compound root = listWith({ { "Mi casa", "PLAY.fdz.example:25565" } });
        QCOMPARE(int(mergeServer(root, packServer())), int(ServerMerge::Unchanged));
        QCOMPARE(countOf(root), size_t(1));
        QCOMPARE(nameAt(root, 0), QString("Mi casa"));
        QCOMPARE(ipAt(root, 0), QString("PLAY.fdz.example:25565"));
    }

    void updatesAnEntryWithAPreviousAddress()
    {
        nbt::tag_compound root = listWith({ { "Otro", "otro.example" }, { "Mi casa", "1.2.3.4" } });
        QCOMPARE(int(mergeServer(root, packServer())), int(ServerMerge::Updated));
        QCOMPARE(countOf(root), size_t(2));  // no se duplica
        QCOMPARE(nameAt(root, 1), QString("Mi casa"));
        QCOMPARE(ipAt(root, 1), QString("play.fdz.example"));
        QCOMPARE(ipAt(root, 0), QString("otro.example"));
    }

    void currentAddressWinsOverAPreviousOne()
    {
        // si ya está la dirección actual, otra entrada con una anterior se deja en paz
        nbt::tag_compound root = listWith({ { "Vieja", "1.2.3.4" }, { "Nueva", "play.fdz.example" } });
        QCOMPARE(int(mergeServer(root, packServer())), int(ServerMerge::Unchanged));
        QCOMPARE(ipAt(root, 0), QString("1.2.3.4"));
    }

    void fileLifecycle()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString file = dir.filePath("minecraft/servers.dat");

        // no existe: se crea
        QCOMPARE(int(ensureServerInFile(file, packServer())), int(ServersFileResult::Added));
        nbt::tag_compound root;
        QVERIFY(loadServersDat(file, root));
        QCOMPARE(countOf(root), size_t(1));

        // otra vez: sin cambios
        QCOMPARE(int(ensureServerInFile(file, packServer())), int(ServersFileResult::Unchanged));

        // el servidor cambia de dirección: se actualiza
        ServerInfo moved = packServer();
        moved.address = "nuevo.fdz.example";
        moved.previousAddresses.append("play.fdz.example");
        QCOMPARE(int(ensureServerInFile(file, moved)), int(ServersFileResult::Updated));
        nbt::tag_compound after;
        QVERIFY(loadServersDat(file, after));
        QCOMPARE(countOf(after), size_t(1));
        QCOMPARE(ipAt(after, 0), QString("nuevo.fdz.example"));
    }

    void damagedFileIsLeftAlone()
    {
        QTemporaryDir dir;
        const QString file = dir.filePath("servers.dat");
        QFile f(file);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("esto no es NBT");
        f.close();

        QCOMPARE(int(ensureServerInFile(file, packServer())), int(ServersFileResult::Failed));

        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(f.readAll(), QByteArray("esto no es NBT"));  // intacto
    }
};

QTEST_GUILESS_MAIN(FdzServersDatTest)

#include "FdzServersDat_test.moc"
