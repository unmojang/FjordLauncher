// SPDX-License-Identifier: GPL-3.0-only
// FDZ Launcher: lectura del índice general de modpacks (fdz/modpacks/FdzPackIndex.h)

#include <QTest>

#include <QCryptographicHash>

#include "fdz/modpacks/FdzPackFormat.h"
#include "fdz/modpacks/FdzPackIndex.h"

namespace {
const char* kHash = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
}

class FdzPackIndexTest : public QObject {
    Q_OBJECT
   private slots:
    void parsesVisibleAndHiddenPacks()
    {
        QByteArray json = R"({
            "formato": 1,
            "packs": [
              { "id": "keo-1211", "nombre": "KEO", "descripcion": "Pack principal", "icono": "icon.png",
                "version": "1.4.0", "minecraft": "1.21.1", "actualizado": "2026-11-29",
                "loader": { "tipo": "NeoForge", "version": "21.1.266" } },
              { "id": "h-7f3a9c", "oculto": true, "codigo-hash": "@HASH@" }
            ]
        })";
        json.replace("@HASH@", kHash);
        FdzPackIndex index;
        QString error;
        QVERIFY(FdzPackIndex::parse(json, index, error));
        QCOMPARE(index.packs.size(), 2);

        const FdzPackEntry* keo = index.find("keo-1211");
        QVERIFY(keo);
        QCOMPARE(keo->name, QString("KEO"));
        QCOMPARE(keo->loaderType, QString("neoforge"));  // se normaliza a minúsculas
        QCOMPARE(keo->loaderVersion, QString("21.1.266"));
        QVERIFY(!keo->hidden);

        const FdzPackEntry* hidden = index.find("h-7f3a9c");
        QVERIFY(hidden);
        QVERIFY(hidden->hidden);
        QCOMPARE(hidden->codeHash, QString(kHash));
        QVERIFY(hidden->name.isEmpty());

        QVERIFY(index.find("no-existe") == nullptr);
    }

    void readsNotesAndDropsUnsafeIcons()
    {
        const QByteArray json = R"({
            "formato": 1,
            "packs": [
              { "id": "con-notas", "nombre": "A", "version": "1", "minecraft": "1.21.1", "icono": "icon.png",
                "notas": "Se agregó X y se corrigió Y", "loader": { "tipo": "fabric", "version": "0.16" } },
              { "id": "icono-malo", "nombre": "B", "version": "1", "minecraft": "1.21.1", "icono": "../../fuera.png",
                "loader": { "tipo": "fabric", "version": "0.16" } }
            ]
        })";
        FdzPackIndex index;
        QString error;
        QVERIFY(FdzPackIndex::parse(json, index, error));
        QCOMPARE(index.packs.size(), 2);
        QCOMPARE(index.find("con-notas")->notes, QString("Se agregó X y se corrigió Y"));
        QCOMPARE(index.find("con-notas")->icon, QString("icon.png"));
        // un ícono que se sale de la carpeta se ignora, pero el pack se conserva
        QVERIFY(index.find("icono-malo")->icon.isEmpty());
    }

    void skipsBrokenEntriesButKeepsTheRest()
    {
        const QByteArray json = R"({
            "formato": 1,
            "packs": [
              { "id": "../malo", "nombre": "X", "version": "1", "minecraft": "1.21.1",
                "loader": { "tipo": "fabric", "version": "0.16" } },
              { "id": "sin-loader", "nombre": "X", "version": "1", "minecraft": "1.21.1" },
              { "id": "loader-raro", "nombre": "X", "version": "1", "minecraft": "1.21.1",
                "loader": { "tipo": "liteloader", "version": "1" } },
              { "id": "oculto-sin-hash", "oculto": true },
              { "id": "bueno", "nombre": "Bueno", "version": "2.0.0", "minecraft": "1.20.1",
                "loader": { "tipo": "fabric", "version": "0.16.0" } },
              { "id": "bueno", "nombre": "Repetido", "version": "9", "minecraft": "1.20.1",
                "loader": { "tipo": "fabric", "version": "0.16.0" } }
            ]
        })";
        FdzPackIndex index;
        QString error;
        QVERIFY(FdzPackIndex::parse(json, index, error));
        QCOMPARE(index.packs.size(), 1);
        QCOMPARE(index.packs.first().id, QString("bueno"));
        QCOMPARE(index.packs.first().name, QString("Bueno"));  // se queda la primera, no la repetida
    }

    void codeHashIgnoresCaseAndSpaces()
    {
        // sha256("hola-mundo-123")
        const QString expected = QString::fromLatin1(QCryptographicHash::hash("hola-mundo-123", QCryptographicHash::Sha256).toHex());
        QCOMPARE(FdzPackIndex::codeHash("hola-mundo-123"), expected);
        QCOMPARE(FdzPackIndex::codeHash("  HOLA-Mundo-123 \n"), expected);
        QVERIFY(FdzPackIndex::codeHash("otro-codigo") != expected);
        QVERIFY(FdzPackIndex::codeHash("").isEmpty());
        QVERIFY(FdzPackIndex::codeHash("   ").isEmpty());
    }

    void findsHiddenPacksByCodeOnly()
    {
        const QString hash = FdzPackIndex::codeHash("secreto-de-prueba");
        QByteArray json = R"({
            "formato": 1,
            "packs": [
              { "id": "visible", "nombre": "V", "version": "1", "minecraft": "1.21.1", "loader": { "tipo": "fabric", "version": "0.16" } },
              { "id": "h-aaaaaa", "oculto": true, "codigo-hash": "@HASH@" }
            ]
        })";
        json.replace("@HASH@", hash.toLatin1());
        FdzPackIndex index;
        QString error;
        QVERIFY(FdzPackIndex::parse(json, index, error));

        const FdzPackEntry* found = index.findHiddenByCode(" Secreto-De-Prueba ");
        QVERIFY(found);
        QCOMPARE(found->id, QString("h-aaaaaa"));
        QVERIFY(index.findHiddenByCode("codigo-equivocado") == nullptr);
        QVERIFY(index.findHiddenByCode("") == nullptr);
        // el hash de un pack visible no abre nada (los visibles no tienen código)
        QVERIFY(index.findHiddenByCode("visible") == nullptr);
    }

    void hiddenEntryTakesItsDataFromMeta()
    {
        FdzPackEntry stub;
        stub.id = "h-aaaaaa";
        stub.hidden = true;
        stub.codeHash = QString(64, 'a');

        FdzPack::PackMeta meta;
        meta.id = "h-aaaaaa";
        meta.name = "Pack secreto";
        meta.description = "Solo para amigos";
        meta.icon = "icon.png";
        meta.version = "2.1.0";
        meta.minecraft = "1.21.1";
        meta.loaderType = "neoforge";
        meta.loaderVersion = "21.1.266";
        meta.notes = "Novedades";

        const FdzPackEntry entry = FdzPackIndex::hiddenEntryFromMeta(stub, meta);
        QCOMPARE(entry.id, QString("h-aaaaaa"));
        QCOMPARE(entry.name, QString("Pack secreto"));
        QCOMPARE(entry.version, QString("2.1.0"));
        QCOMPARE(entry.loaderType, QString("neoforge"));
        QCOMPARE(entry.notes, QString("Novedades"));
        QVERIFY(entry.hidden);
        QCOMPARE(entry.codeHash, QString(64, 'a'));  // se conserva
    }

    void rejectsBadDocuments()
    {
        FdzPackIndex index;
        QString error;

        QVERIFY(!FdzPackIndex::parse("esto no es json", index, error));
        QVERIFY(!error.isEmpty());

        error.clear();
        QVERIFY(!FdzPackIndex::parse(R"({ "packs": [] })", index, error));  // sin formato
        QVERIFY(!error.isEmpty());

        error.clear();
        QVERIFY(!FdzPackIndex::parse(R"({ "formato": 2, "packs": [] })", index, error));  // más nuevo que el launcher
        QVERIFY(!error.isEmpty());
    }

    void emptyIndexIsValid()
    {
        FdzPackIndex index;
        QString error;
        QVERIFY(FdzPackIndex::parse(R"({ "formato": 1, "packs": [] })", index, error));
        QVERIFY(index.packs.isEmpty());
    }

    void idValidation()
    {
        QVERIFY(FdzPackIndex::isValidId("keo-1211"));
        QVERIFY(FdzPackIndex::isValidId("h-7f3a9c"));
        QVERIFY(FdzPackIndex::isValidId("a"));
        QVERIFY(!FdzPackIndex::isValidId(""));
        QVERIFY(!FdzPackIndex::isValidId("-empieza-con-guion"));
        QVERIFY(!FdzPackIndex::isValidId("Mayusculas"));
        QVERIFY(!FdzPackIndex::isValidId("con espacio"));
        QVERIFY(!FdzPackIndex::isValidId("a/b"));
        QVERIFY(!FdzPackIndex::isValidId(".."));
        QVERIFY(!FdzPackIndex::isValidId(QString(65, 'a')));  // más de 64 caracteres
    }

    void packUrlBuildsFolderUnderSite()
    {
        QCOMPARE(FdzPackIndex::packUrl(QUrl("https://ejemplo.github.io/fdz-modpacks/"), "keo-1211").toString(),
                 QString("https://ejemplo.github.io/fdz-modpacks/packs/keo-1211/"));
        // sin barra final también funciona
        QCOMPARE(FdzPackIndex::packUrl(QUrl("https://ejemplo.github.io/fdz-modpacks"), "keo-1211").toString(),
                 QString("https://ejemplo.github.io/fdz-modpacks/packs/keo-1211/"));
        // un id que no sirve no genera URL
        QVERIFY(FdzPackIndex::packUrl(QUrl("https://ejemplo.github.io/fdz-modpacks/"), "../x").isEmpty());
    }
};

QTEST_GUILESS_MAIN(FdzPackIndexTest)

#include "FdzPackIndex_test.moc"
