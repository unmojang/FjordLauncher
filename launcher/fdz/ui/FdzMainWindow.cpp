// SPDX-License-Identifier: GPL-3.0-only
/*
 *  FDZ Launcher - ventana principal para jugadores
 */

#include "FdzMainWindow.h"

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QFrame>
#include <QGraphicsDropShadowEffect>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QRadialGradient>
#include <QScrollBar>
#include <QShortcut>
#include <QStackedWidget>
#include <QStyle>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <QWindow>

#include "Application.h"
#include "BaseInstance.h"
#include "BuildConfig.h"
#include "DesktopServices.h"
#include "FdzMemoryDialog.h"
#include "FdzPalette.h"
#include "InstanceCopyTask.h"
#include "InstanceDirUpdate.h"
#include "InstanceList.h"
#include "MMCTime.h"
#include "QObjectPtr.h"
#include "icons/IconList.h"
#include "minecraft/auth/AccountList.h"
#include "minecraft/auth/MinecraftAccount.h"
#include "settings/SettingsObject.h"
#include "ui/MainWindow.h"
#include "ui/dialogs/AboutDialog.h"
#include "ui/dialogs/CopyInstanceDialog.h"
#include "ui/dialogs/CustomMessageBox.h"
#include "ui/dialogs/ExportInstanceDialog.h"
#include "ui/dialogs/ProgressDialog.h"
#include "ui/pages/BasePageProvider.h"
#include "ui/pages/global/AccountListPage.h"
#include "ui/pages/instance/ServerPingTask.h"
#include "ui/widgets/PageContainer.h"

namespace {

// Medidas
constexpr int kResizeMargin = 10;  // borde transparente: sombra y zona para redimensionar
constexpr int kTitleHeight = 42;   // barra superior
constexpr int kDrawerWidth = 270;  // panel lateral (menú)
constexpr int kCornerRadius = 12;
constexpr int kTileWidth = 112;
constexpr int kPingIntervalMs = 60 * 1000;

QPointer<FdzMainWindow> s_current;

// Hoja de estilo de la ventana. Los @marcadores@ vienen de FdzPalette.h (mismo morado y negro que el tema global).
QString buildStyle(bool maximized)
{
    const QString radius = QString::number(maximized ? 0 : kCornerRadius - 1);
    QString css = R"(
#FdzFrame { background: @black@; border: 1px solid @border@; border-radius: @r@px; }
#FdzFrame[maximized="true"] { border: none; border-radius: 0px; }

#FdzTitleBar { background: @black@; border-top-left-radius: @r@px; border-top-right-radius: @r@px; }
#FdzTitleBar QLabel#FdzTitle { color: @muted@; font-size: 12px; font-weight: 600; }
#FdzTitleBar QToolButton { background: transparent; border: none; border-radius: 7px; min-width: 34px; min-height: 28px; }
#FdzTitleBar QToolButton:hover { background: rgba(255,255,255,0.08); }
#FdzTitleBar QToolButton:pressed { background: rgba(255,255,255,0.14); }
#FdzTitleBar QToolButton#FdzClose:hover { background: @bad@; }

QToolButton#FdzProfile { color: @muted@; background: transparent; border: none; border-radius: 10px;
                         padding: 5px 12px 5px 6px; font-size: 13px; font-weight: 600; }
QToolButton#FdzProfile:hover { color: @text@; background: @surface@; }
QToolButton#FdzProfile::menu-indicator { image: none; }

#FdzHero QLabel { color: @text@; background: transparent; }
QLabel#FdzPackName { font-size: 30px; font-weight: 700; color: #ffffff; }
QLabel#FdzPackInfo { color: @muted@; font-size: 13px; }
QLabel#FdzPlayTime { color: @muted@; font-size: 12px; }

QPushButton#FdzPlay { background: @accent@; color: #ffffff; border: none; border-radius: 12px;
                      font-size: 17px; font-weight: 700; padding: 13px 76px; }
QPushButton#FdzPlay:hover { background: @accentHover@; }
QPushButton#FdzPlay:pressed { background: @accentDeep@; }
QPushButton#FdzPlay:disabled { background: @surface@; color: @muted@; }

#FdzBottomArea { background: @black@; border-top: 1px solid @surface@;
                 border-bottom-left-radius: @r@px; border-bottom-right-radius: @r@px; }
#FdzBottomArea QLabel { background: transparent; color: @muted@; font-size: 12px; }

QListWidget#FdzTiles { background: transparent; border: none; outline: 0; color: @muted@; font-size: 12px; }
QListWidget#FdzTiles::item { background: transparent; border: 1px solid transparent; border-radius: 10px; padding: 6px; margin: 2px; color: @muted@; }
QListWidget#FdzTiles::item:hover { background: @surface@; color: @text@; }
QListWidget#FdzTiles::item:selected { background: @surface2@; border-color: @accent@; color: #ffffff; }

#FdzScrim { background: rgba(0,0,0,0.6); border-bottom-left-radius: @r@px; border-bottom-right-radius: @r@px; }
QFrame#FdzDrawer { background: @base@; border: none; border-right: 1px solid @border@; border-bottom-left-radius: @r@px; }
QFrame#FdzDrawer QLabel#FdzPanelTitle { color: #ffffff; font-size: 15px; font-weight: 700; }
QFrame#FdzDrawer QLabel#FdzSection { color: @muted@; font-size: 10px; font-weight: 700; padding-top: 10px; }
QFrame#FdzDrawer QPushButton#FdzSave { background: @accent@; border: none; color: #ffffff; font-weight: 700; padding: 7px 22px; }
QFrame#FdzDrawer QPushButton#FdzSave:hover { background: @accentHover@; }
)";
    css.replace("@r@", radius);
    return Fdz::applyTokens(css);
}

enum class Glyph { Menu, Minimize, Maximize, Restore, Close };

// Iconos de la barra superior dibujados a mano: se ven igual en cualquier fuente
QIcon glyphIcon(Glyph glyph, const QColor& color)
{
    constexpr int size = 16;
    constexpr qreal dpr = 2.0;
    QPixmap pixmap(int(size * dpr), int(size * dpr));
    pixmap.setDevicePixelRatio(dpr);
    pixmap.fill(Qt::transparent);

    QPainter p(&pixmap);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(color, 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    switch (glyph) {
        case Glyph::Menu:
            for (int y : { 4, 8, 12 })
                p.drawLine(QPointF(2.5, y), QPointF(13.5, y));
            break;
        case Glyph::Minimize:
            p.drawLine(QPointF(3.5, 8), QPointF(12.5, 8));
            break;
        case Glyph::Maximize:
            p.drawRoundedRect(QRectF(3.5, 3.5, 9, 9), 1.8, 1.8);
            break;
        case Glyph::Restore:
            p.drawRoundedRect(QRectF(3.5, 5.5, 7, 7), 1.5, 1.5);
            p.drawPolyline(QPolygonF({ QPointF(5.5, 3.5), QPointF(12.5, 3.5), QPointF(12.5, 10.5) }));
            break;
        case Glyph::Close:
            p.drawLine(QPointF(4, 4), QPointF(12, 12));
            p.drawLine(QPointF(12, 4), QPointF(4, 12));
            break;
    }
    p.end();
    return QIcon(pixmap);
}

// Fila del menú lateral, dibujada a mano: texto siempre a la izquierda y flecha opcional a la derecha
class DrawerItem : public QPushButton {
   public:
    DrawerItem(const QString& text, bool arrow, QWidget* parent) : QPushButton(text, parent), m_arrow(arrow)
    {
        setObjectName("FdzDrawerItem");
        setFlat(true);
        setCursor(Qt::PointingHandCursor);
        setAttribute(Qt::WA_Hover);
        setFixedHeight(38);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    }

   protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        if (underMouse() || isDown()) {
            p.setPen(Qt::NoPen);
            p.setBrush(Fdz::kSurface2);
            p.drawRoundedRect(rect(), 8, 8);
        }
        QFont f = font();
        f.setPixelSize(13);
        p.setFont(f);
        const QRect inner = rect().adjusted(12, 0, -12, 0);
        p.setPen(Fdz::kText);
        p.drawText(inner, Qt::AlignVCenter | Qt::AlignLeft, text());
        if (m_arrow) {
            p.setPen(Fdz::kMuted);
            p.drawText(inner, Qt::AlignVCenter | Qt::AlignRight, QStringLiteral("›"));
        }
    }

   private:
    bool m_arrow;
};

QPushButton* makeDrawerButton(QWidget* parent, const QString& text, bool arrow = false)
{
    return new DrawerItem(text, arrow, parent);
}

QLabel* makeLabel(QWidget* parent, const char* objectName, const QString& text = QString())
{
    auto label = new QLabel(text, parent);
    label->setObjectName(objectName);
    return label;
}

// Fondo de la zona principal: negro con un único brillo morado detrás del botón
class HeroWidget : public QWidget {
   public:
    explicit HeroWidget(QWidget* parent) : QWidget(parent) { setObjectName("FdzHero"); }

   protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.fillRect(rect(), Fdz::kBlack);
        QRadialGradient glow(QPointF(width() / 2.0, height() * 0.55), qMax(width(), height()) * 0.55);
        glow.setColorAt(0.0, QColor(124, 92, 255, 70));
        glow.setColorAt(0.6, QColor(74, 47, 168, 22));
        glow.setColorAt(1.0, QColor(74, 47, 168, 0));
        p.fillRect(rect(), glow);
    }
};

// Separa "host:puerto" (puerto por defecto 25565)
void splitAddress(const QString& address, QString& host, int& port)
{
    host = address.trimmed();
    port = 25565;
    const int colon = host.lastIndexOf(':');
    if (colon > 0 && !host.contains(']')) {
        bool ok = false;
        const int parsed = host.mid(colon + 1).toInt(&ok);
        if (ok) {
            port = parsed;
            host = host.left(colon);
        }
    }
}

}  // namespace

// ------------------------------------------------------------------ creación

FdzMainWindow* FdzMainWindow::open(MainWindow* classic, bool minimized)
{
    if (!s_current) {
        s_current = new FdzMainWindow(classic);
    }
    if (minimized) {
        s_current->showMinimized();
    } else {
        s_current->setWindowState(s_current->windowState() & ~Qt::WindowMinimized);
        s_current->show();
        s_current->raise();
        s_current->activateWindow();
    }
    return s_current;
}

FdzMainWindow* FdzMainWindow::current()
{
    return s_current;
}

FdzMainWindow::FdzMainWindow(MainWindow* classic) : QWidget(nullptr, Qt::Window | Qt::FramelessWindowHint), m_classic(classic)
{
    setObjectName("FdzRoot");
    setAttribute(Qt::WA_DeleteOnClose);
    setAttribute(Qt::WA_TranslucentBackground);  // esquinas redondeadas y sombra
    setWindowTitle(BuildConfig.LAUNCHER_DISPLAYNAME);
    setWindowIcon(QApplication::windowIcon());
    setStyleSheet(buildStyle(false));
    setMouseTracking(true);
    setMinimumSize(820, 560);
    resize(1060, 700);

    auto root = new QVBoxLayout(this);
    root->setContentsMargins(kResizeMargin, kResizeMargin, kResizeMargin, kResizeMargin);
    root->setSpacing(0);

    m_frame = new QFrame(this);
    m_frame->setObjectName("FdzFrame");
    m_frame->setProperty("maximized", false);
    // El cursor de redimensionar se pone en la ventana (solo en el borde transparente). Sin esto,
    // los widgets hijos lo heredan y se queda pegado al entrar al marco.
    m_frame->setCursor(Qt::ArrowCursor);
    m_frame->installEventFilter(this);  // reacomoda el panel lateral al cambiar de tamaño
    root->addWidget(m_frame);

    auto frameLayout = new QVBoxLayout(m_frame);
    frameLayout->setContentsMargins(1, 1, 1, 1);
    frameLayout->setSpacing(0);
    frameLayout->addWidget(buildTitleBar());
    frameLayout->addWidget(buildHero(), 1);
    frameLayout->addWidget(buildBottomArea());

    buildDrawer();

    // Modo administrador: interfaz clásica completa
    auto adminShortcut = new QShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_A), this);
    connect(adminShortcut, &QShortcut::activated, this, &FdzMainWindow::showClassicWindow);
    auto escShortcut = new QShortcut(QKeySequence(Qt::Key_Escape), this);
    connect(escShortcut, &QShortcut::activated, this, [this] {
        if (m_drawerOpen)
            closeDrawer();
    });

    // La ventana clásica oculta no debe cerrar la aplicación al cerrarse sola
    if (m_classic) {
        m_classic->installEventFilter(this);
    }

    // Datos
    auto instances = APPLICATION->instances();
    connect(instances, &InstanceList::instancesChanged, this, &FdzMainWindow::reloadInstances);
    connect(instances, &QAbstractItemModel::rowsInserted, this, &FdzMainWindow::reloadInstances);
    connect(instances, &QAbstractItemModel::rowsRemoved, this, &FdzMainWindow::reloadInstances);
    connect(instances, &QAbstractItemModel::dataChanged, this, [this] {
        refreshPackCard();
        refreshPlayTime();
    });
    connect(APPLICATION->accounts(), &AccountList::defaultAccountChanged, this, &FdzMainWindow::refreshProfile);
    connect(APPLICATION->accounts(), &QAbstractItemModel::dataChanged, this, &FdzMainWindow::refreshProfile);

    m_pingTimer = new QTimer(this);
    m_pingTimer->setInterval(kPingIntervalMs);
    connect(m_pingTimer, &QTimer::timeout, this, &FdzMainWindow::refreshServerStatus);
    m_pingTimer->start();

    m_selectedId = APPLICATION->settings()->get("SelectedInstance").toString();
    reloadInstances();
    refreshProfile();
}

FdzMainWindow::~FdzMainWindow() = default;

// ------------------------------------------------------------------ barra superior

QWidget* FdzMainWindow::buildTitleBar()
{
    m_titleBar = new QWidget(this);
    m_titleBar->setObjectName("FdzTitleBar");
    m_titleBar->setAttribute(Qt::WA_StyledBackground);
    m_titleBar->setFixedHeight(kTitleHeight);
    m_titleBar->installEventFilter(this);

    auto layout = new QHBoxLayout(m_titleBar);
    layout->setContentsMargins(8, 0, 8, 0);
    layout->setSpacing(2);

    const QColor ink = Fdz::kText;
    auto iconButton = [this, ink](Glyph glyph, const QString& tip, const char* name = nullptr) {
        auto button = new QToolButton(m_titleBar);
        if (name)
            button->setObjectName(name);
        button->setIcon(glyphIcon(glyph, ink));
        button->setIconSize(QSize(16, 16));
        button->setToolTip(tip);
        button->setCursor(Qt::PointingHandCursor);
        return button;
    };

    m_menuButton = iconButton(Glyph::Menu, tr("Menú"));
    connect(m_menuButton, &QToolButton::clicked, this, &FdzMainWindow::toggleDrawer);
    layout->addWidget(m_menuButton);

    auto title = makeLabel(m_titleBar, "FdzTitle", BuildConfig.LAUNCHER_DISPLAYNAME);
    title->setAttribute(Qt::WA_TransparentForMouseEvents);
    layout->addSpacing(8);
    layout->addWidget(title);
    layout->addStretch(1);

    auto minButton = iconButton(Glyph::Minimize, tr("Minimizar"));
    connect(minButton, &QToolButton::clicked, this, &QWidget::showMinimized);
    layout->addWidget(minButton);

    m_maxButton = iconButton(Glyph::Maximize, tr("Maximizar"));
    connect(m_maxButton, &QToolButton::clicked, this, [this] { isMaximized() ? showNormal() : showMaximized(); });
    layout->addWidget(m_maxButton);

    auto closeButton = iconButton(Glyph::Close, tr("Cerrar"), "FdzClose");
    connect(closeButton, &QToolButton::clicked, this, &QWidget::close);
    layout->addWidget(closeButton);

    return m_titleBar;
}

// ------------------------------------------------------------------ zona principal

QWidget* FdzMainWindow::buildHero()
{
    auto hero = new HeroWidget(this);

    auto layout = new QVBoxLayout(hero);
    layout->setContentsMargins(36, 6, 36, 20);
    layout->setSpacing(0);

    // Perfil, arriba a la derecha
    auto top = new QHBoxLayout();
    top->addStretch(1);
    m_profileButton = new QToolButton(hero);
    m_profileButton->setObjectName("FdzProfile");
    m_profileButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_profileButton->setIconSize(QSize(26, 26));
    m_profileButton->setCursor(Qt::PointingHandCursor);
    connect(m_profileButton, &QToolButton::clicked, this, &FdzMainWindow::showAccountsMenu);
    top->addWidget(m_profileButton);
    layout->addLayout(top);

    // Todo centrado: icono, nombre, versión, botón y tiempo de juego
    layout->addStretch(1);

    m_packIcon = new QLabel(hero);
    m_packIcon->setFixedSize(96, 96);
    m_packIcon->setAlignment(Qt::AlignCenter);
    layout->addWidget(m_packIcon, 0, Qt::AlignHCenter);
    layout->addSpacing(14);

    m_packName = makeLabel(hero, "FdzPackName");
    m_packName->setAlignment(Qt::AlignCenter);
    m_packName->setWordWrap(true);
    layout->addWidget(m_packName);
    layout->addSpacing(2);

    m_packInfo = makeLabel(hero, "FdzPackInfo");
    m_packInfo->setAlignment(Qt::AlignCenter);
    m_packInfo->setWordWrap(true);
    layout->addWidget(m_packInfo);
    layout->addSpacing(26);

    m_playButton = new QPushButton(tr("JUGAR"), hero);
    m_playButton->setObjectName("FdzPlay");
    m_playButton->setCursor(Qt::PointingHandCursor);
    QFont playFont = m_playButton->font();
    playFont.setLetterSpacing(QFont::AbsoluteSpacing, 2.0);
    m_playButton->setFont(playFont);
    auto glow = new QGraphicsDropShadowEffect(m_playButton);
    glow->setColor(QColor(124, 92, 255, 110));
    glow->setBlurRadius(40);
    glow->setOffset(0, 6);
    m_playButton->setGraphicsEffect(glow);
    connect(m_playButton, &QPushButton::clicked, this, &FdzMainWindow::playSelected);
    layout->addWidget(m_playButton, 0, Qt::AlignHCenter);
    layout->addSpacing(14);

    m_playTimeLabel = makeLabel(hero, "FdzPlayTime");
    m_playTimeLabel->setAlignment(Qt::AlignCenter);
    layout->addWidget(m_playTimeLabel);

    layout->addStretch(1);
    return hero;
}

QWidget* FdzMainWindow::buildBottomArea()
{
    auto area = new QWidget(this);
    area->setObjectName("FdzBottomArea");
    area->setAttribute(Qt::WA_StyledBackground);
    auto layout = new QVBoxLayout(area);
    layout->setContentsMargins(24, 10, 24, 12);
    layout->setSpacing(6);

    // Modpacks instalados, centrados
    m_packList = new QListWidget(area);
    m_packList->setObjectName("FdzTiles");
    m_packList->setViewMode(QListView::IconMode);
    m_packList->setFlow(QListView::LeftToRight);
    m_packList->setWrapping(false);
    m_packList->setMovement(QListView::Static);
    m_packList->setResizeMode(QListView::Adjust);
    m_packList->setUniformItemSizes(true);
    m_packList->setIconSize(QSize(36, 36));
    m_packList->setGridSize(QSize(kTileWidth, 84));
    m_packList->setWordWrap(true);
    m_packList->setTextElideMode(Qt::ElideRight);
    m_packList->setSelectionMode(QAbstractItemView::SingleSelection);
    m_packList->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_packList->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_packList->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_packList->setFixedHeight(100);
    m_packList->viewport()->installEventFilter(this);  // rueda del ratón -> desplazamiento horizontal
    connect(m_packList, &QListWidget::currentItemChanged, this, [this](QListWidgetItem* item) {
        if (item)
            selectInstance(item->data(Qt::UserRole).toString());
    });
    layout->addWidget(m_packList, 0, Qt::AlignHCenter);

    m_emptyHint = makeLabel(area, "FdzEmptyHint", tr("Aquí aparecerán tus modpacks."));
    m_emptyHint->setAlignment(Qt::AlignCenter);
    m_emptyHint->setFixedHeight(100);
    layout->addWidget(m_emptyHint);

    // Pie: estado del servidor y noticias, en una sola línea
    auto footer = new QHBoxLayout();
    footer->setSpacing(7);
    m_statusDot = makeLabel(area, "FdzFooter", QStringLiteral("●"));
    m_statusLabel = makeLabel(area, "FdzFooter");
    footer->addWidget(m_statusDot);
    footer->addWidget(m_statusLabel);
    footer->addStretch(1);
    m_newsLabel = makeLabel(area, "FdzFooter", tr("Todavía no hay noticias de este modpack."));
    m_newsLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    footer->addWidget(m_newsLabel);
    layout->addLayout(footer);
    return area;
}

// ------------------------------------------------------------------ panel lateral (dentro de la ventana)

void FdzMainWindow::buildDrawer()
{
    // Velo oscuro sobre el contenido; un clic en él cierra el panel
    m_scrim = new QWidget(m_frame);
    m_scrim->setObjectName("FdzScrim");
    m_scrim->setAttribute(Qt::WA_StyledBackground);
    m_scrim->installEventFilter(this);
    m_scrim->hide();

    m_drawer = new QFrame(m_frame);
    m_drawer->setObjectName("FdzDrawer");
    m_drawer->hide();

    auto drawerLayout = new QVBoxLayout(m_drawer);
    drawerLayout->setContentsMargins(0, 0, 0, 0);
    m_drawerStack = new QStackedWidget(m_drawer);
    drawerLayout->addWidget(m_drawerStack);

    // Página 0: menú
    auto menu = new QWidget(m_drawerStack);
    auto layout = new QVBoxLayout(menu);
    layout->setContentsMargins(14, 18, 14, 14);
    layout->setSpacing(2);

    layout->addWidget(makeLabel(menu, "FdzPanelTitle", BuildConfig.LAUNCHER_DISPLAYNAME));
    layout->addSpacing(6);

    layout->addWidget(makeLabel(menu, "FdzSection", tr("MODPACK")));
    auto instanceButton = makeDrawerButton(menu, tr("Modpack seleccionado"), true);
    auto instanceMenu = new QMenu(instanceButton);
    // Los modpacks de FDZ son cerrados: en vez de Editar, Exportar y Copiar solo se ofrece ajustar la memoria
    // (ver updateInstanceMenu).
    m_editAction = instanceMenu->addAction(tr("Editar"), this, &FdzMainWindow::editSelected);
    m_memoryAction = instanceMenu->addAction(tr("Memoria…"), this, &FdzMainWindow::editSelected);
    instanceMenu->addAction(tr("Abrir carpeta"), this, &FdzMainWindow::openSelectedFolder);
    m_exportAction = instanceMenu->addAction(tr("Exportar"), this, &FdzMainWindow::exportSelected);
    m_copyAction = instanceMenu->addAction(tr("Copiar"), this, &FdzMainWindow::copySelected);
    instanceMenu->addSeparator();
    instanceMenu->addAction(tr("Borrar"), this, &FdzMainWindow::deleteSelected);
    instanceButton->setMenu(instanceMenu);
    layout->addWidget(instanceButton);

    layout->addWidget(makeLabel(menu, "FdzSection", tr("LAUNCHER")));
    auto settingsButton = makeDrawerButton(menu, tr("Ajustes"));
    connect(settingsButton, &QToolButton::clicked, this, [this] { showSettings("launcher-settings"); });
    layout->addWidget(settingsButton);

    auto accountsButton = makeDrawerButton(menu, tr("Cuentas"));
    connect(accountsButton, &QToolButton::clicked, this, [this] { showSettings("accounts"); });
    layout->addWidget(accountsButton);

    auto helpButton = makeDrawerButton(menu, tr("Ayuda"), true);
    auto helpMenu = new QMenu(helpButton);
    helpMenu->addAction(tr("Ver log del launcher"), this, [] { APPLICATION->showLogWindow(); });
    helpMenu->addAction(tr("Carpeta de logs"), this, [] { DesktopServices::openPath("logs", true); });
    if (!BuildConfig.BUG_TRACKER_URL.isEmpty()) {
        helpMenu->addAction(tr("Reportar un error"), this,
                            [] { DesktopServices::openUrl(QUrl(BuildConfig.BUG_TRACKER_URL)); });
    }
    if (APPLICATION->updaterEnabled()) {
        helpMenu->addAction(tr("Buscar actualizaciones"), this, [] { APPLICATION->triggerUpdateCheck(); });
    }
    helpMenu->addSeparator();
    helpMenu->addAction(tr("Acerca de %1").arg(BuildConfig.LAUNCHER_DISPLAYNAME), this, [this] {
        AboutDialog dialog(this);
        dialog.exec();
    });
    helpButton->setMenu(helpMenu);
    layout->addWidget(helpButton);
    layout->addStretch(1);
    m_drawerStack->addWidget(menu);

    // Página 1: ajustes embebidos (se llena al abrirlos)
    auto settings = new QWidget(m_drawerStack);
    m_settingsLayout = new QVBoxLayout(settings);
    m_settingsLayout->setContentsMargins(16, 14, 16, 14);
    m_settingsLayout->setSpacing(10);
    auto buttons = new QHBoxLayout();
    buttons->addStretch(1);
    auto cancel = new QPushButton(tr("Cancelar"), settings);
    connect(cancel, &QPushButton::clicked, this, [this] { closeDrawer(); });
    auto save = new QPushButton(tr("Guardar y cerrar"), settings);
    save->setObjectName("FdzSave");
    save->setDefault(true);
    connect(save, &QPushButton::clicked, this, [this] { closeSettings(true); });
    buttons->addWidget(cancel);
    buttons->addWidget(save);
    m_settingsLayout->addLayout(buttons);
    m_drawerStack->addWidget(settings);

    m_drawerAnim = new QPropertyAnimation(m_drawer, "geometry", this);
    m_drawerAnim->setDuration(200);
    m_drawerAnim->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_drawerAnim, &QPropertyAnimation::finished, this, [this] {
        if (!m_drawerOpen) {
            m_drawer->hide();
            m_scrim->hide();
        }
    });
}

QRect FdzMainWindow::drawerRect() const
{
    const QRect area(1, 1 + kTitleHeight, m_frame->width() - 2, m_frame->height() - 2 - kTitleHeight);
    const int width = m_settingsMode ? qMin(area.width() - 40, 920) : kDrawerWidth;
    const int x = m_drawerOpen ? area.left() : area.left() - width;
    return QRect(x, area.top(), width, area.height());
}

void FdzMainWindow::layoutOverlay()
{
    if (!m_frame || !m_drawer)
        return;
    m_scrim->setGeometry(1, 1 + kTitleHeight, m_frame->width() - 2, m_frame->height() - 2 - kTitleHeight);
    if (m_drawerAnim->state() != QAbstractAnimation::Running)
        m_drawer->setGeometry(drawerRect());

    // Los modpacks se centran: el ancho de la lista es el que ocupan sus tarjetas
    if (m_packList) {
        const int wanted = m_packList->count() * kTileWidth + 12;
        const int available = m_frame->width() - 2 - 48;
        m_packList->setFixedWidth(qMax(kTileWidth + 12, qMin(wanted, available)));
    }
}

void FdzMainWindow::animateDrawer(const QRect& end)
{
    m_drawerAnim->stop();
    m_drawerAnim->setStartValue(m_drawer->geometry());
    m_drawerAnim->setEndValue(end);
    m_drawerAnim->start();
}

void FdzMainWindow::toggleDrawer()
{
    m_drawerOpen ? closeDrawer() : openDrawer();
}

void FdzMainWindow::openDrawer()
{
    if (m_drawerOpen)
        return;
    m_drawerStack->setCurrentIndex(m_settingsMode ? 1 : 0);
    m_scrim->setGeometry(1, 1 + kTitleHeight, m_frame->width() - 2, m_frame->height() - 2 - kTitleHeight);

    // Sale por el borde izquierdo y avanza hacia la derecha
    m_drawerOpen = false;
    const QRect hidden = drawerRect();
    m_drawerOpen = true;
    m_drawer->setGeometry(hidden);
    m_scrim->show();
    m_scrim->raise();
    m_drawer->show();
    m_drawer->raise();
    animateDrawer(drawerRect());
}

void FdzMainWindow::closeDrawer()
{
    if (!m_drawerOpen)
        return;
    m_drawerOpen = false;
    const QRect end = drawerRect();  // con el ancho actual, para que no se encoja mientras sale
    closeSettings(false);            // si había ajustes abiertos, se descartan
    animateDrawer(end);
}

void FdzMainWindow::showSettings(const QString& page)
{
    auto provider = APPLICATION->globalSettingsProvider();
    if (!provider)
        return;

    // "Cuentas" solo necesita su propia página; crear todas las de Ajustes tarda de más.
    const bool accountsOnly = (page == "accounts");

    if (m_settingsContainer) {
        if (!m_settingsAccountsOnly || accountsOnly) {
            m_settingsContainer->selectPage(page);
            return;
        }
        // Estaba abierto solo Cuentas y piden Ajustes completos: se cambia el contenido
        m_settingsLayout->removeWidget(m_settingsContainer);
        m_settingsContainer->deleteLater();
        m_settingsContainer = nullptr;
    } else {
        emit APPLICATION->globalSettingsAboutToOpen();
        m_settingsLock = std::make_unique<SettingsObject::Lock>(APPLICATION->settings());
    }

    if (accountsOnly) {
        if (!m_accountsProvider) {
            m_accountsProvider = std::make_unique<GenericPageProvider>(tr("Cuentas"));
            m_accountsProvider->addPage<AccountListPage>();
        }
        provider = m_accountsProvider.get();
    }
    m_settingsAccountsOnly = accountsOnly;
    m_settingsContainer = new PageContainer(provider, page, m_drawerStack->widget(1));
    m_settingsLayout->insertWidget(0, m_settingsContainer, 1);
    m_settingsMode = true;
    m_drawerStack->setCurrentIndex(1);

    if (m_drawerOpen) {
        animateDrawer(drawerRect());  // el panel se ensancha hacia la derecha
    } else {
        openDrawer();
    }
}

bool FdzMainWindow::closeSettings(bool save)
{
    if (!m_settingsContainer)
        return true;
    if (save && !m_settingsContainer->prepareToClose())
        return false;

    m_settingsLayout->removeWidget(m_settingsContainer);
    m_settingsContainer->deleteLater();
    m_settingsContainer = nullptr;
    if (save)
        emit APPLICATION->globalSettingsApplied();
    m_settingsLock.reset();

    if (save) {
        // Guardado: el panel completo sale por la izquierda
        m_drawerOpen = false;
        const QRect end = drawerRect();
        m_settingsMode = false;
        animateDrawer(end);
    } else {
        m_settingsMode = false;
        if (m_drawerOpen) {
            m_drawerStack->setCurrentIndex(0);
            animateDrawer(drawerRect());
        }
    }
    return true;
}

// ------------------------------------------------------------------ datos

void FdzMainWindow::reloadInstances()
{
    auto instances = APPLICATION->instances();
    QSignalBlocker blocker(m_packList);
    m_packList->clear();
    QListWidgetItem* toSelect = nullptr;
    for (int row = 0; row < instances->rowCount(); ++row) {
        const QString id = instances->data(instances->index(row), InstanceList::InstanceIDRole).toString();
        auto instance = instances->getInstanceById(id);
        if (!instance)
            continue;
        auto item = new QListWidgetItem(APPLICATION->icons()->getIcon(instance->iconKey()), instance->name(), m_packList);
        item->setData(Qt::UserRole, id);
        item->setToolTip(instance->name());
        item->setTextAlignment(Qt::AlignHCenter | Qt::AlignTop);
        if (id == m_selectedId)
            toSelect = item;
    }
    if (!toSelect && m_packList->count() > 0)
        toSelect = m_packList->item(0);
    if (toSelect) {
        m_packList->setCurrentItem(toSelect);
        m_selectedId = toSelect->data(Qt::UserRole).toString();
    } else {
        m_selectedId.clear();
    }
    blocker.unblock();
    m_packList->setVisible(m_packList->count() > 0);
    m_emptyHint->setVisible(m_packList->count() == 0);
    layoutOverlay();
    selectInstance(m_selectedId);
}

void FdzMainWindow::selectInstance(const QString& id)
{
    m_selectedId = id;
    if (!id.isEmpty())
        APPLICATION->settings()->set("SelectedInstance", id);

    if (auto instance = selectedInstance()) {
        connect(instance, &BaseInstance::runningStatusChanged, this, &FdzMainWindow::refreshPackCard, Qt::UniqueConnection);
    }
    refreshPackCard();
    refreshPlayTime();
    refreshServerStatus();
}

BaseInstance* FdzMainWindow::selectedInstance() const
{
    if (m_selectedId.isEmpty())
        return nullptr;
    return APPLICATION->instances()->getInstanceById(m_selectedId);
}

void FdzMainWindow::updateInstanceMenu()
{
    if (!m_editAction)
        return;  // el menú todavía no se armó
    auto instance = selectedInstance();
    const bool closed = instance && instance->isFdzPack();
    m_editAction->setVisible(!closed);
    m_exportAction->setVisible(!closed);
    m_copyAction->setVisible(!closed);
    m_memoryAction->setVisible(closed);
}

void FdzMainWindow::refreshPackCard()
{
    updateInstanceMenu();
    auto instance = selectedInstance();
    m_packIcon->setVisible(instance != nullptr);
    if (!instance) {
        m_packIcon->clear();
        m_packName->setText(tr("No hay modpacks instalados"));
        m_packInfo->setText(tr("Todavía no hay nada que jugar."));
        m_playButton->setEnabled(false);
        m_playButton->setText(tr("JUGAR"));
        return;
    }
    m_packIcon->setPixmap(APPLICATION->icons()->getIcon(instance->iconKey()).pixmap(96, 96));
    m_packName->setText(instance->name());
    m_packInfo->setText(instance->getStatusbarDescription());
    const bool running = instance->isRunning();
    m_playButton->setEnabled(!running);
    m_playButton->setText(running ? tr("JUGANDO…") : tr("JUGAR"));
}

void FdzMainWindow::refreshProfile()
{
    auto account = APPLICATION->accounts()->defaultAccount();
    if (!account) {
        m_profileButton->setIcon(QIcon());
        m_profileButton->setText(tr("Iniciar sesión"));
        return;
    }
    const QPixmap face = account->getFace(32, 32);
    m_profileButton->setIcon(face.isNull() ? QIcon() : QIcon(face));
    const QString name = account->profileName().isEmpty() ? account->accountDisplayString() : account->profileName();
    m_profileButton->setText(name);
}

void FdzMainWindow::refreshPlayTime()
{
    auto instance = selectedInstance();
    if (!instance) {
        m_playTimeLabel->clear();
        return;
    }
    const bool noDays = APPLICATION->settings()->get("ShowGameTimeWithoutDays").toBool();
    const QString played = Time::prettifyDuration(instance->totalTimePlayed(), noDays);
    m_playTimeLabel->setText(tr("Tiempo de juego: %1").arg(played));
}

void FdzMainWindow::setServerState(const QString& text, const QColor& dot)
{
    m_statusLabel->setText(text);
    m_statusDot->setStyleSheet(QStringLiteral("color: %1;").arg(dot.name()));
}

void FdzMainWindow::refreshServerStatus()
{
    auto instance = selectedInstance();
    const QString address = instance ? instance->settings()->get("JoinServerOnLaunchAddress").toString() : QString();
    const bool joins = instance && instance->settings()->get("JoinServerOnLaunch").toBool();
    if (!instance || !joins || address.trimmed().isEmpty()) {
        setServerState(tr("Este modpack no tiene servidor configurado."), Fdz::kMuted);
        return;
    }

    QString host;
    int port = 25565;
    splitAddress(address, host, port);
    setServerState(tr("%1 · comprobando…").arg(address), Fdz::kMuted);

    const int serial = ++m_pingSerial;
    auto task = new ServerPingTask(host, port);
    connect(task, &Task::finished, task, &QObject::deleteLater);
    connect(task, &Task::succeeded, this, [this, task, serial, address] {
        if (serial != m_pingSerial)
            return;
        setServerState(tr("%1 · en línea · %2 jugadores").arg(address).arg(task->m_outputOnlinePlayers), Fdz::kGood);
    });
    connect(task, &Task::failed, this, [this, serial, address](QString) {
        if (serial != m_pingSerial)
            return;
        setServerState(tr("%1 · fuera de línea").arg(address), Fdz::kBad);
    });
    task->start();
}

// ------------------------------------------------------------------ acciones

void FdzMainWindow::playSelected()
{
    auto instance = selectedInstance();
    if (instance && !instance->isRunning()) {
        APPLICATION->launch(instance);
    }
}

void FdzMainWindow::showAccountsMenu()
{
    QMenu menu(this);
    auto accounts = APPLICATION->accounts();
    auto current = accounts->defaultAccount();
    for (int i = 0; i < accounts->count(); ++i) {
        auto account = accounts->at(i);
        const QString name = account->profileName().isEmpty() ? account->accountDisplayString() : account->profileName();
        auto action = menu.addAction(QIcon(account->getFace(24, 24)), name);
        action->setCheckable(true);
        action->setChecked(account == current);
        connect(action, &QAction::triggered, this, [account] { APPLICATION->accounts()->setDefaultAccount(account); });
    }
    if (accounts->count() > 0)
        menu.addSeparator();
    menu.addAction(tr("Administrar cuentas…"), this, [this] { showSettings("accounts"); });
    menu.exec(m_profileButton->mapToGlobal(QPoint(0, m_profileButton->height())));
    unsetCursor();  // por si el menú se cerró con el cursor de redimensionar puesto
}

void FdzMainWindow::editSelected()
{
    auto instance = selectedInstance();
    if (!instance)
        return;
    if (instance->isFdzPack()) {
        FdzMemoryDialog::edit(instance, this);
        return;
    }
    if (instance->canEdit()) {
        APPLICATION->showInstanceWindow(instance);
    } else {
        CustomMessageBox::selectable(this, tr("No se puede editar"),
                                     tr("Este modpack no se puede editar. Puede estar dañado o ser muy antiguo. Revisa el log para más detalles."),
                                     QMessageBox::Critical)
            ->show();
    }
}

void FdzMainWindow::openSelectedFolder()
{
    if (auto instance = selectedInstance())
        DesktopServices::openPath(QFileInfo(instance->instanceRoot()));
}

void FdzMainWindow::exportSelected()
{
    if (auto instance = selectedInstance(); instance && !instance->isFdzPack()) {
        ExportInstanceDialog dialog(instance, this);
        dialog.exec();
    }
}

void FdzMainWindow::copySelected()
{
    auto instance = selectedInstance();
    if (!instance || instance->isFdzPack())
        return;
    CopyInstanceDialog dialog(instance, this);
    if (!dialog.exec())
        return;

    auto copyTask = new InstanceCopyTask(instance, dialog.getChosenOptions());
    copyTask->setName(dialog.instName());
    copyTask->setGroup(dialog.instGroup());
    copyTask->setIcon(dialog.iconKey());
    unique_qobject_ptr<Task> task(APPLICATION->instances()->wrapInstanceTask(copyTask));
    connect(task.get(), &Task::failed,
            [this](QString reason) { CustomMessageBox::selectable(this, tr("Error"), reason, QMessageBox::Critical)->show(); });
    ProgressDialog progress(this);
    progress.setSkipButton(true, tr("Cancelar"));
    progress.execWithTask(task.get());
}

void FdzMainWindow::deleteSelected()
{
    auto instance = selectedInstance();
    if (!instance)
        return;
    if (instance->isRunning()) {
        CustomMessageBox::selectable(this, tr("El modpack está en uso"),
                                     tr("El juego de este modpack está abierto. Ciérralo antes de borrar el modpack."),
                                     QMessageBox::Warning, QMessageBox::Ok)
            ->exec();
        return;
    }
    const auto id = instance->id();
    auto response = CustomMessageBox::selectable(this, tr("Confirmar borrado"),
                                                 tr("Vas a borrar \"%1\".\n"
                                                    "Se borrará el modpack completo, incluidos sus mundos.\n\n"
                                                    "¿Seguro?")
                                                     .arg(instance->name()),
                                                 QMessageBox::Warning, QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
                        ->exec();
    if (response != QMessageBox::Yes)
        return;
    if (!checkLinkedInstances(id, this, tr("Borrando")))
        return;
    if (!APPLICATION->instances()->trashInstance(id)) {
        APPLICATION->instances()->deleteInstance(id);
    }
    APPLICATION->settings()->set("SelectedInstance", QString());
    m_selectedId.clear();
}

void FdzMainWindow::showClassicWindow()
{
    if (!m_classic)
        return;
    m_classic->setWindowState(m_classic->windowState() & ~Qt::WindowMinimized);
    m_classic->show();
    m_classic->raise();
    m_classic->activateWindow();
}

// ------------------------------------------------------------------ ventana sin bordes

Qt::Edges FdzMainWindow::edgesAt(const QPoint& pos) const
{
    Qt::Edges edges;
    if (isMaximized() || isFullScreen())
        return edges;
    if (pos.x() <= kResizeMargin)
        edges |= Qt::LeftEdge;
    if (pos.x() >= width() - kResizeMargin)
        edges |= Qt::RightEdge;
    if (pos.y() <= kResizeMargin)
        edges |= Qt::TopEdge;
    if (pos.y() >= height() - kResizeMargin)
        edges |= Qt::BottomEdge;
    return edges;
}

void FdzMainWindow::mousePressEvent(QMouseEvent* event)
{
    const Qt::Edges edges = edgesAt(event->position().toPoint());
    if (event->button() == Qt::LeftButton && edges && windowHandle()) {
        windowHandle()->startSystemResize(edges);
        return;
    }
    QWidget::mousePressEvent(event);
}

void FdzMainWindow::mouseMoveEvent(QMouseEvent* event)
{
    const Qt::Edges edges = edgesAt(event->position().toPoint());
    if ((edges & Qt::LeftEdge && edges & Qt::TopEdge) || (edges & Qt::RightEdge && edges & Qt::BottomEdge)) {
        setCursor(Qt::SizeFDiagCursor);
    } else if ((edges & Qt::RightEdge && edges & Qt::TopEdge) || (edges & Qt::LeftEdge && edges & Qt::BottomEdge)) {
        setCursor(Qt::SizeBDiagCursor);
    } else if (edges & (Qt::LeftEdge | Qt::RightEdge)) {
        setCursor(Qt::SizeHorCursor);
    } else if (edges & (Qt::TopEdge | Qt::BottomEdge)) {
        setCursor(Qt::SizeVerCursor);
    } else {
        unsetCursor();
    }
    QWidget::mouseMoveEvent(event);
}

void FdzMainWindow::leaveEvent(QEvent* event)
{
    // Al salir de la ventana no debe quedar puesto el cursor de redimensionar
    unsetCursor();
    QWidget::leaveEvent(event);
}

bool FdzMainWindow::eventFilter(QObject* watched, QEvent* event)
{
    // Al pasar del borde al marco, volver al cursor normal (la ventana solo recibe movimientos sobre el borde)
    if (watched == m_frame && event->type() == QEvent::Enter) {
        unsetCursor();
    }
    // Arrastrar la ventana desde la franja morada; doble clic maximiza
    if (watched == m_titleBar) {
        if (event->type() == QEvent::MouseButtonPress) {
            auto mouse = static_cast<QMouseEvent*>(event);
            if (mouse->button() == Qt::LeftButton && windowHandle()) {
                windowHandle()->startSystemMove();
                return true;
            }
        } else if (event->type() == QEvent::MouseButtonDblClick) {
            isMaximized() ? showNormal() : showMaximized();
            return true;
        }
    }
    // El marco cambió de tamaño: reacomodar el panel lateral y centrar los modpacks
    if (watched == m_frame && event->type() == QEvent::Resize) {
        layoutOverlay();
    }
    // Un clic en el velo oscuro cierra el panel
    if (watched == m_scrim && event->type() == QEvent::MouseButtonPress) {
        closeDrawer();
        return true;
    }
    // La rueda del ratón sobre la fila de modpacks la desplaza de lado a lado
    if (m_packList && watched == m_packList->viewport() && event->type() == QEvent::Wheel) {
        auto wheel = static_cast<QWheelEvent*>(event);
        auto bar = m_packList->horizontalScrollBar();
        const int delta = wheel->angleDelta().y() != 0 ? wheel->angleDelta().y() : wheel->angleDelta().x();
        bar->setValue(bar->value() - delta);
        return true;
    }
    // Cerrar la ventana clásica solo la oculta mientras esta ventana esté abierta
    if (watched == m_classic && event->type() == QEvent::Close && !m_closingForReal) {
        event->ignore();
        m_classic->hide();
        return true;
    }
    return QWidget::eventFilter(watched, event);
}

void FdzMainWindow::changeEvent(QEvent* event)
{
    if (event->type() == QEvent::WindowStateChange && m_frame) {
        const bool maximized = isMaximized();
        m_maxButton->setIcon(glyphIcon(maximized ? Glyph::Restore : Glyph::Maximize, Fdz::kText));
        m_maxButton->setToolTip(maximized ? tr("Restaurar") : tr("Maximizar"));
        layout()->setContentsMargins(maximized ? QMargins() : QMargins(kResizeMargin, kResizeMargin, kResizeMargin, kResizeMargin));
        // Maximizada: sin esquinas redondeadas ni borde
        setStyleSheet(buildStyle(maximized));
        m_frame->setProperty("maximized", maximized);
        m_frame->style()->unpolish(m_frame);
        m_frame->style()->polish(m_frame);
        update();
    }
    QWidget::changeEvent(event);
}

void FdzMainWindow::paintEvent(QPaintEvent*)
{
    // Sombra suave alrededor del marco. Cada anillo tiene al menos alfa 1: así toda la
    // zona transparente recibe el ratón (y se puede redimensionar desde el borde).
    if (isMaximized() || isFullScreen())
        return;
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setBrush(Qt::NoBrush);
    for (int i = 0; i < kResizeMargin; ++i) {
        const int alpha = qMax(1, (i + 1) * (i + 1) / 2);
        p.setPen(QPen(QColor(0, 0, 0, qMin(alpha, 70)), 1));
        const QRectF ring = QRectF(rect()).adjusted(i + 0.5, i + 0.5, -i - 0.5, -i - 0.5);
        const qreal r = kCornerRadius + (kResizeMargin - i);
        p.drawRoundedRect(ring, r, r);
    }
}

void FdzMainWindow::closeEvent(QCloseEvent* event)
{
    // Cerrar esta ventana cierra también la clásica oculta, para que la aplicación termine
    m_closingForReal = true;
    closeSettings(false);  // descarta ajustes sin guardar y libera el bloqueo de la configuración
    if (m_classic) {
        m_classic->removeEventFilter(this);
        if (!m_classic->isVisible())
            m_classic->close();
    }
    event->accept();
}
