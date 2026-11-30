// SPDX-License-Identifier: GPL-3.0-only
/*
 *  FDZ Launcher - ventana principal para jugadores
 *
 *  Ventana sin bordes con barra propia, panel lateral desplegable (lista de
 *  modpacks y opciones), tarjeta del modpack seleccionado con botón Jugar,
 *  perfil de la cuenta, noticias, estado del servidor y tiempo de juego.
 *
 *  La ventana clásica (MainWindow) sigue existiendo oculta y se abre con
 *  Ctrl+Shift+A como modo administrador.
 */

#pragma once

#include <QHash>
#include <QPixmap>
#include <QPointer>
#include <QRect>
#include <QSet>
#include <QWidget>
#include <memory>

#include "fdz/modpacks/FdzNews.h"
#include "fdz/modpacks/FdzPackIndex.h"
#include "net/NetJob.h"
#include "settings/SettingsObject.h"

class MainWindow;
class BaseInstance;
class QLabel;
class QPushButton;
class QToolButton;
class QListWidget;
class QListWidgetItem;
class QFrame;
class QTimer;
class QPropertyAnimation;
class QAction;
class QMenu;
class QStackedWidget;
class QVBoxLayout;
class PageContainer;
class GenericPageProvider;
class QColor;

class FdzMainWindow : public QWidget {
    Q_OBJECT

   public:
    /** Crea la ventana (o la trae al frente si ya existe). */
    static FdzMainWindow* open(MainWindow* classic, bool minimized);
    /** Ventana abierta actualmente, o nullptr. */
    static FdzMainWindow* current();

    ~FdzMainWindow() override;

   protected:
    void closeEvent(QCloseEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void changeEvent(QEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

   private:
    explicit FdzMainWindow(MainWindow* classic);

    // Construcción
    QWidget* buildTitleBar();
    QWidget* buildHero();
    QWidget* buildBottomArea();
    void buildDrawer();

    // Panel lateral dentro de la ventana: sale del borde izquierdo hacia la derecha.
    // Muestra el menú o, al elegir Ajustes/Cuentas, las páginas de ajustes embebidas.
    void toggleDrawer();
    void openDrawer();
    void closeDrawer();
    void animateDrawer(const QRect& end);
    QRect drawerRect() const;
    void layoutOverlay();
    void showSettings(const QString& page);
    bool closeSettings(bool save);

    // Datos
    void reloadInstances();
    void selectInstance(const QString& id);

    // Modpacks del repo (índice general): los que ya están instalados se muestran como instancias y los que
    // faltan, como "por instalar". Una ficha por pack con ícono, descripción, versiones y novedades.
    void refreshIndex();
    void loadPackIcon(const FdzPackEntry& entry);
    void applyPackIcons();
    const FdzPackEntry* selectedRemote() const;
    const FdzPackEntry* remoteEntryFor(BaseInstance* instance) const;
    const FdzPackEntry* entryById(const QString& id) const;
    QList<const FdzPackEntry*> visibleRemoteEntries() const;

    // Packs ocultos: se muestran con un código de acceso o en modo administrador (Ctrl+Shift+A). Como el repo es
    // público, esto solo los esconde de la lista; no protege sus archivos.
    void loadHiddenEntries();
    void fetchHiddenMeta(const FdzPackEntry& stub);
    bool isInstalled(const QString& packId) const;
    void unlockWithCode();
    QPixmap packPixmap(const FdzPackEntry* remote, BaseInstance* instance) const;
    void installAndPlay(const FdzPackEntry& entry);

    // Noticias del pack seleccionado (news.json del pack): el título de la más reciente en el pie y todas al hacer clic.
    QString selectedPackId() const;
    QString selectedPackName() const;
    void refreshNews();
    void updateNewsLabel();
    BaseInstance* selectedInstance() const;
    void refreshPackCard();
    void updateInstanceMenu();
    void refreshProfile();
    void refreshPlayTime();
    void refreshServerStatus();
    void setServerState(const QString& text, const QColor& dot);

    // Acciones
    void playSelected();
    void showAccountsMenu();
    void editSelected();
    void openSelectedFolder();
    void exportSelected();
    void copySelected();
    void deleteSelected();
    void showClassicWindow();

    Qt::Edges edgesAt(const QPoint& pos) const;

    QPointer<MainWindow> m_classic;
    QString m_selectedId;

    QFrame* m_frame = nullptr;
    QWidget* m_titleBar = nullptr;
    QToolButton* m_menuButton = nullptr;
    QToolButton* m_maxButton = nullptr;
    QToolButton* m_profileButton = nullptr;

    QLabel* m_packIcon = nullptr;
    QLabel* m_packName = nullptr;
    QLabel* m_packInfo = nullptr;
    QPushButton* m_playButton = nullptr;

    QLabel* m_playTimeLabel = nullptr;
    QLabel* m_emptyHint = nullptr;
    QLabel* m_newsLabel = nullptr;
    QLabel* m_packDescription = nullptr;
    QLabel* m_packNotes = nullptr;
    QPushButton* m_instanceButton = nullptr;

    FdzPackIndex m_index;
    bool m_indexLoaded = false;
    bool m_indexFromCache = false;
    bool m_indexFailed = false;
    QList<NetJob::Ptr> m_iconJobs;  // descargas de íconos en curso
    QPointer<FdzPackIndexTask> m_indexTask;
    QTimer* m_indexTimer = nullptr;
    QHash<QString, FdzPackEntry> m_hiddenEntries;  // datos de los packs ocultos que se pueden mostrar, por id
    QSet<QString> m_unlocked;                      // ids de los packs ocultos que el jugador desbloqueó con un código
    QString m_pendingUnlock;                       // pack recién desbloqueado, a la espera de sus datos
    bool m_admin = false;                          // modo administrador de esta sesión (Ctrl+Shift+A)
    QHash<QString, QPixmap> m_packIcons;           // íconos de los packs del repo, por id
    QHash<QString, QList<FdzPack::NewsItem>> m_news;  // noticias ya consultadas, por id de pack
    QHash<QString, qint64> m_newsFetchedAt;           // cuándo se consultaron (ms desde 1970), para no repetir seguido
    QPointer<FdzNewsTask> m_newsTask;
    QString m_newsTaskPack;
    bool m_installing = false;
    QLabel* m_statusDot = nullptr;
    QLabel* m_statusLabel = nullptr;

    QListWidget* m_packList = nullptr;

    // Entradas del menú del modpack que cambian si el pack es cerrado
    QAction* m_editAction = nullptr;
    QAction* m_memoryAction = nullptr;
    QAction* m_exportAction = nullptr;
    QAction* m_copyAction = nullptr;

    QWidget* m_scrim = nullptr;
    QFrame* m_drawer = nullptr;
    QStackedWidget* m_drawerStack = nullptr;
    QVBoxLayout* m_settingsLayout = nullptr;
    QPropertyAnimation* m_drawerAnim = nullptr;
    bool m_drawerOpen = false;
    bool m_settingsMode = false;
    PageContainer* m_settingsContainer = nullptr;
    std::unique_ptr<GenericPageProvider> m_accountsProvider;  // solo la página de Cuentas (abre rápido)
    bool m_settingsAccountsOnly = false;
    std::unique_ptr<SettingsObject::Lock> m_settingsLock;

    QTimer* m_pingTimer = nullptr;
    int m_pingSerial = 0;
    bool m_closingForReal = false;
};
