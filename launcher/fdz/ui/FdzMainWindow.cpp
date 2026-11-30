// SPDX-License-Identifier: GPL-3.0-only
/*
 *  FDZ Launcher - ventana principal para jugadores
 */

#include "FdzMainWindow.h"

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QDateTime>
#include <QDir>
#include <QSet>
#include <QFrame>
#include <QGraphicsDropShadowEffect>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QInputDialog>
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
#include "FdzNewsDialog.h"
#include "FdzPalette.h"
#include "FileSystem.h"
#include "InstanceCopyTask.h"
#include "InstanceDirUpdate.h"
#include "InstanceList.h"
#include "MMCTime.h"
#include "QObjectPtr.h"
#include "fdz/modpacks/FdzInstanceCreationTask.h"
#include "fdz/modpacks/FdzPackFormat.h"
#include "fdz/modpacks/FdzPackState.h"
#include "icons/IconList.h"
#include "minecraft/MinecraftInstance.h"
#include "minecraft/PackProfile.h"
#include "minecraft/auth/AccountList.h"
#include "net/Download.h"
#include "net/NetJob.h"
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
constexpr int kIndexIntervalMs = 10 * 60 * 1000;
constexpr int kCardTextWidth = 520;  // ancho del texto de la ficha (la ventana mide al menos 820)

// Los packs del repo que todavía no están instalados llevan este prefijo en su clave de la lista
// (las claves de instancias son nombres de carpeta, que en Windows no pueden tener ":").
const QString kRemotePrefix = QStringLiteral("fdz:");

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
QLabel#FdzPackDescription { color: @text@; font-size: 14px; }
QLabel#FdzPackNotes { color: @muted@; font-size: 12px; }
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

QString loaderDisplayName(const QString& type)
{
    if (type == "neoforge")
        return "NeoForge";
    if (type == "forge")
        return "Forge";
    if (type == "fabric")
        return "Fabric";
    if (type == "quilt")
        return "Quilt";
    return type;
}

// "Minecraft 1.21.1 · NeoForge 21.1.266", según los componentes de la instancia
QString installedVersionsLine(BaseInstance* instance)
{
    // Un modpack de FDZ guarda sus versiones en el estado de la instalación; así se muestran al instante,
    // sin esperar a que el launcher termine de cargar los componentes de la instancia recién creada.
    FdzPack::InstalledState state;
    FdzPack::PackMeta meta;
    QString ignored;
    if (instance->isFdzPack() && FdzPack::InstalledState::load(FS::PathCombine(instance->instanceRoot(), "fdz-estado.json"), state) &&
        FdzPack::parsePackMeta(state.metaText.toUtf8(), meta, ignored)) {
        return QStringLiteral("Minecraft %1 · %2 %3").arg(meta.minecraft, loaderDisplayName(meta.loaderType), meta.loaderVersion);
    }

    auto* minecraft = dynamic_cast<MinecraftInstance*>(instance);
    if (!minecraft)
        return QString();
    auto* components = minecraft->getPackProfile();
    QStringList parts;
    const QString game = components->getComponentVersion("net.minecraft");
    if (!game.isEmpty())
        parts << QStringLiteral("Minecraft %1").arg(game);
    for (const QString& type : { "neoforge", "forge", "fabric", "quilt" }) {
        const QString version = components->getComponentVersion(FdzPack::loaderComponentUid(type));
        if (!version.isEmpty()) {
            parts << QStringLiteral("%1 %2").arg(loaderDisplayName(type), version);
            break;
        }
    }
    return parts.join(" · ");
}

// Dirección del servidor del modpack instalado (de su fdz.json guardado); vacía si no tiene
QString installedServerAddress(BaseInstance* instance)
{
    FdzPack::InstalledState state;
    if (!FdzPack::InstalledState::load(FS::PathCombine(instance->instanceRoot(), "fdz-estado.json"), state))
        return QString();
    FdzPack::PackMeta meta;
    QString ignored;
    if (!FdzPack::parsePackMeta(state.metaText.toUtf8(), meta, ignored))
        return QString();
    return meta.server.address;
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

    // Packs ocultos que el jugador ya desbloqueó con un código (se guardan para no pedirlo otra vez)
    APPLICATION->settings()->getOrRegisterSetting("FdzUnlockedPacks", QString());
    for (const QString& id : APPLICATION->settings()->get("FdzUnlockedPacks").toString().split(',', Qt::SkipEmptyParts)) {
        if (FdzPackIndex::isValidId(id))
            m_unlocked.insert(id);
    }

    m_selectedId = APPLICATION->settings()->get("SelectedInstance").toString();
    reloadInstances();
    refreshProfile();

    // Lista de modpacks del repo: al abrir y cada 10 minutos. Sin conexión se usa la última copia.
    m_indexTimer = new QTimer(this);
    m_indexTimer->setInterval(kIndexIntervalMs);
    connect(m_indexTimer, &QTimer::timeout, this, &FdzMainWindow::refreshIndex);
    m_indexTimer->start();
    refreshIndex();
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
    layout->addSpacing(10);

    // Ficha del pack: descripción corta y novedades de la última versión (solo si el pack las trae)
    m_packDescription = makeLabel(hero, "FdzPackDescription");
    m_packDescription->setAlignment(Qt::AlignCenter);
    m_packDescription->setWordWrap(true);
    m_packDescription->setFixedWidth(kCardTextWidth);  // ancho fijo: con otro ajuste el texto se corta en una sola línea
    layout->addWidget(m_packDescription, 0, Qt::AlignHCenter);
    layout->addSpacing(6);

    m_packNotes = makeLabel(hero, "FdzPackNotes");
    m_packNotes->setAlignment(Qt::AlignCenter);
    m_packNotes->setWordWrap(true);
    m_packNotes->setFixedWidth(kCardTextWidth);
    layout->addWidget(m_packNotes, 0, Qt::AlignHCenter);
    layout->addSpacing(20);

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
    m_newsLabel->setTextFormat(Qt::RichText);
    m_newsLabel->setCursor(Qt::ArrowCursor);
    QPalette newsPalette = m_newsLabel->palette();
    newsPalette.setColor(QPalette::Link, Fdz::kAccentSoft);
    m_newsLabel->setPalette(newsPalette);
    connect(m_newsLabel, &QLabel::linkActivated, this, [this](const QString&) {
        const QList<FdzPack::NewsItem> news = m_news.value(selectedPackId());
        if (!news.isEmpty()) {
            FdzNewsDialog dialog(selectedPackName(), news, this);
            dialog.exec();
        }
    });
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
    m_instanceButton = instanceButton;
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

    auto codeButton = makeDrawerButton(menu, tr("Código de acceso…"));
    connect(codeButton, &QPushButton::clicked, this, [this] {
        closeDrawer();
        unlockWithCode();
    });
    layout->addWidget(codeButton);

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
    QSet<QString> installedPacks;  // ids de los modpacks del repo que ya están instalados
    for (int row = 0; row < instances->rowCount(); ++row) {
        const QString id = instances->data(instances->index(row), InstanceList::InstanceIDRole).toString();
        auto instance = instances->getInstanceById(id);
        if (!instance)
            continue;
        const FdzPackEntry* remote = remoteEntryFor(instance);
        if (instance->isFdzPack())
            installedPacks.insert(instance->getManagedPackID());
        auto item = new QListWidgetItem(QIcon(packPixmap(remote, instance)), instance->name(), m_packList);
        item->setData(Qt::UserRole, id);
        item->setToolTip(instance->name());
        item->setTextAlignment(Qt::AlignHCenter | Qt::AlignTop);
        if (id == m_selectedId)
            toSelect = item;
    }
    // Modpacks del repo que todavía no están instalados: se instalan al pulsar Jugar.
    if (m_indexLoaded) {
        for (const FdzPackEntry* entry : visibleRemoteEntries()) {
            if (installedPacks.contains(entry->id))
                continue;
            const QString key = kRemotePrefix + entry->id;
            auto item = new QListWidgetItem(QIcon(packPixmap(entry, nullptr)), entry->name, m_packList);
            item->setData(Qt::UserRole, key);
            item->setToolTip(tr("%1 (se instala al jugar)").arg(entry->name));
            item->setTextAlignment(Qt::AlignHCenter | Qt::AlignTop);
            if (key == m_selectedId)
                toSelect = item;
        }
    }
    m_emptyHint->setText(m_indexFailed ? tr("No se pudo consultar los modpacks. Revisa tu conexión.")
                         : m_indexLoaded ? tr("Todavía no hay modpacks disponibles.")
                                         : tr("Consultando los modpacks…"));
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
    if (!id.isEmpty() && !id.startsWith(kRemotePrefix))
        APPLICATION->settings()->set("SelectedInstance", id);

    if (auto instance = selectedInstance()) {
        connect(instance, &BaseInstance::runningStatusChanged, this, &FdzMainWindow::refreshPackCard, Qt::UniqueConnection);
    }
    refreshPackCard();
    refreshPlayTime();
    refreshServerStatus();
    refreshNews();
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
    m_instanceButton->setEnabled(instance != nullptr);  // un modpack por instalar todavía no tiene nada que editar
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
    const FdzPackEntry* remote = instance ? remoteEntryFor(instance) : selectedRemote();

    m_packIcon->setVisible(instance != nullptr || remote != nullptr);
    m_packDescription->clear();
    m_packNotes->clear();
    if (!instance && !remote) {
        m_packIcon->clear();
        m_packName->setText(m_indexLoaded ? tr("No hay modpacks disponibles") : tr("No hay modpacks instalados"));
        m_packInfo->setText(m_indexFailed ? tr("No se pudo consultar los modpacks. Revisa tu conexión.") : tr("Todavía no hay nada que jugar."));
        m_playButton->setEnabled(false);
        m_playButton->setText(tr("JUGAR"));
        m_packDescription->setVisible(false);
        m_packNotes->setVisible(false);
        return;
    }

    m_packIcon->setPixmap(packPixmap(remote, instance));
    QString info;
    if (instance) {
        m_packName->setText(instance->name());
        if (instance->isFdzPack()) {
            QStringList parts;
            if (!instance->getManagedPackVersionName().isEmpty())
                parts << tr("Modpack %1").arg(instance->getManagedPackVersionName());
            const QString versions = installedVersionsLine(instance);
            if (!versions.isEmpty())
                parts << versions;
            info = parts.join(" · ");
            // El modpack se actualiza solo al jugar; aquí solo se avisa de que hay algo nuevo.
            if (remote && remote->version != instance->getManagedPackVersionName())
                info += "\n" + tr("Hay una actualización (%1): se instala al jugar.").arg(remote->version);
        } else {
            info = instance->getStatusbarDescription();
        }
    } else {
        m_packName->setText(remote->name);
        info = tr("Modpack %1 · Minecraft %2 · %3 %4")
                   .arg(remote->version, remote->minecraft, loaderDisplayName(remote->loaderType), remote->loaderVersion) +
               "\n" + tr("Todavía no está instalado: se descarga al jugar.");
    }
    m_packInfo->setText(info);

    if (remote) {
        m_packDescription->setText(remote->description);
        if (!remote->notes.isEmpty())
            m_packNotes->setText(tr("Novedades de la versión %1: %2").arg(remote->version, remote->notes));
    }
    // Los textos largos se parten en varias líneas: hay que darles la altura que ocupan con el ancho fijo
    // (el layout, con el texto centrado, no la calcula solo y deja pasar solo la primera línea).
    for (QLabel* label : { m_packDescription, m_packNotes }) {
        label->setVisible(!label->text().isEmpty());
        label->setFixedHeight(label->text().isEmpty() ? 0 : label->heightForWidth(kCardTextWidth));
    }

    const bool running = instance && instance->isRunning();
    m_playButton->setEnabled(!running && !m_installing);
    m_playButton->setText(running ? tr("JUGANDO…") : m_installing ? tr("INSTALANDO…") : tr("JUGAR"));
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
    QString address;
    bool joins = false;
    if (instance && instance->isFdzPack()) {
        // El servidor de un modpack de FDZ viene en su fdz.json
        address = installedServerAddress(instance);
        joins = !address.isEmpty();
    } else if (instance) {
        address = instance->settings()->get("JoinServerOnLaunchAddress").toString();
        joins = instance->settings()->get("JoinServerOnLaunch").toBool();
    }
    if (!instance && selectedRemote()) {
        setServerState(tr("El estado del servidor aparece cuando el modpack está instalado."), Fdz::kMuted);
        return;
    }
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
    if (instance) {
        if (!instance->isRunning())
            APPLICATION->launch(instance);  // un modpack de FDZ se actualiza solo antes de arrancar (FdzPackSyncStep)
        return;
    }
    if (const FdzPackEntry* remote = selectedRemote())
        installAndPlay(*remote);
}

void FdzMainWindow::installAndPlay(const FdzPackEntry& entry)
{
    if (m_installing)
        return;
    m_installing = true;
    refreshPackCard();

    const QString id = entry.id;
    const QUrl folder = FdzPackIndex::packUrl(QUrl(BuildConfig.FDZ_PACKS_URL), id);
    unique_qobject_ptr<Task> task(APPLICATION->instances()->wrapInstanceTask(new FdzInstanceCreationTask(id, folder)));
    QString failure;
    connect(task.get(), &Task::failed, this, [&failure](QString reason) { failure = reason; });
    ProgressDialog progress(this);
    progress.setSkipButton(true, tr("Cancelar"));
    progress.execWithTask(task.get());
    m_installing = false;

    if (!task->wasSuccessful()) {
        refreshPackCard();
        if (!failure.isEmpty())
            CustomMessageBox::selectable(this, tr("No se pudo instalar el modpack"), failure, QMessageBox::Critical)->show();
        return;
    }

    // Instalado: se elige y se juega.
    auto instances = APPLICATION->instances();
    for (int row = 0; row < instances->rowCount(); ++row) {
        const QString instanceId = instances->data(instances->index(row), InstanceList::InstanceIDRole).toString();
        auto instance = instances->getInstanceById(instanceId);
        if (instance && instance->isFdzPack() && instance->getManagedPackID() == id) {
            m_selectedId = instanceId;
            reloadInstances();
            APPLICATION->launch(instance);
            return;
        }
    }
    reloadInstances();
}

// ------------------------------------------------------------------ modpacks del repo

void FdzMainWindow::refreshIndex()
{
    if (m_indexTask)
        return;
    auto* task = new FdzPackIndexTask;
    m_indexTask = task;
    connect(task, &Task::succeeded, this, [this, task] {
        m_index = task->index();
        m_indexLoaded = true;
        m_indexFromCache = task->fromCache();
        m_indexFailed = false;
        loadHiddenEntries();
        for (const FdzPackEntry* entry : visibleRemoteEntries())
            loadPackIcon(*entry);
        reloadInstances();
    });
    connect(task, &Task::failed, this, [this] {
        m_indexFailed = true;
        if (!m_indexLoaded)
            reloadInstances();
    });
    connect(task, &Task::finished, task, &QObject::deleteLater);
    task->start();
}

void FdzMainWindow::loadPackIcon(const FdzPackEntry& entry)
{
    if (entry.icon.isEmpty())
        return;
    const QUrl url = FdzPack::fileUrl(FdzPackIndex::packUrl(QUrl(BuildConfig.FDZ_PACKS_URL), entry.id), entry.icon);
    if (url.isEmpty())
        return;

    // El ícono se guarda en la caché del launcher: se ve al instante y también sin conexión.
    auto cacheEntry = APPLICATION->metacache()->resolveEntry("general", "fdz/icons/" + entry.id + ".png");
    cacheEntry->setStale(true);
    const QString path = cacheEntry->getFullPath();
    const QString id = entry.id;
    const QPixmap cached(path);
    if (!cached.isNull())
        m_packIcons.insert(id, cached.scaled(96, 96, Qt::KeepAspectRatio, Qt::SmoothTransformation));

    auto job = makeShared<NetJob>(tr("Ícono de %1").arg(entry.name), APPLICATION->network());
    job->addNetAction(Net::Download::makeCached(url, cacheEntry));
    connect(job.get(), &NetJob::succeeded, this, [this, path, id] {
        const QPixmap pixmap(path);
        if (pixmap.isNull())
            return;
        m_packIcons.insert(id, pixmap.scaled(96, 96, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        applyPackIcons();
    });
    connect(job.get(), &NetJob::finished, this, [this, raw = job.get()] {
        m_iconJobs.removeIf([raw](const NetJob::Ptr& other) { return other.get() == raw; });
    });
    m_iconJobs.append(job);
    job->start();
}

void FdzMainWindow::applyPackIcons()
{
    for (int i = 0; i < m_packList->count(); ++i) {
        auto item = m_packList->item(i);
        const QString key = item->data(Qt::UserRole).toString();
        QString packId;
        if (key.startsWith(kRemotePrefix)) {
            packId = key.mid(kRemotePrefix.size());
        } else if (auto instance = APPLICATION->instances()->getInstanceById(key); instance && instance->isFdzPack()) {
            packId = instance->getManagedPackID();
        }
        if (!packId.isEmpty() && m_packIcons.contains(packId))
            item->setIcon(QIcon(m_packIcons.value(packId)));
    }
    refreshPackCard();
}

QString FdzMainWindow::selectedPackId() const
{
    if (auto instance = selectedInstance())
        return instance->isFdzPack() ? instance->getManagedPackID() : QString();
    if (const FdzPackEntry* remote = selectedRemote())
        return remote->id;
    return QString();
}

QString FdzMainWindow::selectedPackName() const
{
    if (auto instance = selectedInstance())
        return instance->name();
    if (const FdzPackEntry* remote = selectedRemote())
        return remote->name;
    return QString();
}

void FdzMainWindow::refreshNews()
{
    const QString id = selectedPackId();
    if (id.isEmpty()) {
        m_newsLabel->setText(tr("Este modpack no tiene noticias."));
        return;
    }
    updateNewsLabel();

    // Se consultan al elegir el pack, y no más de una vez cada 5 minutos por pack.
    constexpr qint64 kNewsRefreshMs = 5 * 60 * 1000;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (m_newsFetchedAt.contains(id) && now - m_newsFetchedAt.value(id) < kNewsRefreshMs)
        return;
    if (m_newsTask && m_newsTaskPack == id)
        return;
    if (m_newsTask)
        m_newsTask->abort();

    auto* task = new FdzNewsTask(id, FdzPackIndex::packUrl(QUrl(BuildConfig.FDZ_PACKS_URL), id));
    m_newsTask = task;
    m_newsTaskPack = id;
    connect(task, &Task::succeeded, this, [this, task, id] {
        m_news.insert(id, task->news());
        m_newsFetchedAt.insert(id, QDateTime::currentMSecsSinceEpoch());
        if (selectedPackId() == id)
            updateNewsLabel();
    });
    connect(task, &Task::failed, this, [this, id] {
        // Sin noticias (el pack no tiene news.json) o sin conexión y sin copia: se queda el mensaje de "no hay".
        m_news.insert(id, QList<FdzPack::NewsItem>());
        m_newsFetchedAt.insert(id, QDateTime::currentMSecsSinceEpoch());
        if (selectedPackId() == id)
            updateNewsLabel();
    });
    connect(task, &Task::finished, task, &QObject::deleteLater);
    task->start();
}

void FdzMainWindow::updateNewsLabel()
{
    const QString id = selectedPackId();
    const QList<FdzPack::NewsItem> news = m_news.value(id);
    if (news.isEmpty()) {
        m_newsLabel->setText(m_newsFetchedAt.contains(id) ? tr("Todavía no hay noticias de este modpack.") : tr("Buscando noticias…"));
        m_newsLabel->setCursor(Qt::ArrowCursor);
        return;
    }
    const FdzPack::NewsItem& latest = news.first();
    m_newsLabel->setText(tr("Novedades: <a href=\"noticias\">%1</a> · %2")
                             .arg(latest.title.toHtmlEscaped().replace(' ', "&nbsp;"), latest.date.toHtmlEscaped()));
    m_newsLabel->setCursor(Qt::PointingHandCursor);
}

const FdzPackEntry* FdzMainWindow::selectedRemote() const
{
    if (!m_selectedId.startsWith(kRemotePrefix))
        return nullptr;
    return entryById(m_selectedId.mid(kRemotePrefix.size()));
}

const FdzPackEntry* FdzMainWindow::remoteEntryFor(BaseInstance* instance) const
{
    if (!instance || !instance->isFdzPack())
        return nullptr;
    return entryById(instance->getManagedPackID());
}

const FdzPackEntry* FdzMainWindow::entryById(const QString& id) const
{
    // Un pack oculto solo tiene datos (nombre, versiones...) si se desbloqueó o ya está instalado.
    if (auto it = m_hiddenEntries.constFind(id); it != m_hiddenEntries.constEnd())
        return &it.value();
    const FdzPackEntry* entry = m_index.find(id);
    return entry && !entry->hidden ? entry : nullptr;
}

QList<const FdzPackEntry*> FdzMainWindow::visibleRemoteEntries() const
{
    QList<const FdzPackEntry*> visible;
    for (const FdzPackEntry& entry : m_index.packs) {
        if (!entry.hidden) {
            visible.append(&entry);
        } else if (m_admin || m_unlocked.contains(entry.id)) {
            // los ocultos solo en modo administrador o con su código, y cuando ya se conocen sus datos
            if (auto it = m_hiddenEntries.constFind(entry.id); it != m_hiddenEntries.constEnd())
                visible.append(&it.value());
        }
    }
    return visible;
}

// Packs ocultos: la entrada del índice solo trae el id y el hash del código; sus datos están en su fdz.json.
// Se piden los de los packs que el jugador desbloqueó, los ya instalados y, en modo administrador, todos.
void FdzMainWindow::loadHiddenEntries()
{
    QSet<QString> installed;
    auto instances = APPLICATION->instances();
    for (int row = 0; row < instances->rowCount(); ++row) {
        auto instance = instances->getInstanceById(instances->data(instances->index(row), InstanceList::InstanceIDRole).toString());
        if (instance && instance->isFdzPack())
            installed.insert(instance->getManagedPackID());
    }
    for (const FdzPackEntry& stub : m_index.packs) {
        if (stub.hidden && (m_admin || m_unlocked.contains(stub.id) || installed.contains(stub.id)))
            fetchHiddenMeta(stub);
    }
}

void FdzMainWindow::fetchHiddenMeta(const FdzPackEntry& stub)
{
    const QString id = stub.id;
    const QString cacheFile = QDir("cache").absoluteFilePath("fdz/hidden/" + id + ".json");

    // Primero la copia guardada (así se ve también sin conexión); después se pide la versión al día.
    if (!m_hiddenEntries.contains(id)) {
        FdzPack::PackMeta meta;
        QString ignored;
        try {
            if (FdzPack::parsePackMeta(FS::read(cacheFile), meta, ignored) && meta.id == id)
                m_hiddenEntries.insert(id, FdzPackIndex::hiddenEntryFromMeta(stub, meta));
        } catch (const Exception&) {
            // todavía no hay copia
        }
    }

    const QUrl url = FdzPack::fileUrl(FdzPackIndex::packUrl(QUrl(BuildConfig.FDZ_PACKS_URL), id), "fdz.json");
    if (url.isEmpty())
        return;
    auto [download, body] = Net::Download::makeByteArray(url);
    auto job = makeShared<NetJob>(tr("Datos del modpack"), APPLICATION->network());
    job->addNetAction(download);
    QByteArray* response = body;  // vive mientras viva la descarga, que la guarda el trabajo
    connect(job.get(), &NetJob::succeeded, this, [this, response, stub, id, cacheFile] {
        FdzPack::PackMeta meta;
        QString error;
        if (!FdzPack::parsePackMeta(*response, meta, error) || meta.id != id) {
            qWarning() << "Modpack oculto" << id << ": datos no válidos:" << error;
            return;
        }
        try {
            FS::write(cacheFile, *response);
        } catch (const Exception& e) {
            qWarning() << "No se pudo guardar la copia de los datos del modpack oculto:" << e.cause();
        }
        const FdzPackEntry entry = FdzPackIndex::hiddenEntryFromMeta(stub, meta);
        m_hiddenEntries.insert(id, entry);
        loadPackIcon(entry);
        if (m_pendingUnlock == id) {
            m_pendingUnlock.clear();
            if (!isInstalled(id))
                m_selectedId = kRemotePrefix + id;
            CustomMessageBox::selectable(this, tr("Modpack desbloqueado"), tr("Ya puedes jugar %1.").arg(entry.name), QMessageBox::Information)
                ->show();
        }
        reloadInstances();
    });
    connect(job.get(), &NetJob::finished, this, [this, raw = job.get()] {
        m_iconJobs.removeIf([raw](const NetJob::Ptr& other) { return other.get() == raw; });
    });
    m_iconJobs.append(job);
    job->start();
}

bool FdzMainWindow::isInstalled(const QString& packId) const
{
    auto instances = APPLICATION->instances();
    for (int row = 0; row < instances->rowCount(); ++row) {
        auto instance = instances->getInstanceById(instances->data(instances->index(row), InstanceList::InstanceIDRole).toString());
        if (instance && instance->isFdzPack() && instance->getManagedPackID() == packId)
            return true;
    }
    return false;
}

void FdzMainWindow::unlockWithCode()
{
    bool ok = false;
    const QString code = QInputDialog::getText(this, tr("Código de acceso"), tr("Escribe el código del modpack que te dieron:"), QLineEdit::Normal,
                                               QString(), &ok);
    if (!ok || code.trimmed().isEmpty())
        return;
    if (!m_indexLoaded) {
        CustomMessageBox::selectable(this, tr("Código de acceso"), tr("No se pudo consultar la lista de modpacks. Revisa tu conexión e inténtalo de nuevo."),
                                     QMessageBox::Warning)
            ->show();
        return;
    }
    const FdzPackEntry* stub = m_index.findHiddenByCode(code);
    if (!stub) {
        CustomMessageBox::selectable(this, tr("Código de acceso"), tr("Ese código no abre ningún modpack."), QMessageBox::Warning)->show();
        return;
    }
    m_unlocked.insert(stub->id);
    QStringList ids = m_unlocked.values();
    ids.sort();
    APPLICATION->settings()->set("FdzUnlockedPacks", ids.join(','));
    m_pendingUnlock = stub->id;
    fetchHiddenMeta(*stub);
}

QPixmap FdzMainWindow::packPixmap(const FdzPackEntry* remote, BaseInstance* instance) const
{
    if (remote && m_packIcons.contains(remote->id))
        return m_packIcons.value(remote->id);
    const QString iconKey = instance ? instance->iconKey() : QStringLiteral("grass");
    return APPLICATION->icons()->getIcon(iconKey).pixmap(96, 96);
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
    // Modo administrador: además de la ventana clásica, la lista muestra los packs ocultos (solo en esta sesión).
    if (!m_admin) {
        m_admin = true;
        if (m_indexLoaded) {
            loadHiddenEntries();
            reloadInstances();
        }
    }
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
