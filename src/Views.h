// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Planner contributors

#pragma once

#include "TaskStore.h"

#include <QDate>
#include <QWidget>

class QBoxLayout;
class QFrame;
class QHBoxLayout;
class QLabel;
class QPushButton;
class QSettings;
class QStackedWidget;
class TaskListPanel;

// Which of week / month / year to show next to the days.
struct SideSections {
    bool week = true;
    bool month = true;
    bool year = true;
};

// Narrow layouts (left, right, floating): Day / Week / Month / Year tabs
// over a single task list. The Day tab can also show the chosen
// week / month / year lists underneath.
class CompactView : public QWidget {
    Q_OBJECT
public:
    CompactView(TaskStore *store, QSettings *settings, QWidget *parent = nullptr);
    void dayChanged(const QDate &oldToday);
    void refresh() { showPeriod(); } // e.g. after the calendar region changes
    void setSideSections(const SideSections &s);

private:
    void setScope(Scope scope);
    void step(int direction);
    void showPeriod();

    QSettings *m_settings;
    Scope m_scope = Scope::Day;
    QDate m_date = QDate::currentDate();
    SideSections m_sections;
    QPushButton *m_scopeButtons[4] = {};
    QLabel *m_big = nullptr;
    QLabel *m_sub = nullptr;
    QPushButton *m_todayButton = nullptr;
    TaskListPanel *m_panel = nullptr;
    TaskListPanel *m_week = nullptr;
    TaskListPanel *m_month = nullptr;
    TaskListPanel *m_year = nullptr;
};

// Wide layouts (full screen, top, bottom). Pages:
//   Days  - every day of the week as a column, plus the chosen week/month/year lists
//   Month - calendar grid with each day's tasks, plus the month's goals
//   Week, Year - one large list each
class BoardView : public QWidget {
    Q_OBJECT
public:
    BoardView(TaskStore *store, QSettings *settings, QWidget *parent = nullptr);
    void dayChanged(const QDate &oldToday);
    void refresh() { showPeriod(); } // e.g. after the calendar region changes
    void setSideSections(const SideSections &s);
    // Short bars (top, bottom): week/month/year side by side instead of stacked.
    void setShort(bool isShort);

private:
    enum class Page { Days, Week, Month, Year };

    void setPage(Page page);
    Scope pageScope() const;
    void step(int direction);
    void showPeriod();

    QSettings *m_settings;
    Page m_page = Page::Days;
    QDate m_date = QDate::currentDate();
    QLabel *m_big = nullptr;
    QLabel *m_sub = nullptr;
    QPushButton *m_tabs[4] = {};
    QPushButton *m_todayButton = nullptr;
    QStackedWidget *m_pages = nullptr;

    // Days page
    QWidget *m_daysPage = nullptr;
    TaskListPanel *m_days[7] = {};
    TaskListPanel *m_week = nullptr;
    TaskListPanel *m_month = nullptr;
    TaskListPanel *m_year = nullptr;
    QHBoxLayout *m_body = nullptr;
    QBoxLayout *m_sideLayout = nullptr;
    QFrame *m_side = nullptr;

    // Month page: calendar grid + the month's own goals
    QWidget *m_monthPage = nullptr;
    class MonthGrid *m_grid = nullptr;
    TaskListPanel *m_monthGoals = nullptr;

    // Week / Year page
    QWidget *m_listPage = nullptr;
    TaskListPanel *m_bigList = nullptr;
};
