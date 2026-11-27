// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Planner contributors

#pragma once

#include <QDate>
#include <QList>
#include <QObject>
#include <QString>

enum class Scope { Day, Week, Month, Year };

struct Task {
    QString id;
    QString title;
    bool done = false;
    Scope scope = Scope::Day;
    QString key;      // day/week: "2026-11-26" (week = its first day), month: "2026-11", year: "2026"
    qint64 created = 0;
};

// Keeps all tasks in one JSON file and saves after every change.
class TaskStore : public QObject {
    Q_OBJECT
public:
    explicit TaskStore(const QString &filePath, QObject *parent = nullptr);

    static QString keyFor(Scope scope, const QDate &date);
    static QDate shift(Scope scope, const QDate &date, int steps);
    static QDate weekStart(const QDate &date); // uses the system locale's first weekday
    static QString periodLabel(Scope scope, const QDate &date);

    const QList<Task> &allTasks() const { return m_tasks; }
    QList<Task> tasksFor(Scope scope, const QString &key) const;
    int openCount(Scope scope, const QString &key) const;

    void add(Scope scope, const QString &key, const QString &title);
    void setDone(const QString &id, bool done);
    void rename(const QString &id, const QString &title);
    void moveTo(const QString &id, const QString &key);
    void remove(const QString &id);

    // After the first day of the week changes (calendar region), move each week
    // task to the week that now contains its old week's middle.
    void rekeyWeeks();

signals:
    void changed();

private:
    Task *find(const QString &id);
    void load();
    void save();

    QString m_path;
    QList<Task> m_tasks;
};
