// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Planner contributors

#include "Theme.h"

#include <QApplication>
#include <QLabel>
#include <QWidget>

#ifdef Q_OS_WIN
#include <dwmapi.h>
#include <windows.h>
#endif

namespace Theme {

QFont serif(qreal pointSize)
{
    QFont f = QApplication::font();
    f.setFamilies({QStringLiteral("Georgia"), QStringLiteral("Cambria"), QStringLiteral("DejaVu Serif"),
                   QStringLiteral("Times New Roman")});
    f.setPointSizeF(pointSize);
    return f;
}

QFont caps(qreal pointSize)
{
    QFont f = QApplication::font();
    f.setPointSizeF(pointSize);
    f.setCapitalization(QFont::AllUppercase);
    f.setLetterSpacing(QFont::AbsoluteSpacing, 1.4);
    f.setWeight(QFont::DemiBold);
    return f;
}

// Fonts are set in code (serif/caps); the style sheet only sets colors and spacing,
// because a font rule here would override them.
QString styleSheet()
{
    return QStringLiteral(R"(
QWidget { color: #24221F; }
QLabel[role="muted"] { color: #8C8578; }

QFrame#rule { background: rgba(36,34,31,0.13); border: none; }

QFrame#column { border: none; border-right: 1px solid rgba(36,34,31,0.10); border-top: 3px solid transparent; }
QFrame#column[weekend="true"] { background: #F1EBDF; }
QFrame#column[today="true"] { border-top: 3px solid #B4532A; }
QFrame#column[today="true"] QLabel#headNum, QFrame#column[today="true"] QLabel#headCaps { color: #B4532A; }
QLabel#headCaps { color: #8C8578; }

QFrame#side { background: #EEE7DA; border: none; }
QFrame#section { border: none; border-bottom: 1px solid rgba(36,34,31,0.10); }
QFrame#side[row="true"] QFrame#section { border-bottom: none; border-right: 1px solid rgba(36,34,31,0.10); }

QPushButton { background: transparent; border: none; padding: 4px 6px; color: #8C8578; }
QPushButton:hover { color: #24221F; }
QPushButton:disabled { color: rgba(140,133,120,0.40); }
QPushButton#tab { padding: 4px 1px 5px 1px; margin-right: 14px; border-bottom: 2px solid transparent; }
QPushButton#tab:checked { color: #24221F; border-bottom: 2px solid #B4532A; }
QPushButton#add { color: #B4532A; text-align: left; padding: 6px 4px; }
QPushButton#add:hover { color: #7E3A1C; }
QPushButton#primary { background: #24221F; color: #F6F1E7; border-radius: 4px; padding: 7px 18px; }
QPushButton#primary:hover { background: #3B3834; }
QPushButton#primary:disabled { background: rgba(36,34,31,0.22); color: #F6F1E7; }
QPushButton#danger { color: #A33A2A; padding-left: 0; }
QPushButton#danger:hover { color: #6E2016; }

QListWidget { background: transparent; border: none; outline: none; }

QPlainTextEdit { background: #FCFAF5; border: 1px solid rgba(36,34,31,0.18); border-radius: 4px; padding: 6px;
                 selection-background-color: rgba(180,83,42,0.25); selection-color: #24221F; }
QPlainTextEdit:focus { border: 1px solid #B4532A; }

QMenu { background: #FCFAF5; border: 1px solid rgba(36,34,31,0.18); padding: 5px 0; }
QMenu::item { padding: 6px 26px 6px 26px; color: #24221F; }
QMenu::item:selected { background: rgba(180,83,42,0.12); }
QMenu::item:disabled { color: #B8B1A5; }
QMenu::separator { height: 1px; background: rgba(36,34,31,0.10); margin: 5px 0; }

QScrollBar:vertical { background: transparent; width: 6px; margin: 0; }
QScrollBar::handle:vertical { background: rgba(36,34,31,0.18); border-radius: 3px; min-height: 30px; }
QScrollBar::add-line, QScrollBar::sub-line { height: 0; }
QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }

QToolTip { background: #24221F; color: #F6F1E7; border: none; padding: 4px 6px; }
)");
}

void markStart(QWidget *label)
{
    label->setProperty("alignStart", true);
    alignStart(label);
}

void alignStart(QWidget *root)
{
    QList<QLabel *> labels = root->findChildren<QLabel *>();
    if (auto *self = qobject_cast<QLabel *>(root))
        labels.prepend(self);
    for (QLabel *l : labels) {
        if (!l->property("alignStart").toBool())
            continue;
        const Qt::Alignment h = l->layoutDirection() == Qt::RightToLeft ? Qt::AlignRight : Qt::AlignLeft;
        l->setAlignment(h | Qt::AlignAbsolute | (l->alignment() & Qt::AlignVertical_Mask));
    }
}

Qt::LayoutDirection textDirection(const QString &text, Qt::LayoutDirection fallback)
{
    for (const QChar c : text) {
        switch (c.direction()) {
        case QChar::DirL: return Qt::LeftToRight;
        case QChar::DirR:
        case QChar::DirAL: return Qt::RightToLeft;
        default: break;
        }
    }
    return fallback;
}

void setRoundedCorners(QWidget *window, bool round)
{
#ifdef Q_OS_WIN
    if (!window->testAttribute(Qt::WA_WState_Created))
        return;
    const DWORD cornerPreference = 33; // DWMWA_WINDOW_CORNER_PREFERENCE (Windows 11)
    int pref = round ? 2 /* round */ : 1 /* square */;
    DwmSetWindowAttribute(reinterpret_cast<HWND>(window->winId()), cornerPreference, &pref, sizeof pref);
#else
    Q_UNUSED(window)
    Q_UNUSED(round)
#endif
}

} // namespace Theme
