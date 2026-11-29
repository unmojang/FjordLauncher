// SPDX-License-Identifier: GPL-3.0-only
/*
 *  FDZ Launcher - ventana principal para jugadores
 */

#include "FdzMainWindow.h"

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QFrame>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QMouseEvent>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QScreen>
#include <QShortcut>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWindow>

#include "Application.h"
#include "BaseInstance.h"
#include "BuildConfig.h"
#include "DesktopServices.h"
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
#include "ui/pages/instance/ServerPingTask.h"

namespace {

// Medidas
constexpr int kResizeMargin = 6;      // borde invisible para redimensionar
constexpr int kTitleHeight = 44;      // franja morada
constexpr int kPanelWidth = 260;      // panel lateral
constexpr int kPingIntervalMs = 60 * 1000;

QPointer<FdzMainWindow> s_current;

// Paleta: oscuro con morado
const char* kStyle = R"(
#FdzRoot { background: #17151c; }
#FdzTitleBar { background: #5b3cc4; }
#FdzTitleBar QLabel#FdzTitle { color: #ffffff; font-size: 14px; font-weight: 600; }
#FdzTitleBar QToolButton { color: #ffffff; background: transparent; border: none; border-radius: 6px;
                           min-width: 34px; min-height: 30px; font-size: 15px; }
#FdzTitleBar QToolButton:hover { background: rgba(255,255,255,0.16); }
#FdzTitleBar QToolButton#FdzClose:hover { background: #e5484d; }

#FdzContent QLabel { color: #e9e6f2; }
QToolButton#FdzProfile { color: #e9e6f2; background: #221f2b; border: 1px solid #3a3550; border-radius: 8px;
                         padding: 6px 12px; font-size: 13px; }
QToolButton#FdzProfile:hover { border-color: #7c5cff; }

QFrame#FdzCard { background: #221f2b; border: 1px solid #3a3550; border-radius: 12px; }
QLabel#FdzPackName { font-size: 22px; font-weight: 700; color: #ffffff; }
QLabel#FdzPackInfo { color: #a49fb8; font-size: 12px; }
QPushButton#FdzPlay { background: #7c5cff; color: #ffffff; border: none; border-radius: 8px;
                      font-size: 18px; font-weight: 700; padding: 12px 48px; }
QPushButton#FdzPlay:hover { background: #8f73ff; }
QPushButton#FdzPlay:disabled { background: #3a3550; color: #a49fb8; }

QFrame#FdzBottom { background: #1d1a25; border-top: 1px solid #3a3550; }
QLabel#FdzNews { color: #e9e6f2; font-size: 13px; }
QLabel#FdzStatus { color: #a49fb8; font-size: 12px; }
QLabel#FdzTime { color: #6fd38a; font-size: 12px; font-weight: 600; }

QFrame#FdzPanel { background: #1d1a25; border: 1px solid #3a3550; }
QFrame#FdzPanel QLabel { color: #a49fb8; font-size: 11px; font-weight: 600; letter-spacing: 1px; }
QFrame#FdzPanel QListWidget { background: transparent; border: none; color: #e9e6f2; font-size: 13px; outline: 0; }
QFrame#FdzPanel QListWidget::item { padding: 6px 8px; border-radius: 6px; }
QFrame#FdzPanel QListWidget::item:selected { background: #5b3cc4; color: #ffffff; }
QFrame#FdzPanel QListWidget::item:hover:!selected { background: #2a2635; }
QFrame#FdzPanel QToolButton { color: #e9e6f2; background: transparent; border: none; border-radius: 6px;
                              text-align: left; padding: 8px 10px; font-size: 13px; }
QFrame#FdzPanel QToolButton:hover { background: #2a2635; }
QFrame#FdzPanel QToolButton::menu-indicator { image: none; }
)";

QToolButton* makePanelButton(QWidget* parent, const QString& text)
{
    auto button = new QToolButton(parent);
    button->setText(text);
    button->setToolButtonStyle(Qt::ToolButtonTextOnly);
    button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    button->setCursor(Qt::PointingHandCursor);
    return button;
}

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
    setWindowTitle(BuildConfig.LAUNCHER_DISPLAYNAME);
    setWindowIcon(QApplication::windowIcon());
    setStyleSheet(kStyle);
    setMouseTracking(true);
    setMinimumSize(760, 480);
    resize(1000, 640);

    auto root = new QVBoxLayout(this);
    root->setContentsMargins(kResizeMargin, kResizeMargin, kResizeMargin, kResizeMargin);
    root->setSpacing(0);

    root->addWidget(buildTitleBar());

    auto content = new QWidget(this);
    content->setObjectName("FdzContent");
    auto contentLayout = new QVBoxLayout(content);
    contentLayout->setContentsMargins(0, 0, 0, 0);
    contentLayout->setSpacing(0);
    contentLayout->addWidget(buildProfileBar());
    contentLayout->addStretch(1);
    contentLayout->addWidget(buildPackCard(), 0, Qt::AlignHCenter);
    contentLayout->addStretch(2);
    contentLayout->addWidget(buildBottomStrip());
    root->addWidget(content, 1);

    buildSidePanel();

    // Modo administrador: interfaz clásica completa
    auto adminShortcut = new QShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_A), this);
    connect(adminShortcut, &QShortcut::activated, this, &FdzMainWindow::showClassicWindow);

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
    layout->setContentsMargins(8, 0, 6, 0);
    layout->setSpacing(4);

    m_menuButton = new QToolButton(m_titleBar);
    m_menuButton->setText(QStringLiteral("☰"));
    m_menuButton->setToolTip(tr("Menú"));
    m_menuButton->setCursor(Qt::PointingHandCursor);
    connect(m_menuButton, &QToolButton::clicked, this, &FdzMainWindow::togglePanel);
    layout->addWidget(m_menuButton);

    auto title = new QLabel(BuildConfig.LAUNCHER_DISPLAYNAME, m_titleBar);
    title->setObjectName("FdzTitle");
    title->setAttribute(Qt::WA_TransparentForMouseEvents);
    layout->addSpacing(6);
    layout->addWidget(title);
    layout->addStretch(1);

    auto minButton = new QToolButton(m_titleBar);
    minButton->setText(QStringLiteral("—"));
    minButton->setToolTip(tr("Minimizar"));
    connect(minButton, &QToolButton::clicked, this, &QWidget::showMinimized);
    layout->addWidget(minButton);

    m_maxButton = new QToolButton(m_titleBar);
    m_maxButton->setText(QStringLiteral("☐"));
    m_maxButton->setToolTip(tr("Maximizar"));
    connect(m_maxButton, &QToolButton::clicked, this, [this] { isMaximized() ? showNormal() : showMaximized(); });
    layout->addWidget(m_maxButton);

    auto closeButton = new QToolButton(m_titleBar);
    closeButton->setObjectName("FdzClose");
    closeButton->setText(QStringLiteral("✕"));
    closeButton->setToolTip(tr("Cerrar"));
    connect(closeButton, &QToolButton::clicked, this, &QWidget::close);
    layout->addWidget(closeButton);

    return m_titleBar;
}

QWidget* FdzMainWindow::buildProfileBar()
{
    auto bar = new QWidget(this);
    auto layout = new QHBoxLayout(bar);
    layout->setContentsMargins(16, 12, 16, 0);
    layout->addStretch(1);

    m_profileButton = new QToolButton(bar);
    m_profileButton->setObjectName("FdzProfile");
    m_profileButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_profileButton->setIconSize(QSize(32, 32));
    m_profileButton->setCursor(Qt::PointingHandCursor);
    connect(m_profileButton, &QToolButton::clicked, this, &FdzMainWindow::showAccountsMenu);
    layout->addWidget(m_profileButton);
    return bar;
}

QWidget* FdzMainWindow::buildPackCard()
{
    auto card = new QFrame(this);
    card->setObjectName("FdzCard");
    card->setMinimumWidth(460);

    auto layout = new QVBoxLayout(card);
    layout->setContentsMargins(28, 24, 28, 24);
    layout->setSpacing(10);

    auto header = new QHBoxLayout();
    header->setSpacing(14);
    m_packIcon = new QLabel(card);
    m_packIcon->setFixedSize(64, 64);
    header->addWidget(m_packIcon);

    auto texts = new QVBoxLayout();
    texts->setSpacing(2);
    m_packName = new QLabel(card);
    m_packName->setObjectName("FdzPackName");
    m_packInfo = new QLabel(card);
    m_packInfo->setObjectName("FdzPackInfo");
    texts->addWidget(m_packName);
    texts->addWidget(m_packInfo);
    header->addLayout(texts, 1);
    layout->addLayout(header);

    m_playButton = new QPushButton(tr("JUGAR"), card);
    m_playButton->setObjectName("FdzPlay");
    m_playButton->setCursor(Qt::PointingHandCursor);
    connect(m_playButton, &QPushButton::clicked, this, &FdzMainWindow::playSelected);
    layout->addSpacing(8);
    layout->addWidget(m_playButton, 0, Qt::AlignHCenter);
    return card;
}

QWidget* FdzMainWindow::buildBottomStrip()
{
    auto strip = new QFrame(this);
    strip->setObjectName("FdzBottom");
    auto layout = new QHBoxLayout(strip);
    layout->setContentsMargins(20, 14, 20, 14);
    layout->setSpacing(16);

    auto left = new QVBoxLayout();
    left->setSpacing(4);
    m_newsLabel = new QLabel(strip);
    m_newsLabel->setObjectName("FdzNews");
    m_newsLabel->setWordWrap(true);
    m_newsLabel->setText(tr("Todavía no hay noticias de este modpack."));
    m_statusLabel = new QLabel(strip);
    m_statusLabel->setObjectName("FdzStatus");
    left->addWidget(m_newsLabel);
    left->addWidget(m_statusLabel);
    layout->addLayout(left, 1);

    m_timeLabel = new QLabel(strip);
    m_timeLabel->setObjectName("FdzTime");
    m_timeLabel->setAlignment(Qt::AlignRight | Qt::AlignBottom);
    layout->addWidget(m_timeLabel, 0, Qt::AlignBottom);
    return strip;
}

// ------------------------------------------------------------------ panel lateral

void FdzMainWindow::buildSidePanel()
{
    m_panel = new QFrame(this);
    m_panel->setObjectName("FdzPanel");
    m_panel->setStyleSheet(kStyle);
    m_panel->hide();

    auto layout = new QVBoxLayout(m_panel);
    layout->setContentsMargins(10, 12, 10, 12);
    layout->setSpacing(4);

    auto packsTitle = new QLabel(tr("MODPACKS"), m_panel);
    layout->addWidget(packsTitle);
    m_packList = new QListWidget(m_panel);
    m_packList->setIconSize(QSize(24, 24));
    m_packList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    connect(m_packList, &QListWidget::currentItemChanged, this, [this](QListWidgetItem* item) {
        if (item)
            selectInstance(item->data(Qt::UserRole).toString());
    });
    layout->addWidget(m_packList, 1);

    auto line = new QFrame(m_panel);
    line->setFrameShape(QFrame::HLine);
    line->setStyleSheet("color: #3a3550;");
    layout->addWidget(line);

    // Modpack seleccionado
    auto instanceButton = makePanelButton(m_panel, tr("Modpack seleccionado") + QStringLiteral("  ▸"));
    auto instanceMenu = new QMenu(instanceButton);
    instanceMenu->addAction(tr("Editar"), this, &FdzMainWindow::editSelected);
    instanceMenu->addAction(tr("Abrir carpeta"), this, &FdzMainWindow::openSelectedFolder);
    instanceMenu->addAction(tr("Exportar"), this, &FdzMainWindow::exportSelected);
    instanceMenu->addAction(tr("Copiar"), this, &FdzMainWindow::copySelected);
    instanceMenu->addSeparator();
    instanceMenu->addAction(tr("Borrar"), this, &FdzMainWindow::deleteSelected);
    instanceButton->setMenu(instanceMenu);
    instanceButton->setPopupMode(QToolButton::InstantPopup);
    layout->addWidget(instanceButton);

    // Ajustes y cuentas
    auto settingsButton = makePanelButton(m_panel, tr("Ajustes"));
    connect(settingsButton, &QToolButton::clicked, this, [this] { APPLICATION->ShowGlobalSettings(this, "global-settings"); });
    layout->addWidget(settingsButton);

    auto accountsButton = makePanelButton(m_panel, tr("Cuentas"));
    connect(accountsButton, &QToolButton::clicked, this, [this] { APPLICATION->ShowGlobalSettings(this, "accounts"); });
    layout->addWidget(accountsButton);

    // Ayuda
    auto helpButton = makePanelButton(m_panel, tr("Ayuda") + QStringLiteral("  ▸"));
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
    helpButton->setPopupMode(QToolButton::InstantPopup);
    layout->addWidget(helpButton);

    m_panelAnim = new QPropertyAnimation(m_panel, "geometry", this);
    m_panelAnim->setDuration(180);
    m_panelAnim->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_panelAnim, &QPropertyAnimation::finished, this, [this] {
        if (!m_panelOpen)
            m_panel->hide();
    });
}

bool FdzMainWindow::panelFitsOutside() const
{
    if (isMaximized() || isFullScreen())
        return false;
    auto screen = windowHandle() ? windowHandle()->screen() : QGuiApplication::primaryScreen();
    if (!screen)
        return false;
    return frameGeometry().left() + kResizeMargin - kPanelWidth >= screen->availableGeometry().left();
}

void FdzMainWindow::togglePanel()
{
    m_panelOpen ? closePanel() : openPanel();
}

void FdzMainWindow::openPanel()
{
    const bool outside = panelFitsOutside();
    if (outside != m_panelOutside || !m_panel->isVisible()) {
        m_panelOutside = outside;
        m_panel->hide();
        if (outside) {
            m_panel->setParent(this, Qt::Tool | Qt::FramelessWindowHint);
        } else {
            m_panel->setParent(this, Qt::Widget);
        }
    }
    m_panelOpen = true;

    // Posición final y animación desde ancho cero
    placePanel();
    QRect end = m_panel->geometry();
    QRect start = end;
    if (m_panelOutside) {
        start.setLeft(end.right());  // crece hacia la izquierda desde el borde de la ventana
    } else {
        start.setRight(end.left());  // crece hacia la derecha desde el borde interior
    }
    m_panelAnim->stop();
    m_panel->setGeometry(start);
    m_panel->show();
    m_panel->raise();
    m_panelAnim->setStartValue(start);
    m_panelAnim->setEndValue(end);
    m_panelAnim->start();
}

void FdzMainWindow::closePanel()
{
    m_panelOpen = false;
    QRect start = m_panel->geometry();
    QRect end = start;
    if (m_panelOutside) {
        end.setLeft(start.right());
    } else {
        end.setRight(start.left());
    }
    m_panelAnim->stop();
    m_panelAnim->setStartValue(start);
    m_panelAnim->setEndValue(end);
    m_panelAnim->start();
}

void FdzMainWindow::placePanel()
{
    if (!m_panel)
        return;
    const int top = kResizeMargin + kTitleHeight;
    const int height = this->height() - top - kResizeMargin;
    if (m_panelOutside) {
        const QPoint topLeft = mapToGlobal(QPoint(kResizeMargin - kPanelWidth, top));
        m_panel->setGeometry(QRect(topLeft, QSize(kPanelWidth, height)));
    } else {
        m_panel->setGeometry(QRect(kResizeMargin, top, kPanelWidth, height));
    }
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

void FdzMainWindow::refreshPackCard()
{
    auto instance = selectedInstance();
    if (!instance) {
        m_packIcon->clear();
        m_packName->setText(tr("No hay modpacks instalados"));
        m_packInfo->setText(tr("Abre el menú ☰ para ver los modpacks."));
        m_playButton->setEnabled(false);
        m_playButton->setText(tr("JUGAR"));
        return;
    }
    m_packIcon->setPixmap(APPLICATION->icons()->getIcon(instance->iconKey()).pixmap(64, 64));
    m_packName->setText(instance->name());
    m_packInfo->setText(tr("Un clic: actualiza el modpack e inicia el juego"));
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
        m_timeLabel->clear();
        return;
    }
    const bool noDays = APPLICATION->settings()->get("ShowGameTimeWithoutDays").toBool();
    m_timeLabel->setText(tr("Tiempo de juego: %1").arg(Time::prettifyDuration(instance->totalTimePlayed(), noDays)));
}

void FdzMainWindow::refreshServerStatus()
{
    auto instance = selectedInstance();
    const QString address = instance ? instance->settings()->get("JoinServerOnLaunchAddress").toString() : QString();
    const bool joins = instance && instance->settings()->get("JoinServerOnLaunch").toBool();
    if (!instance || !joins || address.trimmed().isEmpty()) {
        m_statusLabel->setText(tr("Este modpack no tiene servidor configurado."));
        return;
    }

    QString host;
    int port = 25565;
    splitAddress(address, host, port);
    m_statusLabel->setText(tr("Servidor %1: comprobando…").arg(address));

    const int serial = ++m_pingSerial;
    auto task = new ServerPingTask(host, port);
    connect(task, &Task::finished, task, &QObject::deleteLater);
    connect(task, &Task::succeeded, this, [this, task, serial, address] {
        if (serial != m_pingSerial)
            return;
        m_statusLabel->setText(tr("Servidor %1: en línea · %2 jugadores").arg(address).arg(task->m_outputOnlinePlayers));
    });
    connect(task, &Task::failed, this, [this, serial, address](QString) {
        if (serial != m_pingSerial)
            return;
        m_statusLabel->setText(tr("Servidor %1: fuera de línea").arg(address));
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
    menu.addAction(tr("Administrar cuentas…"), this, [this] { APPLICATION->ShowGlobalSettings(this, "accounts"); });
    menu.exec(m_profileButton->mapToGlobal(QPoint(0, m_profileButton->height())));
}

void FdzMainWindow::editSelected()
{
    auto instance = selectedInstance();
    if (!instance)
        return;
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
    if (auto instance = selectedInstance()) {
        ExportInstanceDialog dialog(instance, this);
        dialog.exec();
    }
}

void FdzMainWindow::copySelected()
{
    auto instance = selectedInstance();
    if (!instance)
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

bool FdzMainWindow::eventFilter(QObject* watched, QEvent* event)
{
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
    if (event->type() == QEvent::WindowStateChange) {
        m_maxButton->setText(isMaximized() ? QStringLiteral("❐") : QStringLiteral("☐"));
        layout()->setContentsMargins(isMaximized() ? QMargins() : QMargins(kResizeMargin, kResizeMargin, kResizeMargin, kResizeMargin));
        if (m_panelOpen) {
            m_panelOpen = false;
            m_panelAnim->stop();
            m_panel->hide();
        }
    }
    QWidget::changeEvent(event);
}

void FdzMainWindow::moveEvent(QMoveEvent* event)
{
    if (m_panelOpen && m_panelOutside && m_panelAnim->state() != QAbstractAnimation::Running)
        placePanel();
    QWidget::moveEvent(event);
}

void FdzMainWindow::resizeEvent(QResizeEvent* event)
{
    if (m_panelOpen && m_panelAnim->state() != QAbstractAnimation::Running)
        placePanel();
    QWidget::resizeEvent(event);
}

void FdzMainWindow::closeEvent(QCloseEvent* event)
{
    // Cerrar esta ventana cierra también la clásica oculta, para que la aplicación termine
    m_closingForReal = true;
    if (m_panel)
        m_panel->hide();
    if (m_classic) {
        m_classic->removeEventFilter(this);
        if (!m_classic->isVisible())
            m_classic->close();
    }
    event->accept();
}
