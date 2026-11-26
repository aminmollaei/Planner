// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Planner contributors

#pragma once

#include "TaskStore.h"

#include <QFrame>

class QLabel;
class QListWidget;
class QListWidgetItem;
class QPushButton;

// One list of tasks for one period (a day, week, month or year).
// Click the box to finish a task, double-click to edit it in a popup,
// "+ Add task" opens the popup for a new one. Right-click for more.
class TaskListPanel : public QFrame {
    Q_OBJECT
public:
    enum class Variant {
        Plain,   // no heading, used by the compact view
        Column,  // a day on the week board
        Section, // week / month / year on the board's side
    };

    TaskListPanel(TaskStore *store, Variant variant, QWidget *parent = nullptr);

    void setPeriod(Scope scope, const QDate &date);
    void setHeading(const QString &number, const QString &caps); // e.g. "26", "Thursday"
    void setFlag(const char *name, bool on);                      // "today", "weekend"
    void setSummaryVisible(bool visible);

protected:
    bool eventFilter(QObject *obj, QEvent *e) override;

private:
    void refresh();
    void openAddDialog();
    void openEditDialog(QListWidgetItem *item);
    void onItemChanged(QListWidgetItem *item);
    void showContextMenu(const QPoint &pos);
    QString contextLabel() const;

    TaskStore *m_store;
    Variant m_variant;
    Scope m_scope = Scope::Day;
    QDate m_date;
    QWidget *m_head = nullptr;
    QLabel *m_num = nullptr;
    QLabel *m_caps = nullptr;
    QListWidget *m_list = nullptr;
    QPushButton *m_add = nullptr;
    QLabel *m_summary = nullptr;
    bool m_refreshing = false;
};
