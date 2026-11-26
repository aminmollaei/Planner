// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Planner contributors

#pragma once

#include <QColor>
#include <QFont>
#include <QString>

class QWidget;

// "Paper planner" look: warm paper, ink text, serif dates, one rust accent.
namespace Theme {

inline QColor paper() { return QColor(0xF6, 0xF1, 0xE7); }
inline QColor paperDark() { return QColor(0xEE, 0xE7, 0xDA); }
inline QColor ink() { return QColor(0x24, 0x22, 0x1F); }
inline QColor muted() { return QColor(0x8C, 0x85, 0x78); }
inline QColor accent() { return QColor(0xB4, 0x53, 0x2A); }
inline QColor rule() { return QColor(36, 34, 31, 26); }

QFont serif(qreal pointSize);
QFont caps(qreal pointSize = 7.5); // small letter-spaced capitals
QString styleSheet();

// Labels marked with markStart() align to the start of the layout direction
// (left in LTR, right in RTL) whatever language their text is in.
// QLabel on its own aligns by the text's language, so English stays left in RTL.
void markStart(QWidget *label);
void alignStart(QWidget *root); // apply to root and all marked labels inside it

// Direction of a piece of text from its first strong letter (Persian/Arabic/Hebrew
// -> right to left, Latin etc. -> left to right). Text with no letters gets fallback.
Qt::LayoutDirection textDirection(const QString &text, Qt::LayoutDirection fallback);

// Windows 11 rounded corners for frameless windows (no-op elsewhere).
void setRoundedCorners(QWidget *window, bool round);

} // namespace Theme
