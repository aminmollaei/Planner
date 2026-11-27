// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Planner contributors

#pragma once

#include "TaskStore.h"

#include <QDate>
#include <QRect>
#include <QTimer>
#include <QWidget>

class BoardView;
class CompactView;
class QActionGroup;
class QPushButton;
class QSettings;
class QSizeGrip;
class QStackedWidget;

enum class LayoutMode { Full, Left, Right, Top, Bottom, Floating };

// Frameless desktop planner: sits below other windows, has no taskbar entry,
// and ignores user close requests (Alt+F4). Ending it takes Task Manager.
// It can fill the screen, dock to one side, or float.
class PlannerWindow : public QWidget {
    Q_OBJECT
public:
    PlannerWindow(TaskStore *store, QSettings *settings, QWidget *parent = nullptr);

    // Lets the app close for a real shutdown or logoff.
    void allowClose() { m_allowClose = true; }

protected:
    void closeEvent(QCloseEvent *e) override;
    void paintEvent(QPaintEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void moveEvent(QMoveEvent *e) override;
    void resizeEvent(QResizeEvent *e) override;
    void showEvent(QShowEvent *e) override;
    void contextMenuEvent(QContextMenuEvent *e) override; // right-click: layouts, exit
#ifdef Q_OS_WIN
    bool nativeEvent(const QByteArray &eventType, void *message, qintptr *result) override;
#endif

private:
    void buildMenu();
    void applySideSections();
    void applyDirection(int mode);
    void applyRegion(const QString &localeName); // empty = system default
    void setLayoutMode(LayoutMode mode);
    void setDockPercent(int percent);
    void applyLayout();
    QRect targetGeometry() const;
    void checkDayRollover();
    void exportTasks(int format); // Exporter::Format

    TaskStore *m_store;
    QSettings *m_settings;
    LayoutMode m_mode = LayoutMode::Right;
    int m_dockPercent = 25;
    QRect m_floatingGeometry;
    QDate m_today = QDate::currentDate();

    QStackedWidget *m_stack = nullptr;
    CompactView *m_compact = nullptr;
    BoardView *m_board = nullptr;
    QSizeGrip *m_grip = nullptr;
    QActionGroup *m_sizeActions = nullptr;
    class QMenu *m_menu = nullptr;
    class QAction *m_startupAction = nullptr;
    bool m_updatingMenu = false;

    QTimer m_saveTimer;
    QTimer m_relayoutTimer;
    QTimer m_clock;
    bool m_applying = false;
    bool m_allowClose = false;

#ifdef Q_OS_WIN
public:
    void onForegroundChanged(void *hwnd); // called by the Windows foreground hook
private:
    void placeAbove(void *insertAfter);
    bool m_desktopShown = false; // Show Desktop is active: stay just above the desktop
    bool m_placing = false;      // our own SetWindowPos, don't override it
#endif
};
