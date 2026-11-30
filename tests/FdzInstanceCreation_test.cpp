// SPDX-License-Identifier: GPL-3.0-only
// FDZ Launcher: datos con los que se crea la instancia de un modpack (fdz/modpacks/FdzInstanceCreationTask.h)

#include <QTest>

#include "fdz/modpacks/FdzInstanceCreationTask.h"

class FdzInstanceCreationTest : public QObject {
    Q_OBJECT
   private slots:
    void loaderComponents()
    {
        QCOMPARE(FdzPack::loaderComponentUid("neoforge"), QString("net.neoforged"));
        QCOMPARE(FdzPack::loaderComponentUid("forge"), QString("net.minecraftforge"));
        QCOMPARE(FdzPack::loaderComponentUid("fabric"), QString("net.fabricmc.fabric-loader"));
        QCOMPARE(FdzPack::loaderComponentUid("quilt"), QString("org.quiltmc.quilt-loader"));
        QVERIFY(FdzPack::loaderComponentUid("liteloader").isEmpty());
        QVERIFY(FdzPack::loaderComponentUid("").isEmpty());
    }

    void packMinimumWinsOverSmallDefault()
    {
        // PC con poca RAM: el launcher usaría 2730 MB, pero el pack necesita 6144.
        const FdzPack::Memory memory = FdzPack::memoryForPack(6144, 2730);
        QCOMPARE(memory.maxMb, 6144);
        QCOMPARE(memory.minMb, 512);
    }

    void defaultWinsWhenPackHasNoMinimumOrLowerOne()
    {
        QCOMPARE(FdzPack::memoryForPack(0, 4096).maxMb, 4096);
        QCOMPARE(FdzPack::memoryForPack(3000, 4096).maxMb, 4096);
        QCOMPARE(FdzPack::memoryForPack(4096, 4096).maxMb, 4096);
    }

    void updateOnlyRaisesMemory()
    {
        QCOMPARE(FdzPack::maxMemoryAfterUpdate(4096, 6144), 6144);    // el pack subió su mínimo
        QCOMPARE(FdzPack::maxMemoryAfterUpdate(12288, 6144), 12288);  // el jugador eligió más: se respeta
        QCOMPARE(FdzPack::maxMemoryAfterUpdate(4096, 0), 4096);       // el pack no pide nada
    }

    void playerChoiceStaysBetweenPackMinimumAndPcRam()
    {
        QCOMPARE(FdzPack::clampMemory(8192, 6144, 16384), 8192);   // dentro del rango
        QCOMPARE(FdzPack::clampMemory(2048, 6144, 16384), 6144);   // no baja del mínimo del pack
        QCOMPARE(FdzPack::clampMemory(32768, 6144, 16384), 16384);  // no pasa de la RAM del PC
        // un PC con menos RAM que el mínimo del pack: manda el mínimo del pack
        QCOMPARE(FdzPack::clampMemory(4096, 6144, 4096), 6144);
        // RAM del PC desconocida: sin tope
        QCOMPARE(FdzPack::clampMemory(20000, 6144, 0), 20000);
        // pack sin mínimo
        QCOMPARE(FdzPack::clampMemory(1024, 0, 16384), 1024);
    }

    void jvmMinimumNeverExceedsMaximum()
    {
        // PC diminuta sin mínimo del pack: la mínima baja junto con la máxima.
        const FdzPack::Memory memory = FdzPack::memoryForPack(0, 256);
        QCOMPARE(memory.maxMb, 256);
        QCOMPARE(memory.minMb, 256);
    }
};

QTEST_GUILESS_MAIN(FdzInstanceCreationTest)

#include "FdzInstanceCreation_test.moc"
