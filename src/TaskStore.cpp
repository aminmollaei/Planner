// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Planner contributors

#include "TaskStore.h"

#include <QDateTime>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QSaveFile>
#include <QUuid>

namespace {

QString scopeName(Scope s)
{
    switch (s) {
    case Scope::Day: return QStringLiteral("day");
    case Scope::Week: return QStringLiteral("week");
    case Scope::Month: return QStringLiteral("month");
    case Scope::Year: return QStringLiteral("year");
    }
    return QStringLiteral("day");
}

Scope scopeFromName(const QString &name)
{
    if (name == QLatin1String("week")) return Scope::Week;
    if (name == QLatin1String("month")) return Scope::Month;
    if (name == QLatin1String("year")) return Scope::Year;
    return Scope::Day;
}

} // namespace

TaskStore::TaskStore(const QString &filePath, QObject *parent)
    : QObject(parent), m_path(filePath)
{
    load();
}

QString TaskStore::keyFor(Scope scope, const QDate &date)
{
    switch (scope) {
    case Scope::Day: return date.toString(QStringLiteral("yyyy-MM-dd"));
    case Scope::Week: return weekStart(date).toString(QStringLiteral("yyyy-MM-dd"));
    case Scope::Month: return date.toString(QStringLiteral("yyyy-MM"));
    case Scope::Year: return date.toString(QStringLiteral("yyyy"));
    }
    return {};
}

QDate TaskStore::weekStart(const QDate &date)
{
    const int first = QLocale().firstDayOfWeek();
    return date.addDays(-((date.dayOfWeek() - first + 7) % 7));
}

QString TaskStore::periodLabel(Scope scope, const QDate &date)
{
    const QLocale loc;
    switch (scope) {
    case Scope::Day: return loc.toString(date, QStringLiteral("dddd, d MMM yyyy"));
    case Scope::Week: {
        const QDate a = weekStart(date), b = a.addDays(6);
        if (a.year() != b.year())
            return loc.toString(a, QStringLiteral("d MMM yyyy")) + QStringLiteral(" – ") + loc.toString(b, QStringLiteral("d MMM yyyy"));
        if (a.month() != b.month())
            return loc.toString(a, QStringLiteral("d MMM")) + QStringLiteral(" – ") + loc.toString(b, QStringLiteral("d MMM yyyy"));
        return loc.toString(a.day()) + QStringLiteral(" – ") + loc.toString(b, QStringLiteral("d MMMM yyyy"));
    }
    case Scope::Month: return loc.toString(date, QStringLiteral("MMMM yyyy"));
    case Scope::Year: return loc.toString(date, QStringLiteral("yyyy"));
    }
    return {};
}

QDate TaskStore::shift(Scope scope, const QDate &date, int steps)
{
    switch (scope) {
    case Scope::Day: return date.addDays(steps);
    case Scope::Week: return date.addDays(7 * steps);
    case Scope::Month: return date.addMonths(steps);
    case Scope::Year: return date.addYears(steps);
    }
    return date;
}

QList<Task> TaskStore::tasksFor(Scope scope, const QString &key) const
{
    QList<Task> out;
    for (const Task &t : m_tasks)
        if (t.scope == scope && t.key == key)
            out.append(t);
    return out;
}

int TaskStore::openCount(Scope scope, const QString &key) const
{
    int n = 0;
    for (const Task &t : m_tasks)
        if (t.scope == scope && t.key == key && !t.done)
            ++n;
    return n;
}

void TaskStore::add(Scope scope, const QString &key, const QString &title)
{
    const QString trimmed = title.trimmed();
    if (trimmed.isEmpty())
        return;
    Task t;
    t.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    t.title = trimmed;
    t.scope = scope;
    t.key = key;
    t.created = QDateTime::currentMSecsSinceEpoch();
    m_tasks.append(t);
    save();
}

void TaskStore::setDone(const QString &id, bool done)
{
    if (Task *t = find(id); t && t->done != done) {
        t->done = done;
        save();
    }
}

void TaskStore::rename(const QString &id, const QString &title)
{
    const QString trimmed = title.trimmed();
    if (trimmed.isEmpty()) {
        remove(id);
        return;
    }
    if (Task *t = find(id); t && t->title != trimmed) {
        t->title = trimmed;
        save();
    }
}

void TaskStore::moveTo(const QString &id, const QString &key)
{
    if (Task *t = find(id); t && t->key != key) {
        t->key = key;
        save();
    }
}

void TaskStore::remove(const QString &id)
{
    for (int i = 0; i < m_tasks.size(); ++i) {
        if (m_tasks[i].id == id) {
            m_tasks.removeAt(i);
            save();
            return;
        }
    }
}

void TaskStore::rekeyWeeks()
{
    bool any = false;
    for (Task &t : m_tasks) {
        if (t.scope != Scope::Week)
            continue;
        const QDate start = QDate::fromString(t.key, QStringLiteral("yyyy-MM-dd"));
        if (!start.isValid())
            continue;
        // +3 days lands mid-week, so the task stays with the week it mostly overlapped.
        const QString key = keyFor(Scope::Week, start.addDays(3));
        if (key != t.key) {
            t.key = key;
            any = true;
        }
    }
    if (any)
        save();
}

Task *TaskStore::find(const QString &id)
{
    for (Task &t : m_tasks)
        if (t.id == id)
            return &t;
    return nullptr;
}

void TaskStore::load()
{
    QFile f(m_path);
    if (!f.open(QIODevice::ReadOnly))
        return;
    const QJsonArray arr = QJsonDocument::fromJson(f.readAll()).object().value("tasks").toArray();
    for (const QJsonValue &v : arr) {
        const QJsonObject o = v.toObject();
        Task t;
        t.id = o.value("id").toString();
        t.title = o.value("title").toString();
        t.done = o.value("done").toBool();
        t.scope = scopeFromName(o.value("scope").toString());
        t.key = o.value("key").toString();
        t.created = o.value("created").toInteger();
        if (!t.id.isEmpty() && !t.key.isEmpty())
            m_tasks.append(t);
    }
}

void TaskStore::save()
{
    QJsonArray arr;
    for (const Task &t : m_tasks) {
        arr.append(QJsonObject{
            {"id", t.id},
            {"title", t.title},
            {"done", t.done},
            {"scope", scopeName(t.scope)},
            {"key", t.key},
            {"created", t.created},
        });
    }
    const QJsonObject root{{"version", 1}, {"tasks", arr}};

    // QSaveFile writes to a temp file and swaps it in, so a crash never leaves a half-written file.
    QSaveFile f(m_path);
    if (f.open(QIODevice::WriteOnly)) {
        f.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
        f.commit();
    }
    emit changed();
}
