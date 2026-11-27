// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Planner contributors

#include "Autostart.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSettings>
#include <QStandardPaths>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace Autostart {

namespace {
#if defined(Q_OS_WIN)
const wchar_t kRunKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
const wchar_t kApprovedKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run";

// Task Manager's Startup apps switch: first byte 2 = enabled, 3 = disabled.
bool disabledInTaskManager()
{
    BYTE data[12] = {};
    DWORD size = sizeof(data);
    if (RegGetValueW(HKEY_CURRENT_USER, kApprovedKey, L"Planner", RRF_RT_REG_BINARY, nullptr, data, &size) != ERROR_SUCCESS)
        return false;
    return size > 0 && (data[0] & 1);
}
#elif defined(Q_OS_MACOS)
QString autostartFile()
{
    return QDir::homePath() + QStringLiteral("/Library/LaunchAgents/com.planner.desktop.plist");
}
#else
QString autostartFile()
{
    return QStandardPaths::writableLocation(QStandardPaths::ConfigLocation) + QStringLiteral("/autostart/planner.desktop");
}
#endif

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
    const QString plist = autostartFile();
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
    const QByteArray content =
        "[Desktop Entry]\n"
        "Type=Application\n"
        "Name=Planner\n"
        "Exec=\"" + exe.toUtf8() + "\"\n"
        "X-GNOME-Autostart-enabled=true\n";
    writeIfChanged(autostartFile(), content);
#endif
}

bool isEnabled()
{
#if defined(Q_OS_WIN)
    QSettings run(QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run"),
                  QSettings::NativeFormat);
    return run.contains(QStringLiteral("Planner")) && !disabledInTaskManager();
#else
    return QFile::exists(autostartFile());
#endif
}

void setEnabled(bool on)
{
    if (on) {
        ensureEnabled();
#if defined(Q_OS_WIN)
        HKEY key;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, kApprovedKey, 0, KEY_SET_VALUE, &key) == ERROR_SUCCESS) {
            RegDeleteValueW(key, L"Planner");
            RegCloseKey(key);
        }
#endif
        return;
    }
#if defined(Q_OS_WIN)
    HKEY key;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRunKey, 0, KEY_SET_VALUE, &key) == ERROR_SUCCESS) {
        RegDeleteValueW(key, L"Planner");
        RegCloseKey(key);
    }
#else
    QFile::remove(autostartFile());
#endif
}

} // namespace Autostart
