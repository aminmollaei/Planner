// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Planner contributors

#include "MonthGrid.h"

#include "TaskDialog.h"
#include "TaskStore.h"
#include "Theme.h"

#include <QHelpEvent>
#include <QLocale>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QTextOption>
#include <QToolTip>

#include <cmath>

namespace {
constexpr int HeaderH = 30;
constexpr int CellPad = 8;
constexpr int TaskTop = 36; // below the date number
constexpr qreal MiniBox = 10;

// One line of text at the start side of r. The text keeps its own reading
// direction (English or Persian), the alignment follows the layout.
void drawStartText(QPainter &p, const QRectF &r, const QString &s, bool rtlLayout)
{
    QTextOption o(Qt::AlignVCenter | Qt::AlignAbsolute | (rtlLayout ? Qt::AlignRight : Qt::AlignLeft));
    o.setTextDirection(Theme::textDirection(s, rtlLayout ? Qt::RightToLeft : Qt::LeftToRight));
    o.setWrapMode(QTextOption::NoWrap);
    p.drawText(r, s, o);
}

QString dayContext(const QDate &d)
{
    return QLocale().toString(d, QStringLiteral("dddd  ·  d MMMM"));
}
} // namespace

MonthGrid::MonthGrid(TaskStore *store, QWidget *parent) : QWidget(parent), m_store(store)
{
    setMouseTracking(true);
    setMonth(QDate::currentDate());
    connect(m_store, &TaskStore::changed, this, qOverload<>(&QWidget::update), Qt::QueuedConnection);
}

void MonthGrid::setMonth(const QDate &anyDayInMonth)
{
    m_month = QDate(anyDayInMonth.year(), anyDayInMonth.month(), 1);
    m_gridStart = TaskStore::weekStart(m_month);
    const qint64 offset = m_gridStart.daysTo(m_month);
    m_rows = int(std::ceil((offset + m_month.daysInMonth()) / 7.0));
    update();
}

QRectF MonthGrid::cellRect(int row, int col) const
{
    const qreal cw = width() / 7.0;
    const qreal ch = (height() - HeaderH) / qreal(m_rows);
    const int visualCol = layoutDirection() == Qt::RightToLeft ? 6 - col : col;
    return QRectF(visualCol * cw, HeaderH + row * ch, cw, ch);
}

QRectF MonthGrid::mirrored(const QRectF &inner, const QRectF &cell) const
{
    if (layoutDirection() != Qt::RightToLeft)
        return inner;
    return QRectF(cell.left() + (cell.right() - inner.right()), inner.top(), inner.width(), inner.height());
}

bool MonthGrid::dayAt(const QPoint &pos, QDate &day) const
{
    if (pos.y() < HeaderH || pos.x() < 0 || pos.x() >= width() || pos.y() >= height())
        return false;
    const qreal cw = width() / 7.0;
    const qreal ch = (height() - HeaderH) / qreal(m_rows);
    const int row = qBound(0, int((pos.y() - HeaderH) / ch), m_rows - 1);
    int col = qBound(0, int(pos.x() / cw), 6);
    if (layoutDirection() == Qt::RightToLeft)
        col = 6 - col;
    day = m_gridStart.addDays(row * 7 + col);
    return true;
}

const MonthGrid::Hit *MonthGrid::hitAt(const QPoint &pos) const
{
    for (const Hit &h : m_hits)
        if (h.rect.contains(pos))
            return &h;
    return nullptr;
}

void MonthGrid::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    m_hits.clear();

    const bool rtl = layoutDirection() == Qt::RightToLeft;
    const QLocale loc;
    const QDate today = QDate::currentDate();
    const QList<Qt::DayOfWeek> workdays = loc.weekdays();
    QDate hoverDay;
    const bool hovering = dayAt(m_hoverPos, hoverDay);

    // Weekday names
    p.setFont(Theme::caps());
    p.setPen(Theme::muted());
    for (int c = 0; c < 7; ++c) {
        const QDate d = m_gridStart.addDays(c);
        QRectF hr = cellRect(0, c);
        hr.setTop(0);
        hr.setHeight(HeaderH);
        drawStartText(p, hr.adjusted(CellPad + 2, 0, -CellPad - 2, 0), loc.dayName(d.dayOfWeek(), QLocale::ShortFormat), rtl);
    }

    QFont taskFont = font();
    taskFont.setPointSizeF(taskFont.pointSizeF() - 1);
    const QFontMetrics fm(taskFont);
    const qreal lineH = fm.height() + 5;

    for (int r = 0; r < m_rows; ++r) {
        for (int c = 0; c < 7; ++c) {
            const QDate d = m_gridStart.addDays(r * 7 + c);
            const QRectF cell = cellRect(r, c);
            const bool inMonth = d.month() == m_month.month();
            const bool weekend = !workdays.contains(static_cast<Qt::DayOfWeek>(d.dayOfWeek()));

            if (!inMonth)
                p.fillRect(cell, QColor(36, 34, 31, 10));
            else if (weekend)
                p.fillRect(cell, QColor(0xF1, 0xEB, 0xDF));
            if (hovering && hoverDay == d)
                p.fillRect(cell, QColor(36, 34, 31, 9));

            // Date number; today gets an accent disc.
            const QRectF numBox = mirrored(QRectF(cell.left() + CellPad - 2, cell.top() + 6, 26, 26), cell);
            p.setFont(Theme::serif(12.5));
            if (d == today) {
                p.setPen(Qt::NoPen);
                p.setBrush(Theme::accent());
                p.drawEllipse(numBox);
                p.setPen(Theme::paper());
            } else {
                QColor c2 = Theme::ink();
                if (!inMonth)
                    c2.setAlpha(90);
                p.setPen(c2);
            }
            p.drawText(numBox, Qt::AlignCenter, QLocale().toString(d.day()));
            m_hits.append({numBox, Kind::Number, d, {}, {}, false});

            // Tasks
            const QList<Task> tasks = m_store->tasksFor(Scope::Day, TaskStore::keyFor(Scope::Day, d));
            const qreal top = cell.top() + TaskTop;
            const int maxLines = qMax(0, int((cell.bottom() - 6 - top) / lineH));
            const int shown = int(tasks.size()) > maxLines ? qMax(0, maxLines - 1) : int(tasks.size());
            p.setFont(taskFont);
            for (int i = 0; i < shown; ++i) {
                const Task &t = tasks[i];
                const QRectF line(cell.left() + CellPad, top + i * lineH, cell.width() - 2 * CellPad, lineH);
                // Each task follows its own language: a Persian task has its box on the right.
                const bool taskRtl = Theme::textDirection(t.title, layoutDirection()) == Qt::RightToLeft;
                auto flip = [&](const QRectF &in) {
                    return taskRtl ? QRectF(cell.left() + (cell.right() - in.right()), in.top(), in.width(), in.height()) : in;
                };
                const QRectF box = flip(QRectF(line.left() + 1, line.center().y() - MiniBox / 2, MiniBox, MiniBox));
                const QRectF text = flip(QRectF(line.left() + MiniBox + 7, line.top(), line.width() - MiniBox - 7, lineH));

                if (t.done) {
                    p.setPen(Qt::NoPen);
                    p.setBrush(Theme::muted());
                    p.drawRoundedRect(box, 2, 2);
                    QPen tick(Theme::paper(), 1.3);
                    tick.setCapStyle(Qt::RoundCap);
                    p.setPen(tick);
                    QPainterPath path;
                    path.moveTo(box.left() + 2.4, box.center().y());
                    path.lineTo(box.left() + 4.2, box.bottom() - 2.6);
                    path.lineTo(box.right() - 2.2, box.top() + 2.6);
                    p.setBrush(Qt::NoBrush);
                    p.drawPath(path);
                } else {
                    p.setPen(QPen(Theme::ink(), 1.0));
                    p.setBrush(Qt::NoBrush);
                    p.drawRoundedRect(box.adjusted(0.5, 0.5, -0.5, -0.5), 2, 2);
                }

                QFont tf = taskFont;
                tf.setStrikeOut(t.done);
                p.setFont(tf);
                p.setPen(t.done ? Theme::muted() : Theme::ink());
                const QString oneLine = QString(t.title).replace(QLatin1Char('\n'), QLatin1Char(' '));
                drawStartText(p, text, fm.elidedText(oneLine, Qt::ElideRight, int(text.width())), taskRtl);
                p.setFont(taskFont);

                m_hits.append({box.adjusted(-4, -4, 4, 4), Kind::Box, d, t.id, t.title, t.done});
                m_hits.append({text, Kind::Text, d, t.id, t.title, t.done});
            }
            if (shown < tasks.size() && maxLines > 0) {
                const QRectF more(cell.left() + CellPad, top + shown * lineH, cell.width() - 2 * CellPad, lineH);
                p.setPen(Theme::muted());
                drawStartText(p, more, tr("+%1 more").arg(tasks.size() - shown), rtl);
                m_hits.append({more, Kind::More, d, {}, {}, false});
            }

            // Hovering empty space: hint that a click adds a task.
            if (hovering && hoverDay == d && !hitAt(m_hoverPos)) {
                const QRectF plus = mirrored(QRectF(cell.right() - CellPad - 18, cell.top() + 8, 18, 22), cell);
                p.setPen(Theme::accent());
                p.setFont(Theme::serif(15));
                p.drawText(plus, Qt::AlignCenter, QStringLiteral("+"));
            }
        }
    }

    // Grid lines
    p.setPen(QPen(Theme::rule(), 1));
    p.drawLine(QPointF(0, HeaderH - 0.5), QPointF(width(), HeaderH - 0.5));
    const qreal cw = width() / 7.0;
    const qreal ch = (height() - HeaderH) / qreal(m_rows);
    for (int c = 1; c < 7; ++c)
        p.drawLine(QPointF(c * cw, HeaderH), QPointF(c * cw, height()));
    for (int r = 1; r < m_rows; ++r)
        p.drawLine(QPointF(0, HeaderH + r * ch), QPointF(width(), HeaderH + r * ch));
}

void MonthGrid::mouseMoveEvent(QMouseEvent *e)
{
    m_hoverPos = e->position().toPoint();
    QDate d;
    setCursor(dayAt(m_hoverPos, d) ? Qt::PointingHandCursor : Qt::ArrowCursor);
    update();
}

void MonthGrid::leaveEvent(QEvent *)
{
    m_hoverPos = QPoint(-1, -1);
    update();
}

void MonthGrid::changeEvent(QEvent *e)
{
    if (e->type() == QEvent::LayoutDirectionChange)
        update();
    QWidget::changeEvent(e);
}

void MonthGrid::mouseReleaseEvent(QMouseEvent *e)
{
    if (e->button() != Qt::LeftButton)
        return;
    const QPoint pos = e->position().toPoint();
    if (const Hit *h = hitAt(pos)) {
        const Hit hit = *h; // m_hits changes on the next paint
        switch (hit.kind) {
        case Kind::Box: m_store->setDone(hit.id, !hit.done); break;
        case Kind::Text: editTask(hit); break;
        case Kind::More:
        case Kind::Number: emit openWeek(hit.day); break;
        }
        return;
    }
    QDate d;
    if (dayAt(pos, d))
        addTask(d);
}

bool MonthGrid::event(QEvent *e)
{
    if (e->type() == QEvent::ToolTip) {
        auto *he = static_cast<QHelpEvent *>(e);
        const Hit *h = hitAt(he->pos());
        if (h && h->kind == Kind::Text)
            QToolTip::showText(he->globalPos(), h->title, this);
        else
            QToolTip::hideText();
        return true;
    }
    return QWidget::event(e);
}

void MonthGrid::addTask(const QDate &day)
{
    QString text;
    if (TaskDialog::run(this, dayContext(day), false, text) == TaskDialog::Saved)
        m_store->add(Scope::Day, TaskStore::keyFor(Scope::Day, day), text);
}

void MonthGrid::editTask(const Hit &hit)
{
    QString text = hit.title;
    switch (TaskDialog::run(this, dayContext(hit.day), true, text)) {
    case TaskDialog::Saved: m_store->rename(hit.id, text); break;
    case TaskDialog::Deleted: m_store->remove(hit.id); break;
    case TaskDialog::Cancelled: break;
    }
}
