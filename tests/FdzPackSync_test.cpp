// SPDX-License-Identifier: GPL-3.0-only
// FDZ Launcher: estado instalado y plan de sincronización de un pack (fdz/modpacks/FdzPackSync.h)

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QTest>

#include "fdz/modpacks/FdzPackState.h"
#include "fdz/modpacks/FdzPackSync.h"

using namespace FdzPack;

namespace {

void writeFile(const QString& path, const QByteArray& content)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(content);
}

Hash sha256Of(const QByteArray& content)
{
    Hash h;
    h.algorithm = QCryptographicHash::Sha256;
    h.bytes = QCryptographicHash::hash(content, QCryptographicHash::Sha256);
    return h;
}

FileRecord want(const QString& path, const QByteArray& content, bool preserve = false)
{
    FileRecord r;
    r.path = path;
    r.url = QUrl("https://ejemplo.github.io/fdz/" + path);
    r.hash = sha256Of(content);
    r.preserve = preserve;
    return r;
}

// Lo que quedaría guardado después de instalar `r` con `content` en `root`.
FileRecord installed(const QString& root, FileRecord r)
{
    const QFileInfo info(QDir(root).absoluteFilePath(r.path));
    r.size = info.size();
    r.modified = info.lastModified().toMSecsSinceEpoch();
    return r;
}

bool contains(const QList<FileRecord>& list, const QString& path)
{
    for (const auto& r : list) {
        if (r.path == path)
            return true;
    }
    return false;
}

}  // namespace

class FdzPackSyncTest : public QObject {
    Q_OBJECT
   private slots:
    void protectedPaths()
    {
        QVERIFY(isProtectedPath("saves/Mundo/level.dat"));
        QVERIFY(isProtectedPath("Saves/x"));  // sin distinguir mayúsculas
        QVERIFY(isProtectedPath("screenshots/a.png"));
        QVERIFY(isProtectedPath("logs/latest.log"));
        QVERIFY(isProtectedPath("crash-reports/x.txt"));
        QVERIFY(isProtectedPath("servers.dat"));
        QVERIFY(isProtectedPath("SERVERS.DAT_OLD"));

        QVERIFY(!isProtectedPath("options.txt"));
        QVERIFY(!isProtectedPath("mods/x.jar"));
        QVERIFY(!isProtectedPath("config/saves.toml"));  // solo cuenta la primera carpeta
        QVERIFY(!isProtectedPath("kubejs/server_scripts/saves/x.js"));
    }

    void stateRoundTrip()
    {
        InstalledState state;
        state.packId = "keo-1211";
        state.version = "1.4.0";
        state.indexHash = QString(64, 'a');
        state.complete = true;
        state.metaText = "{ \"formato\": 1 }";

        FileRecord mod = want("mods/x.jar", "jar");
        mod.source = "mods/x.pw.toml";
        mod.sourceHash = "abcd";
        mod.size = 3;
        mod.modified = 1700000000000;
        state.files.append(mod);
        state.files.append(want("options.txt", "opciones", true));
        state.skipped.append(SkippedMeta{ "mods/server.pw.toml", "ef01" });
        state.worlds.insert("KEO", QString(64, 'd'));

        const QByteArray json = state.toJson();
        InstalledState back;
        QVERIFY(InstalledState::fromJson(json, back));
        QCOMPARE(back.packId, state.packId);
        QCOMPARE(back.version, state.version);
        QVERIFY(back.complete);
        QCOMPARE(back.metaText, state.metaText);
        QCOMPARE(back.files.size(), 2);
        QCOMPARE(back.files[0].path, QString("mods/x.jar"));
        QCOMPARE(back.files[0].hash.bytes, mod.hash.bytes);
        QCOMPARE(back.files[0].source, QString("mods/x.pw.toml"));
        QCOMPARE(back.files[0].size, qint64(3));
        QCOMPARE(back.files[0].modified, qint64(1700000000000));
        QVERIFY(back.files[1].preserve);
        QVERIFY(back.findSkipped("mods/server.pw.toml"));
        QCOMPARE(back.worlds.value("KEO"), QString(64, 'd'));
        QVERIFY(back.find("MODS/X.JAR"));  // sin distinguir mayúsculas
    }

    void ramMinimumComesFromSavedMeta()
    {
        InstalledState state;
        QCOMPARE(state.ramMinimumMb(), 0);  // sin datos guardados

        state.metaText = QString("{ \"formato\": 1, \"id\": \"keo\", \"nombre\": \"K\", \"version\": \"1\", \"minecraft\": \"1.21.1\", "
                                 "\"loader\": { \"tipo\": \"fabric\", \"version\": \"0.16\" }, \"ram-minima-mb\": 6144 }");
        QCOMPARE(state.ramMinimumMb(), 6144);

        state.metaText = "esto no es json";
        QCOMPARE(state.ramMinimumMb(), 0);
    }

    void stateRejectsDamagedFiles()
    {
        InstalledState out;
        QVERIFY(!InstalledState::fromJson("no es json", out));
        QVERIFY(!InstalledState::fromJson("{ \"formato\": 9 }", out));

        // una ruta que se sale de la carpeta del juego invalida todo el estado
        InstalledState state;
        state.packId = "a";
        state.files.append(want("mods/x.jar", "x"));
        QByteArray json = state.toJson();
        json.replace("mods/x.jar", "../x.jar");
        QVERIFY(!InstalledState::fromJson(json, out));
    }

    void stateSaveAndLoad()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString file = dir.filePath("sub/fdz-estado.json");

        InstalledState missing;
        QVERIFY(!InstalledState::load(file, missing));  // no existe

        InstalledState state;
        state.packId = "keo";
        state.version = "2.0.0";
        state.complete = true;
        QVERIFY(state.save(file));

        InstalledState back;
        QVERIFY(InstalledState::load(file, back));
        QCOMPARE(back.version, QString("2.0.0"));
    }

    void freshInstallDownloadsEverything()
    {
        QTemporaryDir game;
        QVERIFY(game.isValid());
        const QList<FileRecord> desired{ want("mods/a.jar", "A"), want("config/b.toml", "B") };

        const SyncPlan plan = planSync(desired, InstalledState(), game.path());
        QCOMPARE(plan.download.size(), 2);
        QVERIFY(plan.keep.isEmpty());
        QVERIFY(plan.remove.isEmpty());
    }

    void keepsFilesWithTheRightHash()
    {
        QTemporaryDir game;
        writeFile(game.filePath("mods/a.jar"), "A");
        writeFile(game.filePath("config/b.toml"), "viejo");  // contenido distinto del esperado

        const QList<FileRecord> desired{ want("mods/a.jar", "A"), want("config/b.toml", "B") };
        const SyncPlan plan = planSync(desired, InstalledState(), game.path());

        QCOMPARE(plan.keep.size(), 1);
        QCOMPARE(plan.keep[0].path, QString("mods/a.jar"));
        QVERIFY(plan.keep[0].size > 0);  // quedan las medidas para la próxima vez
        QCOMPARE(plan.download.size(), 1);
        QCOMPARE(plan.download[0].path, QString("config/b.toml"));
    }

    void trustsUnchangedFilesWithoutHashing()
    {
        QTemporaryDir game;
        writeFile(game.filePath("mods/a.jar"), "A");

        // El estado dice que mods/a.jar tiene el hash de "A" y las medidas actuales: se confía en él
        // aunque el hash esperado fuera otro archivo (si se recalculara, daría distinto).
        InstalledState previous;
        previous.packId = "k";
        previous.files.append(installed(game.path(), want("mods/a.jar", "A")));

        FileRecord desired = want("mods/a.jar", "A");
        const SyncPlan plan = planSync({ desired }, previous, game.path());
        QCOMPARE(plan.keep.size(), 1);
        QVERIFY(plan.download.isEmpty());

        // Si el archivo cambia de tamaño (alguien lo tocó), se recalcula y se detecta.
        writeFile(game.filePath("mods/a.jar"), "A modificado a mano");
        const SyncPlan again = planSync({ desired }, previous, game.path());
        QVERIFY(again.keep.isEmpty());
        QCOMPARE(again.download.size(), 1);
    }

    void firstTimeFilesAreNeverOverwritten()
    {
        QTemporaryDir game;
        writeFile(game.filePath("options.txt"), "ajustes del jugador");

        FileRecord options = want("options.txt", "valores del pack", true);
        SyncPlan plan = planSync({ options }, InstalledState(), game.path());
        QVERIFY(plan.download.isEmpty());  // ya existe: es del jugador
        QVERIFY(contains(plan.keep, "options.txt"));

        // si no existe, se instala
        QFile::remove(game.filePath("options.txt"));
        plan = planSync({ options }, InstalledState(), game.path());
        QCOMPARE(plan.download.size(), 1);
    }

    void removesOnlyWhatThePackInstalled()
    {
        QTemporaryDir game;
        writeFile(game.filePath("mods/viejo.jar"), "V");
        writeFile(game.filePath("mods/del-jugador.jar"), "J");  // no está en el estado: no es del pack
        writeFile(game.filePath("saves/Mundo/level.dat"), "m");

        InstalledState previous;
        previous.packId = "k";
        previous.files.append(installed(game.path(), want("mods/viejo.jar", "V")));
        // Un estado dañado o malicioso no puede hacer borrar datos del jugador.
        previous.files.append(want("saves/Mundo/level.dat", "m"));
        previous.files.append(want("../fuera.txt", "x"));

        const SyncPlan plan = planSync({}, previous, game.path());
        QCOMPARE(plan.remove, QStringList{ "mods/viejo.jar" });
    }

    void neverRemovesFirstTimeFiles()
    {
        QTemporaryDir game;
        writeFile(game.filePath("options.txt"), "del jugador");

        InstalledState previous;
        previous.packId = "k";
        previous.files.append(want("options.txt", "valores", true));

        // El pack ya no lista options.txt: el archivo se queda, es del jugador.
        const SyncPlan plan = planSync({}, previous, game.path());
        QVERIFY(plan.remove.isEmpty());
    }

    void renamedModIsRemovedAndDownloaded()
    {
        QTemporaryDir game;
        writeFile(game.filePath("mods/x-1.0.jar"), "v1");

        InstalledState previous;
        previous.packId = "k";
        previous.files.append(installed(game.path(), want("mods/x-1.0.jar", "v1")));

        const SyncPlan plan = planSync({ want("mods/x-2.0.jar", "v2") }, previous, game.path());
        QCOMPARE(plan.download.size(), 1);
        QCOMPARE(plan.download[0].path, QString("mods/x-2.0.jar"));
        QCOMPARE(plan.remove, QStringList{ "mods/x-1.0.jar" });
    }
};

QTEST_GUILESS_MAIN(FdzPackSyncTest)

#include "FdzPackSync_test.moc"
