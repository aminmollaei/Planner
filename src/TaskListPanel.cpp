// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Planner contributors

#include "TaskListPanel.h"

#include "TaskDialog.h"
#include "Theme.h"

#include <QContextMenuEvent>
#include <QCoreApplication>
#include <QCursor>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QListWidget>
#include <QLocale>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QStyle>
#include <QStyledItemDelegate>
#include <QTextOption>
#include <QTimer>
#include <QVBoxLayout>

namespace {

constexpr int IdRole = Qt::UserRole;

// Row geometry
constexpr int PadX = 4;
constexpr int PadY = 8;
constexpr int Box = 15;
constexpr int TextLeft = PadX + Box + 10;

// r: the visible row rect. Right-to-left puts the box on the right.
QRectF boxRect(const QRect &r, const QFontMetrics &fm, bool rtl)
{
    const qreal x = rtl ? r.right() + 1 - PadX - Box : r.left() + PadX;
    return QRectF(x, r.top() + PadY + (fm.height() - Box) / 2.0, Box, Box);
}

QRect textRect(const QRect &r, bool rtl)
{
    return rtl ? QRect(QPoint(r.left() + PadX, r.top() + PadY), QPoint(r.right() - TextLeft, r.bottom() - PadY))
               : QRect(QPoint(r.left() + TextLeft, r.top() + PadY), QPoint(r.right() - PadX, r.bottom() - PadY));
}

// Draws a task as an ink check box, wrapped text and a ruled line underneath.
class TaskDelegate : public QStyledItemDelegate {
public:
    explicit TaskDelegate(QListWidget *view) : QStyledItemDelegate(view), m_view(view) {}

    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        const int width = m_view->viewport()->width();
        const QFontMetrics fm(option.font);
        const int textWidth = qMax(40, width - TextLeft - PadX);
        const QRect br = fm.boundingRect(QRect(0, 0, textWidth, 100000), Qt::TextWordWrap,
                                         index.data(Qt::DisplayRole).toString());
        return QSize(width, qMax(br.height(), fm.height()) + 2 * PadY);
    }

    void paint(QPainter *p, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        // Each row follows its own language: a Persian task has its box on the right.
        const QString text = index.data(Qt::DisplayRole).toString();
        const bool rtl = Theme::textDirection(text, option.direction) == Qt::RightToLeft;
        // The row may be wider than what is visible; work in the visible part.
        QRect r = option.rect;
        r.setRight(qMin(r.right(), m_view->viewport()->width() - 1));

        if (option.state & QStyle::State_Selected)
            p->fillRect(r, QColor(180, 83, 42, 20));
        else if (option.state & QStyle::State_MouseOver)
            p->fillRect(r, QColor(36, 34, 31, 8));

        const bool done = index.data(Qt::CheckStateRole).toInt() == Qt::Checked;
        const QFontMetrics fm(option.font);
        const QRectF box = boxRect(r, fm, rtl);
        if (done) {
            p->setPen(Qt::NoPen);
            p->setBrush(Theme::muted());
            p->drawRoundedRect(box, 3, 3);
            QPen tick(Theme::paper(), 1.7);
            tick.setCapStyle(Qt::RoundCap);
            tick.setJoinStyle(Qt::RoundJoin);
            p->setPen(tick);
            p->setBrush(Qt::NoBrush);
            QPainterPath path;
            path.moveTo(box.left() + 3.6, box.center().y() + 0.3);
            path.lineTo(box.left() + 6.4, box.bottom() - 3.8);
            path.lineTo(box.right() - 3.4, box.top() + 4.0);
            p->drawPath(path);
        } else {
            p->setPen(QPen(Theme::ink(), 1.2));
            p->setBrush(Qt::NoBrush);
            p->drawRoundedRect(box.adjusted(0.6, 0.6, -0.6, -0.6), 3, 3);
        }

        QTextOption opt(Qt::AlignTop | Qt::AlignAbsolute | (rtl ? Qt::AlignRight : Qt::AlignLeft));
        opt.setWrapMode(QTextOption::WordWrap);
        opt.setTextDirection(rtl ? Qt::RightToLeft : Qt::LeftToRight);
        QFont f = option.font;
        f.setStrikeOut(done);
        p->setFont(f);
        p->setPen(done ? Theme::muted() : Theme::ink());
        p->drawText(QRectF(textRect(r, rtl)), text, opt);

        p->setPen(QPen(Theme::rule(), 1));
        p->drawLine(r.left(), r.bottom(), r.right(), r.bottom());
        p->restore();
    }

    bool editorEvent(QEvent *e, QAbstractItemModel *model, const QStyleOptionViewItem &option,
                     const QModelIndex &index) override
    {
        if (e->type() == QEvent::MouseButtonRelease || e->type() == QEvent::MouseButtonDblClick) {
            auto *me = static_cast<QMouseEvent *>(e);
            QRect r = option.rect;
            r.setRight(qMin(r.right(), m_view->viewport()->width() - 1));
            const bool rtl = Theme::textDirection(index.data(Qt::DisplayRole).toString(), option.direction)
                             == Qt::RightToLeft;
            const QRectF hit = boxRect(r, QFontMetrics(option.font), rtl).adjusted(-5, -5, 5, 5);
            if (hit.contains(me->position())) {
                if (e->type() == QEvent::MouseButtonRelease) {
                    const bool done = index.data(Qt::CheckStateRole).toInt() == Qt::Checked;
                    model->setData(index, done ? Qt::Unchecked : Qt::Checked, Qt::CheckStateRole);
                }
                return true;
            }
        }
        return QStyledItemDelegate::editorEvent(e, model, option, index);
    }

private:
    QListWidget *m_view;
};

QString nextLabel(Scope s)
{
    switch (s) {
    case Scope::Day: return QObject::tr("Move to next day");
    case Scope::Week: return QObject::tr("Move to next week");
    case Scope::Month: return QObject::tr("Move to next month");
    case Scope::Year: return QObject::tr("Move to next year");
    }
    return {};
}

} // namespace

TaskListPanel::TaskListPanel(TaskStore *store, Variant variant, QWidget *parent)
    : QFrame(parent), m_store(store), m_variant(variant), m_date(QDate::currentDate())
{
    setObjectName(variant == Variant::Column ? "column" : variant == Variant::Section ? "section" : "plain");
    setProperty("today", false);
    setProperty("weekend", false);

    auto *lay = new QVBoxLayout(this);
    switch (variant) {
    case Variant::Plain: lay->setContentsMargins(0, 0, 0, 0); break;
    case Variant::Column: lay->setContentsMargins(14, 12, 12, 6); break;
    case Variant::Section: lay->setContentsMargins(18, 16, 16, 8); break;
    }
    lay->setSpacing(4);

    // Heading: big serif number + small capitals, e.g. "26  THURSDAY".
    m_head = new QWidget;
    auto *head = new QHBoxLayout(m_head);
    head->setContentsMargins(0, 0, 0, 6);
    head->setSpacing(8);
    m_num = new QLabel;
    m_num->setObjectName("headNum");
    m_num->setFont(Theme::serif(19));
    m_caps = new QLabel;
    m_caps->setObjectName("headCaps");
    m_caps->setFont(Theme::caps());
    m_caps->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    Theme::markStart(m_caps);
    head->addWidget(m_num, 0, Qt::AlignBaseline);
    head->addWidget(m_caps, 1, Qt::AlignBaseline);
    m_head->setVisible(variant != Variant::Plain);
    lay->addWidget(m_head);

    m_list = new QListWidget;
    m_list->setItemDelegate(new TaskDelegate(m_list));
    m_list->setContextMenuPolicy(Qt::CustomContextMenu);
    m_list->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_list->setResizeMode(QListView::Adjust);
    m_list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list->setMouseTracking(true);
    m_list->viewport()->setAttribute(Qt::WA_Hover);
    m_list->setMinimumHeight(24);
    m_list->installEventFilter(this);
    m_list->viewport()->installEventFilter(this);
    connect(m_list, &QListWidget::itemChanged, this, &TaskListPanel::onItemChanged);
    connect(m_list, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *item) {
        // Double-clicking the check box itself is not an edit.
        const int x = m_list->viewport()->mapFromGlobal(QCursor::pos()).x();
        const bool rtl = Theme::textDirection(item->text(), layoutDirection()) == Qt::RightToLeft;
        const bool onBox = rtl ? x > m_list->viewport()->width() - TextLeft + 4 : x < TextLeft - 4;
        if (!onBox)
            openEditDialog(item);
    });
    connect(m_list, &QListWidget::customContextMenuRequested, this, &TaskListPanel::showContextMenu);
    lay->addWidget(m_list, 1);

    auto *bottom = new QHBoxLayout;
    bottom->setSpacing(6);
    m_add = new QPushButton(tr("+  Add task"));
    m_add->setObjectName("add");
    m_add->setCursor(Qt::PointingHandCursor);
    connect(m_add, &QPushButton::clicked, this, &TaskListPanel::openAddDialog);
    m_summary = new QLabel;
    m_summary->setProperty("role", "muted");
    m_summary->hide();
    bottom->addWidget(m_add);
    bottom->addStretch();
    bottom->addWidget(m_summary);
    lay->addLayout(bottom);

    // Queued so the list is never rebuilt while one of its own signals is running.
    connect(m_store, &TaskStore::changed, this, &TaskListPanel::refresh, Qt::QueuedConnection);
}

void TaskListPanel::setPeriod(Scope scope, const QDate &date)
{
    m_scope = scope;
    m_date = date;
    refresh();
}

void TaskListPanel::setHeading(const QString &number, const QString &caps)
{
    m_num->setText(number);
    m_num->setVisible(!number.isEmpty());
    m_caps->setText(caps);
}

void TaskListPanel::setFlag(const char *name, bool on)
{
    if (property(name).toBool() == on)
        return;
    setProperty(name, on);
    // Re-apply the style sheet to this panel and its heading labels.
    for (QWidget *w : {static_cast<QWidget *>(this), static_cast<QWidget *>(m_num), static_cast<QWidget *>(m_caps)}) {
        style()->unpolish(w);
        style()->polish(w);
        w->update();
    }
}

void TaskListPanel::setSummaryVisible(bool visible)
{
    m_summary->setVisible(visible);
}

QString TaskListPanel::contextLabel() const
{
    const QLocale loc;
    switch (m_scope) {
    case Scope::Day: return loc.toString(m_date, QStringLiteral("dddd  ·  d MMMM"));
    case Scope::Week: return tr("Week of %1").arg(loc.toString(TaskStore::weekStart(m_date), QStringLiteral("d MMMM")));
    case Scope::Month: return loc.toString(m_date, QStringLiteral("MMMM yyyy"));
    case Scope::Year: return loc.toString(m_date, QStringLiteral("yyyy"));
    }
    return {};
}

void TaskListPanel::refresh()
{
    m_refreshing = true;

    const QString selectedId = m_list->currentItem() ? m_list->currentItem()->data(IdRole).toString() : QString();
    m_list->clear();

    const QList<Task> tasks = m_store->tasksFor(m_scope, TaskStore::keyFor(m_scope, m_date));
    int done = 0;
    for (const Task &t : tasks) {
        auto *item = new QListWidgetItem(t.title);
        item->setData(IdRole, t.id);
        item->setData(Qt::CheckStateRole, t.done ? Qt::Checked : Qt::Unchecked);
        item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
        m_list->addItem(item);
        if (t.done)
            ++done;
        if (t.id == selectedId)
            m_list->setCurrentItem(item);
    }

    m_summary->setText(tasks.isEmpty() ? tr("Nothing planned yet") : tr("%1 of %2 done").arg(done).arg(tasks.size()));
    m_refreshing = false;
}

void TaskListPanel::openAddDialog()
{
    QString text;
    if (TaskDialog::run(this, contextLabel(), false, text) == TaskDialog::Saved)
        m_store->add(m_scope, TaskStore::keyFor(m_scope, m_date), text);
}

void TaskListPanel::openEditDialog(QListWidgetItem *item)
{
    // Read everything first: the list may be rebuilt while the popup is open.
    const QString id = item->data(IdRole).toString();
    QString text = item->text();
    switch (TaskDialog::run(this, contextLabel(), true, text)) {
    case TaskDialog::Saved: m_store->rename(id, text); break;
    case TaskDialog::Deleted: m_store->remove(id); break;
    case TaskDialog::Cancelled: break;
    }
}

void TaskListPanel::onItemChanged(QListWidgetItem *item)
{
    if (m_refreshing)
        return;
    m_store->setDone(item->data(IdRole).toString(), item->data(Qt::CheckStateRole).toInt() == Qt::Checked);
}

void TaskListPanel::showContextMenu(const QPoint &pos)
{
    QListWidgetItem *item = m_list->itemAt(pos);
    if (!item) {
        // Empty space: show the planner's own menu (layouts, exit).
        const QPoint global = m_list->viewport()->mapToGlobal(pos);
        QContextMenuEvent ev(QContextMenuEvent::Mouse, window()->mapFromGlobal(global), global);
        QCoreApplication::sendEvent(window(), &ev);
        return;
    }
    const QString id = item->data(IdRole).toString();

    QMenu menu(this);
    QAction *edit = menu.addAction(tr("Edit…"));
    QAction *move = menu.addAction(nextLabel(m_scope));
    menu.addSeparator();
    QAction *del = menu.addAction(tr("Delete"));

    QAction *chosen = menu.exec(m_list->viewport()->mapToGlobal(pos));
    if (chosen == edit)
        openEditDialog(item);
    else if (chosen == move)
        m_store->moveTo(id, TaskStore::keyFor(m_scope, TaskStore::shift(m_scope, m_date, 1)));
    else if (chosen == del)
        m_store->remove(id);
}

bool TaskListPanel::eventFilter(QObject *obj, QEvent *e)
{
    // Row heights depend on the width (text wraps), so measure again after a resize.
    if (obj == m_list->viewport() && e->type() == QEvent::Resize)
        QTimer::singleShot(0, m_list, [list = m_list] { list->doItemsLayout(); });

    if (obj == m_list && e->type() == QEvent::KeyPress && m_list->currentItem()) {
        auto *ke = static_cast<QKeyEvent *>(e);
        if (ke->key() == Qt::Key_Delete) {
            m_store->remove(m_list->currentItem()->data(IdRole).toString());
            return true;
        }
        if (ke->key() == Qt::Key_Return || ke->key() == Qt::Key_Enter || ke->key() == Qt::Key_F2) {
            openEditDialog(m_list->currentItem());
            return true;
        }
    }
    return QFrame::eventFilter(obj, e);
}
