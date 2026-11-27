// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Planner contributors

#pragma once

#include "TaskStore.h"

#include <QList>
#include <QString>

class QWidget;

// Writes every task to a file, or prints them. Tasks are sorted by
// type (day, week, month, year), then period, then creation time.
namespace Exporter {

enum class Format { Excel, Csv, Json, Pdf };

QString fileSuffix(Format format); // "xlsx", "csv", ...

// Returns false and fills *error if the file can't be written.
bool exportTo(Format format, const QString &path, QList<Task> tasks, QString *error);

// Opens the print dialog and prints the tasks.
void print(QList<Task> tasks, QWidget *parent);

}
