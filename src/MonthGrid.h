// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Planner contributors

#pragma once

#include <QDate>
#include <QVector>
#include <QWidget>

class TaskStore;

// A month as a calendar: one cell per day showing that day's tasks.
// In a cell: click a task's box to finish it, its text to edit it,
// empty space to add a task, the date number to open that week.
// Mirrors itself for right-to-left layouts.
class MonthGrid : public QWidget {
    Q_OBJECT
public:
    explicit MonthGrid(TaskStore *store, QWidget *parent = nullptr);
    void setMonth(const QDate &anyDayInMonth);

signals:
    void openWeek(const QDate &day);

protected:
    void paintEvent(QPaintEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void leaveEvent(QEvent *e) override;
    void changeEvent(QEvent *e) override;
    bool event(QEvent *e) override;

private:
    enum class Kind { Box, Text, More, Number };
    struct Hit {
        QRectF rect;
        Kind kind;
        QDate day;
        QString id;
        QString title;
        bool done = false;
    };

    QRectF cellRect(int row, int col) const;
    bool dayAt(const QPoint &pos, QDate &day) const;
    const Hit *hitAt(const QPoint &pos) const;
    QRectF mirrored(const QRectF &inner, const QRectF &cell) const;
    void addTask(const QDate &day);
    void editTask(const Hit &hit);

    TaskStore *m_store;
    QDate m_month;     // first day of the month
    QDate m_gridStart; // first cell
    int m_rows = 5;
    QVector<Hit> m_hits; // rebuilt on every paint
    QPoint m_hoverPos{-1, -1};
};
