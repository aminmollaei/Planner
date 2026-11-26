// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Planner contributors

#pragma once

#include <QDialog>

class QPlainTextEdit;
class QPushButton;

// Popup for writing or editing a task, with room for long text.
// Enter saves, Shift+Enter adds a new line, Esc cancels.
class TaskDialog : public QDialog {
    Q_OBJECT
public:
    enum Result { Cancelled, Saved, Deleted };

    // context: the period, e.g. "Thursday - 26 November". text: in = current, out = saved.
    static Result run(QWidget *parent, const QString &context, bool editing, QString &text);

protected:
    bool eventFilter(QObject *obj, QEvent *e) override;
    void paintEvent(QPaintEvent *e) override;
    void showEvent(QShowEvent *e) override;

private:
    TaskDialog(QWidget *parent, const QString &context, bool editing, const QString &text);

    QPlainTextEdit *m_edit = nullptr;
    QPushButton *m_save = nullptr;
    bool m_deleted = false;
};
