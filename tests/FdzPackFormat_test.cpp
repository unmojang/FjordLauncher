// SPDX-License-Identifier: GPL-3.0-only
// FDZ Launcher: lector del formato de pack (fdz/modpacks/FdzPackFormat.h)

#include <QTest>

#include "fdz/modpacks/FdzPackFormat.h"

namespace {
// 128 caracteres hexadecimales (un sha512)
QString sha512Hex()
{
    return QString(128, 'a');
}
QString sha256Hex()
{
    return QString(64, 'b');
}
}  // namespace

class FdzPackFormatTest : public QObject {
    Q_OBJECT
   private slots:
    void hashFormats()
    {
        FdzPack::Hash h;
        QString error;
        QVERIFY(FdzPack::parseHash("sha256", sha256Hex(), h, error));
        QCOMPARE(h.algorithm, QCryptographicHash::Sha256);
        QCOMPARE(h.bytes.size(), 32);
        QCOMPARE(h.hex(), sha256Hex());

        QVERIFY(FdzPack::parseHash("SHA512", sha512Hex(), h, error));  // no distingue mayúsculas
        QCOMPARE(h.algorithm, QCryptographicHash::Sha512);

        QVERIFY(FdzPack::parseHash("sha1", QString(40, '0'), h, error));
        QVERIFY(FdzPack::parseHash("md5", QString(32, 'f'), h, error));

        // largo equivocado, no hexadecimal, formato no soportado
        QVERIFY(!FdzPack::parseHash("sha256", QString(63, 'b'), h, error));
        QVERIFY(!FdzPack::parseHash("sha256", QString(64, 'z'), h, error));
        QVERIFY(!FdzPack::parseHash("murmur2", "123456", h, error));
        QVERIFY(!FdzPack::parseHash("", sha256Hex(), h, error));
    }

    void safeRelativePaths()
    {
        QVERIFY(FdzPack::isSafeRelativePath("options.txt"));
        QVERIFY(FdzPack::isSafeRelativePath("mods/abridged.pw.toml"));
        QVERIFY(FdzPack::isSafeRelativePath("config/xaero/minimap.txt"));
        QVERIFY(FdzPack::isSafeRelativePath("mods/Cinematic Interaction-1.21.1.jar"));

        QVERIFY(!FdzPack::isSafeRelativePath(""));
        QVERIFY(!FdzPack::isSafeRelativePath("../fuera.txt"));
        QVERIFY(!FdzPack::isSafeRelativePath("config/../../fuera.txt"));
        QVERIFY(!FdzPack::isSafeRelativePath("/etc/passwd"));
        QVERIFY(!FdzPack::isSafeRelativePath("C:/Windows/x"));
        QVERIFY(!FdzPack::isSafeRelativePath("config\\x.txt"));
        QVERIFY(!FdzPack::isSafeRelativePath("config//x.txt"));
        QVERIFY(!FdzPack::isSafeRelativePath("./x"));
        QVERIFY(!FdzPack::isSafeRelativePath("mods/con.jar"));  // nombre reservado de Windows
        QVERIFY(!FdzPack::isSafeRelativePath("mods/NUL"));
        QVERIFY(!FdzPack::isSafeRelativePath("mods/x. "));       // Windows quitaría el final
        QVERIFY(!FdzPack::isSafeRelativePath("mods/x.jar."));
        QVERIFY(!FdzPack::isSafeRelativePath(QString("a/") + QString(300, 'b')));
    }

    void parsesPackToml()
    {
        const QByteArray toml = QString(R"(
name = "KEO"
version = "1.4.0"
pack-format = "packwiz:1.1.0"

[index]
file = "index.toml"
hash-format = "sha256"
hash = "%1"
)")
                                    .arg(sha256Hex())
                                    .toUtf8();
        FdzPack::PackToml pack;
        QString error;
        QVERIFY2(FdzPack::parsePackToml(toml, pack, error), qPrintable(error));
        QCOMPARE(pack.name, QString("KEO"));
        QCOMPARE(pack.version, QString("1.4.0"));
        QCOMPARE(pack.indexFile, QString("index.toml"));
        QCOMPARE(pack.indexHash.algorithm, QCryptographicHash::Sha256);
    }

    void rejectsBadPackToml()
    {
        FdzPack::PackToml pack;
        QString error;
        QVERIFY(!FdzPack::parsePackToml("esto = [no es toml", pack, error));

        // sin versión
        QVERIFY(!FdzPack::parsePackToml(QString("name = \"x\"\n[index]\nfile = \"index.toml\"\nhash-format = \"sha256\"\nhash = \"%1\"\n")
                                            .arg(sha256Hex())
                                            .toUtf8(),
                                        pack, error));
        // índice fuera de la carpeta del pack
        QVERIFY(!FdzPack::parsePackToml(
            QString("name = \"x\"\nversion = \"1\"\n[index]\nfile = \"../index.toml\"\nhash-format = \"sha256\"\nhash = \"%1\"\n")
                .arg(sha256Hex())
                .toUtf8(),
            pack, error));
    }

    void parsesIndexToml()
    {
        const QByteArray toml = QString(R"(
hash-format = "sha256"

[[files]]
file = "mods/abridged.pw.toml"
hash = "%1"
metafile = true

[[files]]
file = "options.txt"
hash = "%1"
preserve = true

[[files]]
file = "config/jade.json"
hash-format = "sha512"
hash = "%2"
)")
                                    .arg(sha256Hex(), sha512Hex())
                                    .toUtf8();
        FdzPack::IndexToml index;
        QString error;
        QVERIFY2(FdzPack::parseIndexToml(toml, index, error), qPrintable(error));
        QCOMPARE(index.files.size(), 3);
        QVERIFY(index.files[0].metafile);
        QVERIFY(!index.files[0].preserve);
        QVERIFY(index.files[1].preserve);
        QVERIFY(!index.files[1].metafile);
        QCOMPARE(index.files[2].hash.algorithm, QCryptographicHash::Sha512);  // el formato de la entrada gana
    }

    void indexWithoutFilesIsValid()
    {
        FdzPack::IndexToml index;
        QString error;
        QVERIFY(FdzPack::parseIndexToml("hash-format = \"sha256\"\n", index, error));
        QVERIFY(index.files.isEmpty());
    }

    void rejectsDangerousIndexEntries()
    {
        FdzPack::IndexToml index;
        QString error;
        const QString header = "hash-format = \"sha256\"\n[[files]]\n";

        // fuera de la carpeta del juego
        QVERIFY(!FdzPack::parseIndexToml((header + QString("file = \"../x\"\nhash = \"%1\"\n").arg(sha256Hex())).toUtf8(), index, error));
        // el mismo archivo repetido (también con otras mayúsculas)
        const QString twice = header + QString("file = \"a.txt\"\nhash = \"%1\"\n[[files]]\nfile = \"A.TXT\"\nhash = \"%1\"\n").arg(sha256Hex());
        QVERIFY(!FdzPack::parseIndexToml(twice.toUtf8(), index, error));
        // hash que no es hash
        QVERIFY(!FdzPack::parseIndexToml((header + "file = \"a.txt\"\nhash = \"123\"\n").toUtf8(), index, error));
    }

    void parsesModToml()
    {
        const QByteArray toml = QString(R"(
name = "Abridged"
filename = "abridged-2.0.2-neoforge-21.1.jar"
side = "client"

[download]
hash-format = "sha512"
hash = "%1"
url = "%2"

[update.modrinth]
mod-id = "tb5O1ssC"
version = "5Tdb8ziQ"
)")
                                    // la URL va como argumento: el moc de Qt lee "//" dentro de un literal crudo como comentario
                                    .arg(sha512Hex(), "https://cdn.modrinth.com/data/tb5O1ssC/versions/5Tdb8ziQ/abridged-2.0.2-neoforge-21.1.jar")
                                    .toUtf8();
        FdzPack::ModMeta mod;
        QString error;
        QVERIFY2(FdzPack::parseModToml(toml, mod, error), qPrintable(error));
        QCOMPARE(mod.name, QString("Abridged"));
        QCOMPARE(mod.filename, QString("abridged-2.0.2-neoforge-21.1.jar"));
        QCOMPARE(mod.url.host(), QString("cdn.modrinth.com"));
        QVERIFY(mod.installsOnClient());
    }

    void serverOnlyModsDoNotInstallOnClient()
    {
        FdzPack::ModMeta mod;
        QString error;
        const QByteArray toml = QString("name = \"x\"\nfilename = \"x.jar\"\nside = \"server\"\n[download]\nhash-format = \"sha512\"\nhash = "
                                        "\"%1\"\nurl = \"https://cdn.modrinth.com/x.jar\"\n")
                                    .arg(sha512Hex())
                                    .toUtf8();
        QVERIFY2(FdzPack::parseModToml(toml, mod, error), qPrintable(error));
        QVERIFY(!mod.installsOnClient());
    }

    void rejectsBadModToml()
    {
        FdzPack::ModMeta mod;
        QString error;
        const QString hash = sha512Hex();
        auto make = [&](const QString& filename, const QString& url, const QString& side = QString()) {
            return QString("name = \"x\"\nfilename = \"%1\"\n%4[download]\nhash-format = \"sha512\"\nhash = \"%2\"\nurl = \"%3\"\n")
                .arg(filename, hash, url, side.isEmpty() ? QString() : QString("side = \"%1\"\n").arg(side))
                .toUtf8();
        };
        QVERIFY(FdzPack::parseModToml(make("x.jar", "https://cdn.modrinth.com/x.jar"), mod, error));
        QVERIFY(!FdzPack::parseModToml(make("../x.jar", "https://cdn.modrinth.com/x.jar"), mod, error));
        QVERIFY(!FdzPack::parseModToml(make("sub/x.jar", "https://cdn.modrinth.com/x.jar"), mod, error));
        QVERIFY(!FdzPack::parseModToml(make("x.jar", "http://cdn.modrinth.com/x.jar"), mod, error));  // solo https
        QVERIFY(!FdzPack::parseModToml(make("x.jar", "file:///C:/x.jar"), mod, error));
        QVERIFY(!FdzPack::parseModToml(make("x.jar", ""), mod, error));  // mod de CurseForge sin URL
        QVERIFY(!FdzPack::parseModToml(make("x.jar", "https://cdn.modrinth.com/x.jar", "otro"), mod, error));
    }

    void modInstallPath()
    {
        QCOMPARE(FdzPack::ModMeta::installPath("mods/abridged.pw.toml", "abridged.jar"), QString("mods/abridged.jar"));
        QCOMPARE(FdzPack::ModMeta::installPath("abridged.pw.toml", "abridged.jar"), QString("abridged.jar"));
        QCOMPARE(FdzPack::ModMeta::installPath("shaderpacks/x.pw.toml", "x.zip"), QString("shaderpacks/x.zip"));
    }

    void parsesPackMeta()
    {
        const QByteArray json = R"({
            "formato": 1, "id": "keo-1211", "nombre": "KEO", "descripcion": "Pack", "icono": "icon.png",
            "version": "1.4.0", "minecraft": "1.21.1", "ram-minima-mb": 6144,
            "loader": { "tipo": "NeoForge", "version": "21.1.266" },
            "notas": "Se agregó X", "actualizado": "2026-11-29"
        })";
        FdzPack::PackMeta meta;
        QString error;
        QVERIFY2(FdzPack::parsePackMeta(json, meta, error), qPrintable(error));
        QCOMPARE(meta.id, QString("keo-1211"));
        QCOMPARE(meta.loaderType, QString("neoforge"));
        QCOMPARE(meta.ramMinMb, 6144);
        QCOMPARE(meta.notes, QString("Se agregó X"));
    }

    void parsesServerOfThePack()
    {
        auto make = [](const QString& server) {
            return QString("{ \"formato\": 1, \"id\": \"keo\", \"nombre\": \"K\", \"version\": \"1\", \"minecraft\": \"1.21.1\", "
                           "\"loader\": { \"tipo\": \"fabric\", \"version\": \"0.16\" }%1 }")
                .arg(server)
                .toUtf8();
        };
        FdzPack::PackMeta meta;
        QString error;

        // sin servidor es válido
        QVERIFY(FdzPack::parsePackMeta(make(""), meta, error));
        QVERIFY(!meta.server.isValid());

        QVERIFY2(FdzPack::parsePackMeta(make(", \"servidor\": { \"nombre\": \"FDZ\", \"direccion\": \"play.fdz.example\", "
                                             "\"direcciones-anteriores\": [ \"1.2.3.4\", \"viejo.example:25570\" ] }"),
                                        meta, error),
                 qPrintable(error));
        QVERIFY(meta.server.isValid());
        QCOMPARE(meta.server.name, QString("FDZ"));
        QCOMPARE(meta.server.address, QString("play.fdz.example"));
        QCOMPARE(meta.server.previousAddresses, QStringList({ "1.2.3.4", "viejo.example:25570" }));

        // una dirección rota o sin nombre invalida el fdz.json: no debe llegar a servers.dat
        QVERIFY(!FdzPack::parsePackMeta(make(", \"servidor\": { \"nombre\": \"FDZ\", \"direccion\": \"con espacio\" }"), meta, error));
        QVERIFY(!FdzPack::parsePackMeta(make(", \"servidor\": { \"nombre\": \"\", \"direccion\": \"play.fdz.example\" }"), meta, error));
        QVERIFY(!FdzPack::parsePackMeta(make(", \"servidor\": { \"nombre\": \"FDZ\" }"), meta, error));
        QVERIFY(!FdzPack::parsePackMeta(make(", \"servidor\": { \"nombre\": \"FDZ\", \"direccion\": \"a.example\", "
                                             "\"direcciones-anteriores\": [ \"mal formato!\" ] }"),
                                        meta, error));
    }

    void parsesWorldsOfThePack()
    {
        auto make = [](const QString& worlds) {
            return QString("{ \"formato\": 1, \"id\": \"keo\", \"nombre\": \"K\", \"version\": \"1\", \"minecraft\": \"1.21.1\", "
                           "\"loader\": { \"tipo\": \"fabric\", \"version\": \"0.16\" }%1 }")
                .arg(worlds)
                .toUtf8();
        };
        const QString hash(64, 'c');
        FdzPack::PackMeta meta;
        QString error;

        QVERIFY(FdzPack::parsePackMeta(make(""), meta, error));  // sin mundos es válido
        QVERIFY(meta.worlds.isEmpty());

        QVERIFY2(FdzPack::parsePackMeta(make(", \"mundos\": { \"politica\": \"reemplazar\", \"archivos\": [ { \"nombre\": \"KEO\", "
                                             "\"archivo\": \"mundos/KEO.zip\", \"sha256\": \"" +
                                             hash + "\" } ] }"),
                                        meta, error),
                 qPrintable(error));
        QCOMPARE(int(meta.worldPolicy), int(FdzPack::WorldPolicy::Replace));
        QCOMPARE(meta.worlds.size(), 1);
        QCOMPARE(meta.worlds[0].name, QString("KEO"));
        QCOMPARE(meta.worlds[0].file, QString("mundos/KEO.zip"));
        QCOMPARE(meta.worlds[0].sha256.hex(), hash);

        QVERIFY(FdzPack::parsePackMeta(make(", \"mundos\": { \"politica\": \"primera-vez\", \"archivos\": [] }"), meta, error));
        QCOMPARE(int(meta.worldPolicy), int(FdzPack::WorldPolicy::FirstTime));

        const QString entry = "{ \"nombre\": \"KEO\", \"archivo\": \"mundos/KEO.zip\", \"sha256\": \"" + hash + "\" }";
        // política desconocida o ausente
        QVERIFY(!FdzPack::parsePackMeta(make(", \"mundos\": { \"politica\": \"siempre\", \"archivos\": [ " + entry + " ] }"), meta, error));
        QVERIFY(!FdzPack::parsePackMeta(make(", \"mundos\": { \"archivos\": [ " + entry + " ] }"), meta, error));
        // nombre peligroso, archivo fuera de la carpeta o que no es .zip, hash roto, nombre repetido
        auto with = [&](const QString& item) {
            return make(", \"mundos\": { \"politica\": \"primera-vez\", \"archivos\": [ " + item + " ] }");
        };
        QVERIFY(!FdzPack::parsePackMeta(with("{ \"nombre\": \"../x\", \"archivo\": \"mundos/x.zip\", \"sha256\": \"" + hash + "\" }"), meta, error));
        QVERIFY(!FdzPack::parsePackMeta(with("{ \"nombre\": \"KEO\", \"archivo\": \"../KEO.zip\", \"sha256\": \"" + hash + "\" }"), meta, error));
        QVERIFY(!FdzPack::parsePackMeta(with("{ \"nombre\": \"KEO\", \"archivo\": \"mundos/KEO.rar\", \"sha256\": \"" + hash + "\" }"), meta, error));
        QVERIFY(!FdzPack::parsePackMeta(with("{ \"nombre\": \"KEO\", \"archivo\": \"mundos/KEO.zip\", \"sha256\": \"123\" }"), meta, error));
        QVERIFY(!FdzPack::parsePackMeta(with(entry + ", " + entry.toLower()), meta, error));
    }

    void serverAddressValidation()
    {
        QVERIFY(FdzPack::isValidServerAddress("play.fdz.example"));
        QVERIFY(FdzPack::isValidServerAddress("play.fdz.example:25570"));
        QVERIFY(FdzPack::isValidServerAddress("192.168.1.10"));
        QVERIFY(FdzPack::isValidServerAddress("localhost"));
        QVERIFY(FdzPack::isValidServerAddress("[::1]:25565"));
        QVERIFY(!FdzPack::isValidServerAddress(""));
        QVERIFY(!FdzPack::isValidServerAddress("con espacio.example"));
        QVERIFY(!FdzPack::isValidServerAddress("host:0"));
        QVERIFY(!FdzPack::isValidServerAddress("host:99999"));
        QVERIFY(!FdzPack::isValidServerAddress("host:abc"));
        QVERIFY(!FdzPack::isValidServerAddress("-empieza.example"));
        QVERIFY(!FdzPack::isValidServerAddress("a/b.example"));
        QVERIFY(!FdzPack::isValidServerAddress("host;rm -rf"));
    }

    void rejectsBadPackMeta()
    {
        FdzPack::PackMeta meta;
        QString error;
        const QString loader = "\"loader\": { \"tipo\": \"fabric\", \"version\": \"0.16\" }";
        auto make = [&](const QString& fields) {
            return QString("{ \"formato\": 1, \"id\": \"keo\", \"nombre\": \"K\", \"version\": \"1\", \"minecraft\": \"1.21.1\", %1 }")
                .arg(fields)
                .toUtf8();
        };
        QVERIFY(FdzPack::parsePackMeta(make(loader), meta, error));
        QVERIFY(!FdzPack::parsePackMeta("no es json", meta, error));
        QVERIFY(!FdzPack::parsePackMeta(R"({ "id": "keo" })", meta, error));  // sin formato
        QVERIFY(!FdzPack::parsePackMeta(R"({ "formato": 2 })", meta, error));  // más nuevo que el launcher
        QVERIFY(!FdzPack::parsePackMeta(make("\"loader\": { \"tipo\": \"liteloader\", \"version\": \"1\" }"), meta, error));
        QVERIFY(!FdzPack::parsePackMeta(make(loader + ", \"icono\": \"../x.png\""), meta, error));
        QVERIFY(!FdzPack::parsePackMeta(make(loader + ", \"ram-minima-mb\": -5"), meta, error));
    }

    void fileUrlEncodesPath()
    {
        const QUrl folder("https://ejemplo.github.io/fdz-modpacks/packs/keo/");
        QCOMPARE(FdzPack::fileUrl(folder, "pack.toml").toEncoded(), QByteArray("https://ejemplo.github.io/fdz-modpacks/packs/keo/pack.toml"));
        QCOMPARE(FdzPack::fileUrl(folder, "mods/Cinematic Interaction.jar").toEncoded(),
                 QByteArray("https://ejemplo.github.io/fdz-modpacks/packs/keo/mods/Cinematic%20Interaction.jar"));
        // una ruta que se sale de la carpeta no genera URL
        QVERIFY(FdzPack::fileUrl(folder, "../otro/pack.toml").isEmpty());
    }
};

QTEST_GUILESS_MAIN(FdzPackFormatTest)

#include "FdzPackFormat_test.moc"
