// SPDX-License-Identifier: GPL-3.0-only

#include <QTemporaryDir>
#include <QTest>

#include <updater/UpdateGuard.h>

using UpdateGuard::Decision;

class UpdateGuardTest : public QObject {
    Q_OBJECT

    QTemporaryDir m_dir;
    int m_n = 0;

    // cada prueba usa su propio archivo, como el fdzlauncher_update.cfg real
    QString cfgPath() { return m_dir.filePath(QString("update_%1.cfg").arg(m_n++)); }

   private slots:
    void freshStateProceeds()
    {
        QSettings cfg(cfgPath(), QSettings::IniFormat);
        QCOMPARE(UpdateGuard::check(cfg, "1.0.1", Version("1.0.0")), Decision::Proceed);
    }

    // El caso del bucle: se lanzó el instalador para 1.0.1, pero tras reiniciar sigue instalada la 1.0.0
    void sameTagAfterSilentFailureIsBlockedAndNotifiedOnce()
    {
        QSettings cfg(cfgPath(), QSettings::IniFormat);
        UpdateGuard::recordInstallStart(cfg, "1.0.1");

        QCOMPARE(UpdateGuard::check(cfg, "1.0.1", Version("1.0.0")), Decision::BlockedFirstTime);
        QCOMPARE(UpdateGuard::check(cfg, "1.0.1", Version("1.0.0")), Decision::Blocked);
        QCOMPARE(UpdateGuard::check(cfg, "1.0.1", Version("1.0.0")), Decision::Blocked);
    }

    // Una actualización que funcionó no deja freno: tras reiniciar la versión instalada ya es la nueva
    void successfulUpdateClearsThePendingState()
    {
        QSettings cfg(cfgPath(), QSettings::IniFormat);
        UpdateGuard::recordInstallStart(cfg, "1.0.1");

        UpdateGuard::clearIfInstalled(cfg, Version("1.0.1"));
        QVERIFY(UpdateGuard::pendingTag(cfg).isEmpty());
        QCOMPARE(UpdateGuard::attempts(cfg), 0);
        // y una versión posterior se instala con normalidad
        QCOMPARE(UpdateGuard::check(cfg, "1.0.2", Version("1.0.1")), Decision::Proceed);
    }

    void aNewerTagIsNotBlockedByAnOlderFailure()
    {
        QSettings cfg(cfgPath(), QSettings::IniFormat);
        UpdateGuard::recordInstallStart(cfg, "1.0.1");
        QCOMPARE(UpdateGuard::check(cfg, "1.0.2", Version("1.0.0")), Decision::Proceed);
    }

    // El jugador vio el error del actualizador y eligió Jugar: el próximo inicio vuelve a intentar
    void failureReportedByTheUpdaterAllowsRetry()
    {
        QSettings cfg(cfgPath(), QSettings::IniFormat);
        UpdateGuard::recordInstallStart(cfg, "1.0.1");
        UpdateGuard::recordFailure(cfg);
        QCOMPARE(UpdateGuard::check(cfg, "1.0.1", Version("1.0.0")), Decision::Proceed);
    }

    // "Buscar actualizaciones" a mano salta el freno y vuelve a permitir el aviso
    void manualCheckResetsTheBrake()
    {
        QSettings cfg(cfgPath(), QSettings::IniFormat);
        UpdateGuard::recordInstallStart(cfg, "1.0.1");
        QCOMPARE(UpdateGuard::check(cfg, "1.0.1", Version("1.0.0")), Decision::BlockedFirstTime);

        UpdateGuard::reset(cfg);
        QCOMPARE(UpdateGuard::check(cfg, "1.0.1", Version("1.0.0")), Decision::Proceed);
        // si vuelve a fallar en silencio, se vuelve a avisar (una vez)
        UpdateGuard::recordInstallStart(cfg, "1.0.1");
        QCOMPARE(UpdateGuard::check(cfg, "1.0.1", Version("1.0.0")), Decision::BlockedFirstTime);
    }

    void attemptsAreCountedPerTag()
    {
        QSettings cfg(cfgPath(), QSettings::IniFormat);
        UpdateGuard::recordInstallStart(cfg, "1.0.1");
        UpdateGuard::recordInstallStart(cfg, "1.0.1");
        QCOMPARE(UpdateGuard::attempts(cfg), 2);
        UpdateGuard::recordInstallStart(cfg, "1.0.2");
        QCOMPARE(UpdateGuard::attempts(cfg), 1);
        QCOMPARE(UpdateGuard::pendingTag(cfg), QString("1.0.2"));
    }

    // Una pre-release instalada sigue estando por debajo de su versión normal
    void preReleaseBelowItsReleaseStillCountsAsNotInstalled()
    {
        QSettings cfg(cfgPath(), QSettings::IniFormat);
        UpdateGuard::recordInstallStart(cfg, "1.1.0");
        QCOMPARE(UpdateGuard::check(cfg, "1.1.0", Version("1.1.0-beta.1")), Decision::BlockedFirstTime);
    }

    // El estado sobrevive a reiniciar (se vuelve a abrir el archivo, como hace el launcher en el siguiente inicio)
    void stateSurvivesReopeningTheFile()
    {
        const auto path = cfgPath();
        {
            QSettings writer(path, QSettings::IniFormat);
            UpdateGuard::recordInstallStart(writer, "1.0.1");
        }
        QSettings reader(path, QSettings::IniFormat);
        QCOMPARE(UpdateGuard::check(reader, "1.0.1", Version("1.0.0")), Decision::BlockedFirstTime);
    }
};

QTEST_GUILESS_MAIN(UpdateGuardTest)

#include "UpdateGuard_test.moc"
