// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Planner contributors

#include "Views.h"

#include "MonthGrid.h"
#include "TaskListPanel.h"
#include "Theme.h"

#include <QButtonGroup>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QPushButton>
#include <QSettings>
#include <QStackedWidget>
#include <QStyle>
#include <QVBoxLayout>

#include <functional>

namespace {

QFrame *hRule()
{
    auto *f = new QFrame;
    f->setObjectName("rule");
    f->setFixedHeight(1);
    return f;
}

QPushButton *linkButton(const QString &text, const QString &tip = {})
{
    auto *b = new QPushButton(text);
    b->setCursor(Qt::PointingHandCursor);
    b->setToolTip(tip);
    return b;
}

// Underlined text tabs; returns the buttons in order.
QList<QPushButton *> addTabs(QHBoxLayout *row, QObject *owner, const QStringList &names,
                             const std::function<void(int)> &onClick)
{
    auto *group = new QButtonGroup(owner);
    QList<QPushButton *> out;
    for (int i = 0; i < names.size(); ++i) {
        auto *b = linkButton(names[i]);
        b->setObjectName("tab");
        b->setCheckable(true);
        group->addButton(b, i);
        row->addWidget(b);
        out.append(b);
    }
    QObject::connect(group, &QButtonGroup::idClicked, owner, onClick);
    return out;
}

// ‹  Today  ›
void addNav(QHBoxLayout *row, QObject *owner, QPushButton *&today,
            const std::function<void(int)> &step, const std::function<void()> &goToday)
{
    auto *prev = linkButton(QStringLiteral("‹"), QObject::tr("Previous"));
    auto *next = linkButton(QStringLiteral("›"), QObject::tr("Next"));
    for (QPushButton *b : {prev, next})
        b->setFont(Theme::serif(16));
    today = linkButton(QObject::tr("Today"));
    row->addWidget(prev);
    row->addWidget(today);
    row->addWidget(next);
    QObject::connect(prev, &QPushButton::clicked, owner, [step] { step(-1); });
    QObject::connect(next, &QPushButton::clicked, owner, [step] { step(1); });
    QObject::connect(today, &QPushButton::clicked, owner, goToday);
}

QLabel *mutedLabel()
{
    auto *l = new QLabel;
    l->setProperty("role", "muted");
    l->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    Theme::markStart(l);
    return l;
}

void repolish(QWidget *w)
{
    w->style()->unpolish(w);
    w->style()->polish(w);
    w->update();
}

// Fills the week / month / year headings and periods for the date being viewed.
void showSections(TaskListPanel *week, TaskListPanel *month, TaskListPanel *year, const QDate &date)
{
    const QLocale loc;
    const QDate today = QDate::currentDate();
    const bool thisWeek = TaskStore::weekStart(date) == TaskStore::weekStart(today);
    week->setPeriod(Scope::Week, date);
    week->setHeading(QString(), thisWeek ? QObject::tr("This week")
                                         : QObject::tr("Week of %1").arg(loc.toString(TaskStore::weekStart(date), QStringLiteral("d MMM"))));
    month->setPeriod(Scope::Month, date);
    month->setHeading(QString(), loc.toString(date, QStringLiteral("MMMM")));
    year->setPeriod(Scope::Year, date);
    year->setHeading(QString(), loc.toString(date, QStringLiteral("yyyy")));
}

void fillTitles(QLabel *big, QLabel *sub, Scope scope, const QDate &date)
{
    const QLocale loc;
    const QDate today = QDate::currentDate();
    const bool current = TaskStore::keyFor(scope, date) == TaskStore::keyFor(scope, today);
    switch (scope) {
    case Scope::Day:
        big->setText(loc.toString(date, QStringLiteral("dddd")));
        sub->setText(loc.toString(date, QStringLiteral("d MMMM yyyy")));
        break;
    case Scope::Week:
        big->setText(current ? QObject::tr("This week")
                             : QObject::tr("Week of %1").arg(loc.toString(TaskStore::weekStart(date), QStringLiteral("d MMM"))));
        sub->setText(TaskStore::periodLabel(Scope::Week, date));
        break;
    case Scope::Month:
        big->setText(loc.toString(date, QStringLiteral("MMMM")));
        sub->setText(loc.toString(date, QStringLiteral("yyyy")));
        break;
    case Scope::Year:
        big->setText(loc.toString(date, QStringLiteral("yyyy")));
        sub->setText(current ? QObject::tr("This year") : QString());
        break;
    }
}

} // namespace

// ---------------------------------------------------------------- CompactView

CompactView::CompactView(TaskStore *store, QSettings *settings, QWidget *parent)
    : QWidget(parent), m_settings(settings)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // Day  Week  Month  Year
    auto *tabs = new QHBoxLayout;
    tabs->setSpacing(0);
    const QList<QPushButton *> buttons = addTabs(tabs, this, {tr("Day"), tr("Week"), tr("Month"), tr("Year")},
                                                 [this](int id) { setScope(static_cast<Scope>(id)); });
    for (int i = 0; i < 4; ++i)
        m_scopeButtons[i] = buttons[i];
    tabs->addStretch();
    root->addLayout(tabs);
    root->addSpacing(22);

    // Thursday                                 ‹ Today ›
    // 26 November 2026
    auto *titleRow = new QHBoxLayout;
    titleRow->setSpacing(0);
    auto *titles = new QVBoxLayout;
    titles->setSpacing(2);
    m_big = new QLabel;
    m_big->setFont(Theme::serif(24));
    m_big->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    Theme::markStart(m_big);
    m_sub = mutedLabel();
    titles->addWidget(m_big);
    titles->addWidget(m_sub);
    titleRow->addLayout(titles, 1);
    auto *nav = new QHBoxLayout;
    nav->setSpacing(0);
    addNav(nav, this, m_todayButton, [this](int d) { step(d); },
           [this] { m_date = QDate::currentDate(); showPeriod(); });
    titleRow->addLayout(nav);
    titleRow->setAlignment(nav, Qt::AlignTop);
    root->addLayout(titleRow);
    root->addSpacing(16);
    root->addWidget(hRule());

    m_panel = new TaskListPanel(store, TaskListPanel::Variant::Plain);
    m_panel->setSummaryVisible(true);
    root->addWidget(m_panel, 2);

    // Optional week / month / year lists under the Day tab.
    m_week = new TaskListPanel(store, TaskListPanel::Variant::Section);
    m_month = new TaskListPanel(store, TaskListPanel::Variant::Section);
    m_year = new TaskListPanel(store, TaskListPanel::Variant::Section);
    for (TaskListPanel *p : {m_week, m_month, m_year}) {
        p->layout()->setContentsMargins(0, 14, 0, 4);
        p->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Ignored);
        root->addWidget(hRule());
        root->addWidget(p, 1);
    }

    setScope(static_cast<Scope>(qBound(0, m_settings->value("view/scope", 0).toInt(), 3)));
}

void CompactView::setSideSections(const SideSections &s)
{
    m_sections = s;
    showPeriod();
}

void CompactView::setScope(Scope scope)
{
    m_scope = scope;
    m_scopeButtons[static_cast<int>(scope)]->setChecked(true);
    m_settings->setValue("view/scope", static_cast<int>(scope));
    showPeriod();
}

void CompactView::step(int direction)
{
    m_date = TaskStore::shift(m_scope, m_date, direction);
    showPeriod();
}

void CompactView::showPeriod()
{
    fillTitles(m_big, m_sub, m_scope, m_date);
    m_todayButton->setEnabled(TaskStore::keyFor(m_scope, m_date) != TaskStore::keyFor(m_scope, QDate::currentDate()));
    m_panel->setPeriod(m_scope, m_date);

    const bool day = m_scope == Scope::Day;
    m_week->setVisible(day && m_sections.week);
    m_month->setVisible(day && m_sections.month);
    m_year->setVisible(day && m_sections.year);
    // Each section has a rule above it; show it with the section.
    auto *lay = static_cast<QVBoxLayout *>(layout());
    for (TaskListPanel *p : {m_week, m_month, m_year}) {
        const int i = lay->indexOf(p);
        if (QWidget *rule = lay->itemAt(i - 1)->widget())
            rule->setVisible(p->isVisibleTo(this));
    }
    if (day)
        showSections(m_week, m_month, m_year, m_date);
}

void CompactView::dayChanged(const QDate &oldToday)
{
    // If the view was on the current period, follow it into the new one.
    if (TaskStore::keyFor(m_scope, m_date) == TaskStore::keyFor(m_scope, oldToday))
        m_date = QDate::currentDate();
    showPeriod();
}

// ------------------------------------------------------------------ BoardView

BoardView::BoardView(TaskStore *store, QSettings *settings, QWidget *parent)
    : QWidget(parent), m_settings(settings)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // November 2026   22 - 28 November 2026        Days Week Month Year    ‹ Today ›
    auto *header = new QHBoxLayout;
    header->setSpacing(0);
    m_big = new QLabel;
    m_big->setFont(Theme::serif(26));
    m_sub = mutedLabel();
    header->addWidget(m_big, 0, Qt::AlignBaseline);
    header->addSpacing(16);
    header->addWidget(m_sub, 1, Qt::AlignBaseline);
    const QList<QPushButton *> tabs = addTabs(header, this, {tr("Days"), tr("Week"), tr("Month"), tr("Year")},
                                              [this](int id) { setPage(static_cast<Page>(id)); });
    for (int i = 0; i < 4; ++i) {
        m_tabs[i] = tabs[i];
        header->setAlignment(tabs[i], Qt::AlignBaseline);
    }
    header->addSpacing(20);
    addNav(header, this, m_todayButton, [this](int d) { step(d); },
           [this] { m_date = QDate::currentDate(); showPeriod(); });
    root->addLayout(header);
    root->addSpacing(14);
    root->addWidget(hRule());

    m_pages = new QStackedWidget;
    root->addWidget(m_pages, 1);

    // --- Days page
    m_daysPage = new QWidget;
    m_body = new QHBoxLayout(m_daysPage);
    m_body->setContentsMargins(0, 0, 0, 0);
    m_body->setSpacing(0);
    for (TaskListPanel *&day : m_days) {
        day = new TaskListPanel(store, TaskListPanel::Variant::Column);
        // Ignored width + equal stretch makes the columns share the width evenly.
        day->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        m_body->addWidget(day, 10);
    }
    m_side = new QFrame;
    m_side->setObjectName("side");
    m_side->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    m_sideLayout = new QVBoxLayout(m_side);
    m_sideLayout->setContentsMargins(0, 0, 0, 0);
    m_sideLayout->setSpacing(0);
    m_week = new TaskListPanel(store, TaskListPanel::Variant::Section);
    m_month = new TaskListPanel(store, TaskListPanel::Variant::Section);
    m_year = new TaskListPanel(store, TaskListPanel::Variant::Section);
    for (TaskListPanel *p : {m_week, m_month, m_year})
        m_sideLayout->addWidget(p, 1);
    m_body->addWidget(m_side, 15);
    m_pages->addWidget(m_daysPage);

    // --- Month page: calendar grid, with the month's own goals beside it
    m_monthPage = new QWidget;
    auto *monthRow = new QHBoxLayout(m_monthPage);
    monthRow->setContentsMargins(0, 0, 0, 0);
    monthRow->setSpacing(0);
    m_grid = new MonthGrid(store);
    m_grid->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
    connect(m_grid, &MonthGrid::openWeek, this, [this](const QDate &day) {
        m_date = day;
        setPage(Page::Days);
    });
    auto *goalsFrame = new QFrame;
    goalsFrame->setObjectName("side");
    goalsFrame->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    auto *goalsLay = new QVBoxLayout(goalsFrame);
    goalsLay->setContentsMargins(0, 0, 0, 0);
    m_monthGoals = new TaskListPanel(store, TaskListPanel::Variant::Section);
    m_monthGoals->setSummaryVisible(true);
    goalsLay->addWidget(m_monthGoals);
    monthRow->addWidget(m_grid, 7);
    monthRow->addWidget(goalsFrame, 2);
    m_pages->addWidget(m_monthPage);

    // --- Week / Year page: one large list in a readable-width column
    m_listPage = new QWidget;
    auto *listRow = new QHBoxLayout(m_listPage);
    listRow->setContentsMargins(0, 18, 0, 0);
    m_bigList = new TaskListPanel(store, TaskListPanel::Variant::Plain);
    m_bigList->setSummaryVisible(true);
    m_bigList->setMaximumWidth(880);
    listRow->addStretch(1);
    listRow->addWidget(m_bigList, 6);
    listRow->addStretch(1);
    m_pages->addWidget(m_listPage);

    setShort(false);
    setPage(static_cast<Page>(qBound(0, m_settings->value("view/boardPage", 0).toInt(), 3)));
}

void BoardView::setSideSections(const SideSections &s)
{
    m_week->setVisible(s.week);
    m_month->setVisible(s.month);
    m_year->setVisible(s.year);
    m_side->setVisible(s.week || s.month || s.year);
}

void BoardView::setShort(bool isShort)
{
    m_big->setFont(Theme::serif(isShort ? 19 : 26));
    m_sideLayout->setDirection(isShort ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom);
    m_body->setStretchFactor(m_side, isShort ? 30 : 15);
    for (TaskListPanel *p : {m_week, m_month, m_year}) {
        if (isShort)
            p->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        else
            p->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Ignored);
    }
    m_side->setProperty("row", isShort);
    for (QWidget *w : {static_cast<QWidget *>(m_side), static_cast<QWidget *>(m_week),
                       static_cast<QWidget *>(m_month), static_cast<QWidget *>(m_year)})
        repolish(w);
}

void BoardView::setPage(Page page)
{
    m_page = page;
    m_tabs[static_cast<int>(page)]->setChecked(true);
    m_settings->setValue("view/boardPage", static_cast<int>(page));
    m_pages->setCurrentWidget(page == Page::Days ? m_daysPage : page == Page::Month ? m_monthPage : m_listPage);
    showPeriod();
}

Scope BoardView::pageScope() const
{
    switch (m_page) {
    case Page::Days:
    case Page::Week: return Scope::Week;
    case Page::Month: return Scope::Month;
    case Page::Year: return Scope::Year;
    }
    return Scope::Week;
}

void BoardView::step(int direction)
{
    m_date = TaskStore::shift(pageScope(), m_date, direction);
    showPeriod();
}

void BoardView::showPeriod()
{
    const QLocale loc;
    const QDate today = QDate::currentDate();
    const Scope scope = pageScope();
    const bool current = TaskStore::keyFor(scope, m_date) == TaskStore::keyFor(scope, today);
    m_todayButton->setEnabled(!current);

    if (m_page == Page::Month) {
        fillTitles(m_big, m_sub, scope, m_date);
        m_grid->setMonth(m_date);
        m_monthGoals->setPeriod(Scope::Month, m_date);
        m_monthGoals->setHeading(QString(), tr("Goals for %1").arg(loc.toString(m_date, QStringLiteral("MMMM"))));
        return;
    }
    if (m_page != Page::Days) {
        fillTitles(m_big, m_sub, scope, m_date);
        m_bigList->setPeriod(scope, m_date);
        return;
    }

    const QDate weekStart = TaskStore::weekStart(m_date);
    // Month and year follow today while on the current week, else the week's first day.
    const QDate ref = current ? today : weekStart;
    m_big->setText(loc.toString(ref, QStringLiteral("MMMM yyyy")));
    m_sub->setText(TaskStore::periodLabel(Scope::Week, weekStart));

    const QList<Qt::DayOfWeek> workdays = loc.weekdays();
    for (int i = 0; i < 7; ++i) {
        const QDate d = weekStart.addDays(i);
        m_days[i]->setPeriod(Scope::Day, d);
        m_days[i]->setHeading(loc.toString(d.day()), loc.dayName(d.dayOfWeek(), QLocale::LongFormat));
        m_days[i]->setFlag("today", d == today);
        m_days[i]->setFlag("weekend", !workdays.contains(static_cast<Qt::DayOfWeek>(d.dayOfWeek())));
    }
    showSections(m_week, m_month, m_year, ref);
}

void BoardView::dayChanged(const QDate &oldToday)
{
    const Scope scope = pageScope();
    if (TaskStore::keyFor(scope, m_date) == TaskStore::keyFor(scope, oldToday))
        m_date = QDate::currentDate();
    showPeriod();
}
