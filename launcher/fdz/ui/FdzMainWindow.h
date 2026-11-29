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

#include <QPointer>
#include <QWidget>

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
class QMenu;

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
    void changeEvent(QEvent* event) override;
    void moveEvent(QMoveEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

   private:
    explicit FdzMainWindow(MainWindow* classic);

    // Construcción
    QWidget* buildTitleBar();
    QWidget* buildProfileBar();
    QWidget* buildPackCard();
    QWidget* buildBottomStrip();
    void buildSidePanel();

    // Panel lateral
    void togglePanel();
    void openPanel();
    void closePanel();
    bool panelFitsOutside() const;
    void placePanel();

    // Datos
    void reloadInstances();
    void selectInstance(const QString& id);
    BaseInstance* selectedInstance() const;
    void refreshPackCard();
    void refreshProfile();
    void refreshPlayTime();
    void refreshServerStatus();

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

    QWidget* m_titleBar = nullptr;
    QToolButton* m_menuButton = nullptr;
    QToolButton* m_maxButton = nullptr;
    QToolButton* m_profileButton = nullptr;

    QLabel* m_packIcon = nullptr;
    QLabel* m_packName = nullptr;
    QLabel* m_packInfo = nullptr;
    QPushButton* m_playButton = nullptr;

    QLabel* m_newsLabel = nullptr;
    QLabel* m_statusLabel = nullptr;
    QLabel* m_timeLabel = nullptr;

    QFrame* m_panel = nullptr;
    QListWidget* m_packList = nullptr;
    QPropertyAnimation* m_panelAnim = nullptr;
    bool m_panelOpen = false;
    bool m_panelOutside = true;

    QTimer* m_pingTimer = nullptr;
    int m_pingSerial = 0;
    bool m_closingForReal = false;
};
