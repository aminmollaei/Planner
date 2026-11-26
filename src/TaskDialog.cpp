// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Planner contributors

#include "TaskDialog.h"

#include "Theme.h"

#include <QGuiApplication>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScreen>
#include <QVBoxLayout>

TaskDialog::TaskDialog(QWidget *parent, const QString &context, bool editing, const QString &text)
    : QDialog(parent, Qt::Dialog | Qt::FramelessWindowHint)
{
    setModal(true);
    setFixedWidth(460);

    auto *lay = new QVBoxLayout(this);
    lay->setContentsMargins(28, 24, 28, 22);
    lay->setSpacing(0);

    auto *ctx = new QLabel(context);
    ctx->setFont(Theme::caps());
    ctx->setProperty("role", "muted");
    lay->addWidget(ctx);
    lay->addSpacing(6);

    auto *title = new QLabel(editing ? tr("Edit task") : tr("New task"));
    title->setFont(Theme::serif(18));
    lay->addWidget(title);
    lay->addSpacing(16);

    m_edit = new QPlainTextEdit;
    m_edit->setPlainText(text);
    m_edit->setPlaceholderText(tr("What needs to be done?"));
    m_edit->setTabChangesFocus(true);
    m_edit->setFixedHeight(130);
    m_edit->installEventFilter(this);
    lay->addWidget(m_edit);
    lay->addSpacing(8);

    auto *hint = new QLabel(tr("Enter to save  ·  Shift+Enter for a new line"));
    hint->setProperty("role", "muted");
    QFont hf = hint->font();
    hf.setPointSizeF(hf.pointSizeF() - 1);
    hint->setFont(hf);
    lay->addWidget(hint);
    lay->addSpacing(18);

    auto *buttons = new QHBoxLayout;
    buttons->setSpacing(8);
    if (editing) {
        auto *del = new QPushButton(tr("Delete task"));
        del->setObjectName("danger");
        del->setCursor(Qt::PointingHandCursor);
        connect(del, &QPushButton::clicked, this, [this] {
            m_deleted = true;
            accept();
        });
        buttons->addWidget(del);
    }
    buttons->addStretch();
    auto *cancel = new QPushButton(tr("Cancel"));
    cancel->setCursor(Qt::PointingHandCursor);
    m_save = new QPushButton(editing ? tr("Save") : tr("Add task"));
    m_save->setObjectName("primary");
    m_save->setCursor(Qt::PointingHandCursor);
    buttons->addWidget(cancel);
    buttons->addWidget(m_save);
    lay->addLayout(buttons);

    for (QLabel *l : {ctx, title, hint})
        Theme::markStart(l);

    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(m_save, &QPushButton::clicked, this, &QDialog::accept);
    auto updateSave = [this] { m_save->setEnabled(!m_edit->toPlainText().trimmed().isEmpty()); };
    connect(m_edit, &QPlainTextEdit::textChanged, this, updateSave);
    updateSave();
}

TaskDialog::Result TaskDialog::run(QWidget *parent, const QString &context, bool editing, QString &text)
{
    TaskDialog dlg(parent, context, editing, text);
    if (dlg.exec() != QDialog::Accepted)
        return Cancelled;
    if (dlg.m_deleted)
        return Deleted;
    text = dlg.m_edit->toPlainText().trimmed();
    return Saved;
}

bool TaskDialog::eventFilter(QObject *obj, QEvent *e)
{
    if (obj == m_edit && e->type() == QEvent::KeyPress) {
        auto *ke = static_cast<QKeyEvent *>(e);
        const bool enter = ke->key() == Qt::Key_Return || ke->key() == Qt::Key_Enter;
        if (enter && !(ke->modifiers() & Qt::ShiftModifier)) {
            if (m_save->isEnabled())
                accept();
            return true;
        }
    }
    return QDialog::eventFilter(obj, e);
}

void TaskDialog::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.fillRect(rect(), Theme::paper());
    p.setPen(QColor(36, 34, 31, 60));
    p.drawRect(rect().adjusted(0, 0, -1, -1));
}

void TaskDialog::showEvent(QShowEvent *e)
{
    QDialog::showEvent(e);
    Theme::setRoundedCorners(this, true);

    // Centre over the planner, kept fully on screen.
    const QRect anchor = parentWidget() ? parentWidget()->window()->geometry() : QRect();
    QScreen *s = parentWidget() ? parentWidget()->screen() : QGuiApplication::primaryScreen();
    const QRect avail = s->availableGeometry();
    QRect r(QPoint(0, 0), size());
    r.moveCenter(anchor.isValid() ? anchor.center() : avail.center());
    r.moveLeft(qBound(avail.left() + 8, r.left(), avail.right() - r.width() - 8));
    r.moveTop(qBound(avail.top() + 8, r.top(), avail.bottom() - r.height() - 8));
    move(r.topLeft());

    activateWindow();
    m_edit->setFocus();
    m_edit->moveCursor(QTextCursor::End);
}
