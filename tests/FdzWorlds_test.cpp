// SPDX-License-Identifier: GPL-3.0-only
// FDZ Launcher: mundos que trae un pack (fdz/modpacks/FdzWorlds.h)

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

#include "MMCZip.h"
#include "archive/ArchiveWriter.h"
#include "fdz/modpacks/FdzWorlds.h"

using namespace FdzPack;

namespace {

WorldFile world(const QString& name, char hashChar = 'a')
{
    WorldFile w;
    w.name = name;
    w.file = "mundos/" + name + ".zip";
    w.sha256.algorithm = QCryptographicHash::Sha256;
    w.sha256.bytes = QByteArray::fromHex(QByteArray(64, hashChar));
    return w;
}

PackMeta metaWith(WorldPolicy policy, const QList<WorldFile>& worlds)
{
    PackMeta meta;
    meta.worldPolicy = policy;
    meta.worlds = worlds;
    return meta;
}

void writeFile(const QString& path, const QByteArray& content)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(content);
}

QByteArray readFile(const QString& path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray("<no existe>");
}

// Crea un .zip con los archivos dados (ruta -> contenido).
void makeZip(const QString& zipPath, const QMap<QString, QByteArray>& files)
{
    QDir().mkpath(QFileInfo(zipPath).absolutePath());
    MMCZip::ArchiveWriter writer(zipPath);
    QVERIFY(writer.open());
    for (auto it = files.constBegin(); it != files.constEnd(); ++it)
        QVERIFY(writer.addFile(it.key(), it.value()));
    QVERIFY(writer.close());
}

WorldAction action(WorldAction::Kind kind, const QString& name)
{
    return { kind, world(name) };
}

}  // namespace

class FdzWorldsTest : public QObject {
    Q_OBJECT
   private slots:
    void worldNames()
    {
        QVERIFY(isValidWorldName("KEO"));
        QVERIFY(isValidWorldName("Mundo de Prueba 1.2"));
        QVERIFY(isValidWorldName("mi_mundo-2"));
        QVERIFY(!isValidWorldName(""));
        QVERIFY(!isValidWorldName("../x"));
        QVERIFY(!isValidWorldName("a/b"));
        QVERIFY(!isValidWorldName("a\\b"));
        QVERIFY(!isValidWorldName("mundo."));     // Windows recorta el punto final
        QVERIFY(!isValidWorldName("mundo "));
        QVERIFY(!isValidWorldName("con"));        // nombre reservado de Windows
        QVERIFY(!isValidWorldName(".oculto"));
        QVERIFY(!isValidWorldName("mundo (respaldo)"));  // reservado para los respaldos
        QVERIFY(!isValidWorldName(QString(65, 'a')));
    }

    void firstTimeInstallsWhenMissing()
    {
        QTemporaryDir game;
        const WorldPlan plan = planWorlds(metaWith(WorldPolicy::FirstTime, { world("KEO") }), {}, game.path());
        QCOMPARE(plan.actions.size(), 1);
        QCOMPARE(int(plan.actions[0].kind), int(WorldAction::Kind::Install));
        QVERIFY(!plan.installedChanged);
    }

    void firstTimeNeverTouchesAWorldThePlayerOwns()
    {
        QTemporaryDir game;
        // ya instalado antes por el pack, y el jugador lo borró: no vuelve
        PackMeta meta = metaWith(WorldPolicy::FirstTime, { world("KEO") });
        QMap<QString, QString> known{ { "KEO", QString(64, 'a') } };
        QVERIFY(planWorlds(meta, known, game.path()).actions.isEmpty());

        // existe y el pack lo conoce: tampoco
        QDir().mkpath(game.filePath("saves/KEO"));
        QVERIFY(planWorlds(meta, known, game.path()).actions.isEmpty());

        // el pack publica una versión nueva del mundo: con "primera vez" no se reemplaza
        meta.worlds[0] = world("KEO", 'b');
        QVERIFY(planWorlds(meta, known, game.path()).actions.isEmpty());
    }

    void firstTimeAdoptsAnExistingWorld()
    {
        QTemporaryDir game;
        QDir().mkpath(game.filePath("saves/KEO"));  // el jugador ya tenía un mundo con ese nombre
        const WorldPlan plan = planWorlds(metaWith(WorldPolicy::FirstTime, { world("KEO") }), {}, game.path());
        QVERIFY(plan.actions.isEmpty());  // no se pisa
        QVERIFY(plan.installedChanged);
        QVERIFY(plan.installed.contains("KEO"));  // se da por instalado: nunca se tocará
    }

    void replaceOnlyWhenTheWorldChanged()
    {
        QTemporaryDir game;
        QDir().mkpath(game.filePath("saves/KEO"));
        PackMeta meta = metaWith(WorldPolicy::Replace, { world("KEO", 'a') });

        // mismo mundo que ya se instaló: el progreso del jugador no se toca
        QMap<QString, QString> installed{ { "KEO", QString(64, 'a') } };
        QVERIFY(planWorlds(meta, installed, game.path()).actions.isEmpty());

        // el pack publicó una versión nueva: se reemplaza (con respaldo)
        meta.worlds[0] = world("KEO", 'b');
        const WorldPlan plan = planWorlds(meta, installed, game.path());
        QCOMPARE(plan.actions.size(), 1);
        QCOMPARE(int(plan.actions[0].kind), int(WorldAction::Kind::Replace));
    }

    void replaceInstallsAgainIfTheFolderIsGone()
    {
        QTemporaryDir game;
        const PackMeta meta = metaWith(WorldPolicy::Replace, { world("KEO") });
        QMap<QString, QString> installed{ { "KEO", QString(64, 'a') } };  // el jugador borró la carpeta
        const WorldPlan plan = planWorlds(meta, installed, game.path());
        QCOMPARE(plan.actions.size(), 1);
        QCOMPARE(int(plan.actions[0].kind), int(WorldAction::Kind::Install));
    }

    void replaceBacksUpAPlayersWorldWithTheSameName()
    {
        QTemporaryDir game;
        QDir().mkpath(game.filePath("saves/KEO"));  // mundo del jugador que el pack no instaló
        const WorldPlan plan = planWorlds(metaWith(WorldPolicy::Replace, { world("KEO") }), {}, game.path());
        QCOMPARE(plan.actions.size(), 1);
        QCOMPARE(int(plan.actions[0].kind), int(WorldAction::Kind::Replace));
    }

    void installsAFreshWorld()
    {
        QTemporaryDir game;
        const QString zip = game.filePath("bajado/mundo.zip");
        makeZip(zip, { { "level.dat", "datos" }, { "region/r.0.0.mca", "region" } });

        QString error;
        QVERIFY2(installWorld(action(WorldAction::Kind::Install, "KEO"), zip, game.path(), error), qPrintable(error));
        QCOMPARE(readFile(game.filePath("saves/KEO/level.dat")), QByteArray("datos"));
        QCOMPARE(readFile(game.filePath("saves/KEO/region/r.0.0.mca")), QByteArray("region"));
        QVERIFY(!QDir(game.filePath("saves/.fdz-KEO.tmp")).exists());  // sin restos
    }

    void replaceKeepsOneBackup()
    {
        QTemporaryDir game;
        writeFile(game.filePath("saves/KEO/level.dat"), "viejo");
        writeFile(game.filePath("saves/KEO/progreso.txt"), "mi partida");

        const QString zip2 = game.filePath("bajado/v2.zip");
        makeZip(zip2, { { "level.dat", "version 2" } });
        QString error;
        QVERIFY2(installWorld(action(WorldAction::Kind::Replace, "KEO"), zip2, game.path(), error), qPrintable(error));
        QCOMPARE(readFile(game.filePath("saves/KEO/level.dat")), QByteArray("version 2"));
        QVERIFY(!QFile::exists(game.filePath("saves/KEO/progreso.txt")));
        // el mundo anterior quedó respaldado
        QCOMPARE(readFile(game.filePath("saves/KEO (respaldo)/progreso.txt")), QByteArray("mi partida"));

        // una tercera versión: el respaldo es el más reciente (la versión 2), no se acumulan
        const QString zip3 = game.filePath("bajado/v3.zip");
        makeZip(zip3, { { "level.dat", "version 3" } });
        QVERIFY2(installWorld(action(WorldAction::Kind::Replace, "KEO"), zip3, game.path(), error), qPrintable(error));
        QCOMPARE(readFile(game.filePath("saves/KEO/level.dat")), QByteArray("version 3"));
        QCOMPARE(readFile(game.filePath("saves/KEO (respaldo)/level.dat")), QByteArray("version 2"));
        QVERIFY(!QFile::exists(game.filePath("saves/KEO (respaldo)/progreso.txt")));
    }

    void aZipWithoutLevelDatLeavesTheCurrentWorldAlone()
    {
        QTemporaryDir game;
        writeFile(game.filePath("saves/KEO/level.dat"), "mi mundo");
        const QString zip = game.filePath("bajado/malo.zip");
        makeZip(zip, { { "otra-cosa.txt", "x" } });

        QString error;
        QVERIFY(!installWorld(action(WorldAction::Kind::Replace, "KEO"), zip, game.path(), error));
        QVERIFY(!error.isEmpty());
        QCOMPARE(readFile(game.filePath("saves/KEO/level.dat")), QByteArray("mi mundo"));
        QVERIFY(!QDir(game.filePath("saves/KEO (respaldo)")).exists());
        QVERIFY(!QDir(game.filePath("saves/.fdz-KEO.tmp")).exists());
    }

    void aBrokenFileLeavesTheCurrentWorldAlone()
    {
        QTemporaryDir game;
        writeFile(game.filePath("saves/KEO/level.dat"), "mi mundo");
        writeFile(game.filePath("bajado/roto.zip"), "esto no es un zip");

        QString error;
        QVERIFY(!installWorld(action(WorldAction::Kind::Replace, "KEO"), game.filePath("bajado/roto.zip"), game.path(), error));
        QCOMPARE(readFile(game.filePath("saves/KEO/level.dat")), QByteArray("mi mundo"));
    }

    void invalidNameIsRejected()
    {
        QTemporaryDir game;
        QString error;
        QVERIFY(!installWorld({ WorldAction::Kind::Install, world("../fuera") }, game.filePath("x.zip"), game.path(), error));
    }
};

QTEST_GUILESS_MAIN(FdzWorldsTest)

#include "FdzWorlds_test.moc"
