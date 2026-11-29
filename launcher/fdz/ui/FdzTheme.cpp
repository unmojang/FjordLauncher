// SPDX-License-Identifier: GPL-3.0-only
/*
 *  FDZ Launcher - tema global morado y negro
 */

#include "FdzTheme.h"

#include <QObject>

#include "FdzPalette.h"

QString FdzTheme::id()
{
    return "fdz";
}

QString FdzTheme::name()
{
    return QObject::tr("FDZ (morado y negro)");
}

QString FdzTheme::tooltip()
{
    return QObject::tr("Tema oscuro morado de FDZ Launcher");
}

QPalette FdzTheme::colorScheme()
{
    using namespace Fdz;
    QPalette p;
    p.setColor(QPalette::Window, kBlack);
    p.setColor(QPalette::WindowText, kText);
    p.setColor(QPalette::Base, kBase);
    p.setColor(QPalette::AlternateBase, kSurface);
    p.setColor(QPalette::ToolTipBase, kSurface2);
    p.setColor(QPalette::ToolTipText, kText);
    p.setColor(QPalette::Text, kText);
    p.setColor(QPalette::Button, kSurface);
    p.setColor(QPalette::ButtonText, kText);
    p.setColor(QPalette::BrightText, kBad);
    p.setColor(QPalette::Link, kAccentSoft);
    p.setColor(QPalette::LinkVisited, kAccentHover);
    p.setColor(QPalette::Highlight, kAccent);
    p.setColor(QPalette::HighlightedText, Qt::white);
    p.setColor(QPalette::PlaceholderText, kMuted);
    // Relieves de Fusion (bordes de grupos, líneas, sombras)
    p.setColor(QPalette::Light, kSurface2);
    p.setColor(QPalette::Midlight, kBorder);
    p.setColor(QPalette::Mid, kBorder);
    p.setColor(QPalette::Dark, kBlack);
    p.setColor(QPalette::Shadow, Qt::black);
    return fadeInactive(p, fadeAmount(), fadeColor());
}

double FdzTheme::fadeAmount()
{
    return 0.5;
}

QColor FdzTheme::fadeColor()
{
    return Fdz::kBlack;
}

bool FdzTheme::hasStyleSheet()
{
    return true;
}

QString FdzTheme::appStyleSheet()
{
    return Fdz::applyTokens(R"(
QToolTip { color: @text@; background-color: @surface2@; border: 1px solid @accent@; padding: 4px 6px; }

QMenu { background-color: @surface@; border: 1px solid @border@; padding: 4px; }
QMenu::item { padding: 6px 22px 6px 14px; border-radius: 4px; }
QMenu::item:selected { background-color: @accentDeep@; color: #ffffff; }
QMenu::item:disabled { color: @muted@; }
QMenu::separator { height: 1px; background: @border@; margin: 4px 8px; }

QMenuBar { background-color: @black@; }
QMenuBar::item { padding: 5px 10px; background: transparent; border-radius: 4px; }
QMenuBar::item:selected { background-color: @surface2@; }

QToolBar { background-color: @black@; border: none; spacing: 3px; padding: 3px; }
QToolButton { border-radius: 5px; padding: 3px; }
QToolButton:hover { background-color: @surface2@; }
QToolButton:pressed, QToolButton:checked { background-color: @accentDeep@; }

QPushButton { background-color: @surface@; border: 1px solid @border@; border-radius: 6px; padding: 5px 14px; min-height: 18px; }
QPushButton:hover { background-color: @surface2@; border-color: @accent@; }
QPushButton:pressed { background-color: @accentDeep@; }
QPushButton:default { background-color: @accent@; border-color: @accentHover@; color: #ffffff; }
QPushButton:default:hover { background-color: @accentHover@; }
QPushButton:disabled { color: @muted@; background-color: @base@; border-color: @surface@; }

QLineEdit, QPlainTextEdit, QTextEdit { background-color: @base@; border: 1px solid @border@; border-radius: 5px;
                                       padding: 3px 5px; selection-background-color: @accent@; }
QLineEdit:focus, QPlainTextEdit:focus, QTextEdit:focus { border: 1px solid @accent@; }

QTabWidget::pane { border: 1px solid @border@; border-radius: 4px; top: -1px; }
QTabBar::tab { background: transparent; padding: 7px 16px; border: none; border-bottom: 2px solid transparent; color: @muted@; }
QTabBar::tab:hover { color: @text@; }
QTabBar::tab:selected { color: #ffffff; border-bottom: 2px solid @accent@; }

QHeaderView::section { background-color: @surface@; color: @muted@; border: none; border-right: 1px solid @border@;
                       border-bottom: 1px solid @border@; padding: 4px 8px; }

QTreeView, QListView, QTableView { alternate-background-color: @surface@; selection-background-color: @accent@;
                                   selection-color: #ffffff; outline: 0; }

QProgressBar { background-color: @surface@; border: 1px solid @border@; border-radius: 6px; text-align: center; color: @text@; min-height: 14px; }
QProgressBar::chunk { background-color: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 @accentDeep@, stop:1 @accent@); border-radius: 5px; }

QScrollBar:vertical { background: transparent; width: 12px; margin: 0; }
QScrollBar::handle:vertical { background: @border@; border-radius: 4px; min-height: 28px; margin: 2px; }
QScrollBar::handle:vertical:hover { background: @accent@; }
QScrollBar:horizontal { background: transparent; height: 12px; margin: 0; }
QScrollBar::handle:horizontal { background: @border@; border-radius: 4px; min-width: 28px; margin: 2px; }
QScrollBar::handle:horizontal:hover { background: @accent@; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }

QStatusBar { background-color: @black@; color: @muted@; }
QGroupBox { border: 1px solid @border@; border-radius: 6px; margin-top: 10px; padding-top: 8px; }
QGroupBox::title { subcontrol-origin: margin; left: 10px; padding: 0 4px; color: @accentSoft@; }
)");
}
