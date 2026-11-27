// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Planner contributors

#include "Autostart.h"
#include "PlannerWindow.h"
#include "TaskStore.h"
#include "Theme.h"

#include <QApplication>
#include <QDir>
#include <QIcon>
#include <QLockFile>
#include <QSessionManager>
#include <QSettings>
#include <QStandardPaths>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
#ifdef PLANNER_DEV_BUILD
    QApplication::setApplicationName(QStringLiteral("Planner-dev"));
    const bool autostart = false;
#else
    QApplication::setApplicationName(QStringLiteral("Planner"));
    const bool autostart = !app.arguments().contains(QStringLiteral("--no-autostart"));
#endif
    QApplication::setApplicationVersion(QStringLiteral(PLANNER_VERSION));
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/planner.png")));
    app.setQuitOnLastWindowClosed(false);

    QFont font = QApplication::font();
#ifdef Q_OS_WIN
    font.setFamily(QStringLiteral("Segoe UI"));
#endif
    font.setPointSizeF(10);
    QApplication::setFont(font);
    app.setStyleSheet(Theme::styleSheet());

    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dataDir);

    // Only one copy at a time.
    QLockFile lock(QDir(dataDir).filePath(QStringLiteral("planner.lock")));
    if (!lock.tryLock(200))
        return 0;

    QSettings settings(QDir(dataDir).filePath(QStringLiteral("settings.ini")), QSettings::IniFormat);

    // "Run at startup" in the right-click menu turns this off.
    if (autostart && settings.value("startup/enabled", true).toBool())
        Autostart::ensureEnabled();

    TaskStore store(QDir(dataDir).filePath(QStringLiteral("tasks.json")));
    PlannerWindow window(&store, &settings);

    // Let a real logoff or shutdown close the window.
    QObject::connect(&app, &QGuiApplication::commitDataRequest, &window, [&window](QSessionManager &) {
        window.allowClose();
    });

    window.show();
    return app.exec();
}
