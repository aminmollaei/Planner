// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Planner contributors

#include "Autostart.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSettings>
#include <QStandardPaths>

namespace Autostart {

namespace {
void writeIfChanged(const QString &path, const QByteArray &content)
{
    QFile existing(path);
    if (existing.open(QIODevice::ReadOnly) && existing.readAll() == content)
        return;
    existing.close();
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        f.write(content);
}
} // namespace

void ensureEnabled()
{
    const QString exe = QCoreApplication::applicationFilePath();

#if defined(Q_OS_WIN)
    QSettings run(QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run"),
                  QSettings::NativeFormat);
    const QString cmd = QLatin1Char('"') + QDir::toNativeSeparators(exe) + QLatin1Char('"');
    if (run.value(QStringLiteral("Planner")).toString() != cmd)
        run.setValue(QStringLiteral("Planner"), cmd);
#elif defined(Q_OS_MACOS)
    const QString plist = QDir::homePath() + QStringLiteral("/Library/LaunchAgents/com.planner.desktop.plist");
    const QByteArray content =
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        "<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n"
        "<plist version=\"1.0\"><dict>\n"
        "  <key>Label</key><string>com.planner.desktop</string>\n"
        "  <key>ProgramArguments</key><array><string>" + exe.toHtmlEscaped().toUtf8() + "</string></array>\n"
        "  <key>RunAtLoad</key><true/>\n"
        "</dict></plist>\n";
    writeIfChanged(plist, content);
#else
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::ConfigLocation) + QStringLiteral("/autostart");
    const QByteArray content =
        "[Desktop Entry]\n"
        "Type=Application\n"
        "Name=Planner\n"
        "Exec=\"" + exe.toUtf8() + "\"\n"
        "X-GNOME-Autostart-enabled=true\n";
    writeIfChanged(dir + QStringLiteral("/planner.desktop"), content);
#endif
}

} // namespace Autostart
