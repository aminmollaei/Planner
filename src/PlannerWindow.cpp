// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Planner contributors

#include "PlannerWindow.h"

#include "Autostart.h"
#include "Exporter.h"
#include "Theme.h"
#include "Views.h"

#include <QActionGroup>
#include <QApplication>
#include <QCloseEvent>
#include <QContextMenuEvent>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QGuiApplication>
#include <QLocale>
#include <QMessageBox>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QScreen>
#include <QSettings>
#include <QSizeGrip>
#include <QStandardPaths>
#include <QStackedWidget>
#include <QVBoxLayout>
#include <QWindow>

#ifdef Q_OS_WIN
#include <windows.h>

namespace {
PlannerWindow *g_window = nullptr;

void CALLBACK foregroundHook(HWINEVENTHOOK, DWORD, HWND hwnd, LONG, LONG, DWORD, DWORD)
{
    if (g_window)
        g_window->onForegroundChanged(hwnd);
}

bool isDesktopWindow(HWND hwnd)
{
    wchar_t cls[32] = {};
    GetClassNameW(hwnd, cls, 32);
    return wcscmp(cls, L"WorkerW") == 0 || wcscmp(cls, L"Progman") == 0;
}
} // namespace
#endif

namespace {

const int kDockSizes[3] = {25, 33, 45};

bool isBoardMode(LayoutMode m)
{
    return m == LayoutMode::Full || m == LayoutMode::Top || m == LayoutMode::Bottom;
}

} // namespace

PlannerWindow::PlannerWindow(TaskStore *store, QSettings *settings, QWidget *parent)
    : QWidget(parent), m_store(store), m_settings(settings)
{
    // Tool: no taskbar button and not in Alt+Tab.
#ifdef Q_OS_WIN
    // On Windows the bottom placement is done by hand (nativeEvent + foreground hook),
    // because Qt's StaysOnBottom hint would also block following the desktop up on Win+D.
    setWindowFlags(Qt::FramelessWindowHint | Qt::Tool);
#else
    setWindowFlags(Qt::FramelessWindowHint | Qt::Tool | Qt::WindowStaysOnBottomHint);
#endif
    setAttribute(Qt::WA_MacAlwaysShowToolWindow);
    setWindowTitle(QStringLiteral("Planner"));
    // Region first: it decides day names, week start, weekends and the automatic direction.
    applyRegion(m_settings->value("view/region").toString());
    m_store->rekeyWeeks();
    applyDirection(m_settings->value("view/direction", 0).toInt());

    auto *root = new QVBoxLayout(this);
    root->setSpacing(0);

    m_stack = new QStackedWidget;
    m_compact = new CompactView(store, settings);
    m_board = new BoardView(store, settings);
    m_stack->addWidget(m_compact);
    m_stack->addWidget(m_board);
    root->addWidget(m_stack, 1);

    m_grip = new QSizeGrip(this);
    m_grip->setFixedSize(12, 12);

    // Restore saved layout.
    m_mode = static_cast<LayoutMode>(qBound(0, m_settings->value("window/layout", int(LayoutMode::Right)).toInt(), 5));
    m_dockPercent = m_settings->value("window/dockPercent", 25).toInt();
    m_floatingGeometry = m_settings->value("window/floatingGeometry").toRect();
    if (!m_floatingGeometry.isValid()) {
        const QRect avail = QGuiApplication::primaryScreen()->availableGeometry();
        m_floatingGeometry = QRect(avail.right() - 380 - 24, avail.top() + 24, 380, 560);
    }

    buildMenu();
    applySideSections();

    m_saveTimer.setSingleShot(true);
    m_saveTimer.setInterval(400);
    connect(&m_saveTimer, &QTimer::timeout, this, [this] {
        m_settings->setValue("window/floatingGeometry", m_floatingGeometry);
    });

    // Screen resolution, taskbar or monitor changes: fit the layout again.
    m_relayoutTimer.setSingleShot(true);
    m_relayoutTimer.setInterval(300);
    connect(&m_relayoutTimer, &QTimer::timeout, this, &PlannerWindow::applyLayout);
    auto watchScreen = [this](QScreen *s) {
        connect(s, &QScreen::availableGeometryChanged, &m_relayoutTimer, qOverload<>(&QTimer::start));
    };
    for (QScreen *s : QGuiApplication::screens())
        watchScreen(s);
    connect(qApp, &QGuiApplication::screenAdded, this, [this, watchScreen](QScreen *s) {
        watchScreen(s);
        m_relayoutTimer.start();
    });
    connect(qApp, &QGuiApplication::screenRemoved, &m_relayoutTimer, qOverload<>(&QTimer::start));

    m_clock.setInterval(30 * 1000);
    connect(&m_clock, &QTimer::timeout, this, &PlannerWindow::checkDayRollover);
    m_clock.start();

#ifdef Q_OS_WIN
    // Show Desktop (Win+D) raises the desktop above everything, including us.
    // Watching the foreground window lets us follow the desktop up and back down.
    g_window = this;
    SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, nullptr, foregroundHook, 0, 0,
                    WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
#endif

    applyLayout();
}

void PlannerWindow::buildMenu()
{
    auto *menu = m_menu = new QMenu(this);

    auto *layoutGroup = new QActionGroup(this);
    const std::pair<LayoutMode, QString> layouts[] = {
        {LayoutMode::Full, tr("Full screen")},
        {LayoutMode::Left, tr("Left side")},
        {LayoutMode::Right, tr("Right side")},
        {LayoutMode::Top, tr("Top")},
        {LayoutMode::Bottom, tr("Bottom")},
        {LayoutMode::Floating, tr("Floating window")},
    };
    for (const auto &[mode, name] : layouts) {
        QAction *a = menu->addAction(name);
        a->setCheckable(true);
        a->setChecked(mode == m_mode);
        layoutGroup->addAction(a);
        const LayoutMode m = mode;
        connect(a, &QAction::triggered, this, [this, m] { setLayoutMode(m); });
    }

    menu->addSeparator();
    m_sizeActions = new QActionGroup(this);
    const QString sizeNames[3] = {tr("Small"), tr("Medium"), tr("Large")};
    for (int i = 0; i < 3; ++i) {
        const int pct = kDockSizes[i];
        QAction *a = menu->addAction(QStringLiteral("%1 (%2%)").arg(sizeNames[i]).arg(pct));
        a->setCheckable(true);
        a->setChecked(pct == m_dockPercent);
        m_sizeActions->addAction(a);
        connect(a, &QAction::triggered, this, [this, pct] { setDockPercent(pct); });
    }

    // Which of week / month / year to show next to the days.
    menu->addSeparator();
    QMenu *show = menu->addMenu(tr("Show with days"));
    const std::pair<const char *, QString> sections[] = {
        {"view/showWeek", tr("Week")},
        {"view/showMonth", tr("Month")},
        {"view/showYear", tr("Year")},
    };
    for (const auto &[key, name] : sections) {
        QAction *a = show->addAction(name);
        a->setCheckable(true);
        a->setChecked(m_settings->value(key, true).toBool());
        const QString k = QString::fromLatin1(key);
        connect(a, &QAction::toggled, this, [this, k](bool on) {
            m_settings->setValue(k, on);
            applySideSections();
        });
    }

    // Calendar region: day/month names, first day of the week and weekend days.
    // The rest of the interface stays in English.
    // To add a region, add its locale code (language_TERRITORY) to a group below;
    // names, week start and weekends come from Qt's locale data.
    QMenu *region = menu->addMenu(tr("Calendar region"));
    auto *regionGroup = new QActionGroup(this);
    const QString currentRegion = m_settings->value("view/region").toString();

    auto addRegion = [this, regionGroup, currentRegion](QMenu *into, const QString &code, const QString &label) {
        QAction *a = into->addAction(label);
        a->setCheckable(true);
        a->setChecked(code == currentRegion);
        regionGroup->addAction(a);
        connect(a, &QAction::triggered, this, [this, code] {
            m_settings->setValue("view/region", code);
            applyRegion(code);
            m_store->rekeyWeeks();
            applyDirection(m_settings->value("view/direction", 0).toInt());
            m_compact->refresh();
            m_board->refresh();
        });
    };

    addRegion(region, QString(), tr("System default"));
    region->addSeparator();

    const std::pair<QString, QStringList> groups[] = {
        {tr("Middle East && Central Asia"),
         {"ar_SA", "ar_AE", "ar_EG", "ar_IQ", "ar_MA", "fa_IR", "fa_AF", "ps_AF", "ckb_IQ", "he_IL", "tr_TR",
          "az_AZ", "hy_AM", "ka_GE", "tg_TJ", "uz_UZ", "kk_KZ", "ky_KG", "tk_TM", "ur_PK"}},
        {tr("Europe"),
         {"en_GB", "de_DE", "fr_FR", "es_ES", "it_IT", "pt_PT", "nl_NL", "pl_PL", "ru_RU", "uk_UA", "sv_SE",
          "nb_NO", "da_DK", "fi_FI", "cs_CZ", "el_GR", "ro_RO", "hu_HU", "bg_BG", "sr_RS"}},
        {tr("Asia && Pacific"),
         {"zh_CN", "zh_TW", "ja_JP", "ko_KR", "hi_IN", "bn_BD", "id_ID", "ms_MY", "vi_VN", "th_TH", "fil_PH",
          "en_AU"}},
        {tr("Americas && Africa"),
         {"en_US", "en_CA", "fr_CA", "es_MX", "es_AR", "pt_BR", "sw_KE", "am_ET", "ha_NG", "en_ZA"}},
    };
    for (const auto &[groupName, codes] : groups) {
        QMenu *sub = region->addMenu(groupName);
        for (const QString &code : codes) {
            const QLocale loc(code);
            if (loc.language() == QLocale::C)
                continue; // no locale data in this Qt build
            QString native = loc.nativeLanguageName();
            if (!native.isEmpty())
                native[0] = native[0].toUpper();
            // e.g. "Türkçe — Turkish (Türkiye)"
            addRegion(sub, code, QStringLiteral("%1 — %2 (%3)")
                                     .arg(native, QLocale::languageToString(loc.language()),
                                          QLocale::territoryToString(loc.territory())));
        }
    }

    // Right-to-left mirrors the whole planner (Persian, Arabic, Hebrew, ...).
    QMenu *dir = menu->addMenu(tr("Text direction"));
    auto *dirGroup = new QActionGroup(this);
    const QString dirNames[3] = {tr("Automatic (from region)"), tr("Left to right"), tr("Right to left")};
    const int currentDir = m_settings->value("view/direction", 0).toInt();
    for (int i = 0; i < 3; ++i) {
        QAction *a = dir->addAction(dirNames[i]);
        a->setCheckable(true);
        a->setChecked(i == currentDir);
        dirGroup->addAction(a);
        connect(a, &QAction::triggered, this, [this, i] {
            m_settings->setValue("view/direction", i);
            applyDirection(i);
        });
    }

    // Export and print every task.
    menu->addSeparator();
    QMenu *exportMenu = menu->addMenu(tr("Export"));
    const std::pair<Exporter::Format, QString> formats[] = {
        {Exporter::Format::Excel, tr("Excel (.xlsx)...")},
        {Exporter::Format::Csv, tr("CSV (.csv)...")},
        {Exporter::Format::Json, tr("JSON (.json)...")},
        {Exporter::Format::Pdf, tr("PDF (.pdf)...")},
    };
    for (const auto &[format, name] : formats) {
        const Exporter::Format f = format;
        connect(exportMenu->addAction(name), &QAction::triggered, this, [this, f] { exportTasks(int(f)); });
    }
    connect(menu->addAction(tr("Print...")), &QAction::triggered, this,
            [this] { Exporter::print(m_store->allTasks(), this); });

    menu->addSeparator();
    m_startupAction = menu->addAction(tr("Run at startup"));
    m_startupAction->setCheckable(true);
#ifdef PLANNER_DEV_BUILD
    m_startupAction->setEnabled(false); // dev builds never start at login
#endif
    connect(m_startupAction, &QAction::toggled, this, [this](bool on) {
        if (m_updatingMenu)
            return;
        m_settings->setValue("startup/enabled", on);
        Autostart::setEnabled(on);
    });

    QAction *exit = menu->addAction(tr("Exit planner"));
    connect(exit, &QAction::triggered, this, [this] {
        m_allowClose = true;
        qApp->quit();
    });
}

void PlannerWindow::applyDirection(int mode)
{
    // 0 = follow the calendar region's language, 1 = left to right, 2 = right to left
    Qt::LayoutDirection d = QLocale().textDirection();
    if (mode == 1)
        d = Qt::LeftToRight;
    else if (mode == 2)
        d = Qt::RightToLeft;
    QApplication::setLayoutDirection(d);
    Theme::alignStart(this);
    update();
}

void PlannerWindow::applyRegion(const QString &localeName)
{
    // Every QLocale() in the app (day names, week start, weekends) follows this.
    QLocale::setDefault(localeName.isEmpty() ? QLocale::system() : QLocale(localeName));
}

void PlannerWindow::applySideSections()
{
    SideSections s;
    s.week = m_settings->value("view/showWeek", true).toBool();
    s.month = m_settings->value("view/showMonth", true).toBool();
    s.year = m_settings->value("view/showYear", true).toBool();
    m_compact->setSideSections(s);
    m_board->setSideSections(s);
}

void PlannerWindow::contextMenuEvent(QContextMenuEvent *e)
{
    // Size only applies to the side, top and bottom layouts.
    const bool docked = m_mode != LayoutMode::Full && m_mode != LayoutMode::Floating;
    for (QAction *a : m_sizeActions->actions())
        a->setEnabled(docked);
    // Read it fresh: it can also be switched off in Task Manager.
    m_updatingMenu = true;
#ifdef PLANNER_DEV_BUILD
    m_startupAction->setChecked(false);
#else
    m_startupAction->setChecked(Autostart::isEnabled());
#endif
    m_updatingMenu = false;
    m_menu->exec(e->globalPos());
}

void PlannerWindow::exportTasks(int format)
{
    const auto f = Exporter::Format(format);
    const QString suffix = Exporter::fileSuffix(f);
    QString dir = m_settings->value("export/dir").toString();
    if (dir.isEmpty() || !QDir(dir).exists())
        dir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    const QString suggested = QDir(dir).filePath(
        QStringLiteral("Planner-%1.%2").arg(QDate::currentDate().toString(QStringLiteral("yyyy-MM-dd")), suffix));
    const QString filter = tr("%1 files (*.%2)").arg(suffix.toUpper(), suffix);

    QString path = QFileDialog::getSaveFileName(this, tr("Export tasks"), suggested, filter);
    if (path.isEmpty())
        return;
    if (!path.endsWith(QLatin1Char('.') + suffix, Qt::CaseInsensitive))
        path += QLatin1Char('.') + suffix;
    m_settings->setValue("export/dir", QFileInfo(path).absolutePath());

    QString error;
    if (!Exporter::exportTo(f, path, m_store->allTasks(), &error))
        QMessageBox::warning(this, tr("Export tasks"), tr("Could not save %1:\n%2").arg(QDir::toNativeSeparators(path), error));
}

void PlannerWindow::setLayoutMode(LayoutMode mode)
{
    m_mode = mode;
    m_settings->setValue("window/layout", int(mode));
    applyLayout();
}

void PlannerWindow::setDockPercent(int percent)
{
    m_dockPercent = percent;
    m_settings->setValue("window/dockPercent", percent);
    applyLayout();
}

QRect PlannerWindow::targetGeometry() const
{
    QScreen *s = screen() ? screen() : QGuiApplication::primaryScreen();
    const QRect a = s->availableGeometry();
    const int w = a.width() * m_dockPercent / 100;
    const int h = qMax(a.height() * m_dockPercent / 100, 280);

    switch (m_mode) {
    case LayoutMode::Full: return a;
    case LayoutMode::Left: return QRect(a.left(), a.top(), w, a.height());
    case LayoutMode::Right: return QRect(a.right() - w + 1, a.top(), w, a.height());
    case LayoutMode::Top: return QRect(a.left(), a.top(), a.width(), h);
    case LayoutMode::Bottom: return QRect(a.left(), a.bottom() - h + 1, a.width(), h);
    case LayoutMode::Floating: {
        // Bring it back if the monitor it was on is gone.
        for (QScreen *sc : QGuiApplication::screens())
            if (sc->availableGeometry().intersects(m_floatingGeometry))
                return m_floatingGeometry;
        return QRect(a.right() - 380 - 24, a.top() + 24, 380, 560);
    }
    }
    return a;
}

void PlannerWindow::applyLayout()
{
    m_applying = true;
    const bool floating = m_mode == LayoutMode::Floating;
    const bool shortBar = m_mode == LayoutMode::Top || m_mode == LayoutMode::Bottom;

    // A stack is as wide as its widest page; let the hidden page shrink freely
    // so the wide board never forces the narrow layouts off screen.
    QWidget *shown = isBoardMode(m_mode) ? static_cast<QWidget *>(m_board) : m_compact;
    for (QWidget *page : {static_cast<QWidget *>(m_board), static_cast<QWidget *>(m_compact)})
        page->setSizePolicy(page == shown ? QSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred)
                                          : QSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored));
    m_stack->setCurrentWidget(shown);
    m_board->setShort(shortBar);

    if (m_mode == LayoutMode::Full)
        layout()->setContentsMargins(36, 28, 36, 24);
    else if (shortBar)
        layout()->setContentsMargins(28, 14, 28, 10);
    else
        layout()->setContentsMargins(26, 22, 24, 18);

    m_grip->setVisible(floating);
    setMinimumSize(floating ? QSize(300, 360) : QSize(0, 0));
    setGeometry(targetGeometry());
    m_applying = false;
    Theme::setRoundedCorners(this, floating);
    update();
}

void PlannerWindow::checkDayRollover()
{
    const QDate now = QDate::currentDate();
    if (now == m_today)
        return;
    const QDate old = m_today;
    m_today = now;
    m_compact->dayChanged(old);
    m_board->dayChanged(old);
}

void PlannerWindow::closeEvent(QCloseEvent *e)
{
    // Alt+F4 and similar requests from the user arrive as spontaneous close events.
    if (m_allowClose || !e->spontaneous())
        e->accept();
    else
        e->ignore();
}

void PlannerWindow::paintEvent(QPaintEvent *)
{
    // Fully opaque: nothing on the desktop shows through.
    QPainter p(this);
    p.fillRect(rect(), Theme::paper());
    p.setPen(QColor(36, 34, 31, 40));
    switch (m_mode) {
    case LayoutMode::Floating: p.drawRect(rect().adjusted(0, 0, -1, -1)); break;
    case LayoutMode::Left: p.drawLine(width() - 1, 0, width() - 1, height()); break;
    case LayoutMode::Right: p.drawLine(0, 0, 0, height()); break;
    case LayoutMode::Top: p.drawLine(0, height() - 1, width(), height() - 1); break;
    case LayoutMode::Bottom: p.drawLine(0, 0, width(), 0); break;
    case LayoutMode::Full: break;
    }
}

void PlannerWindow::mousePressEvent(QMouseEvent *e)
{
    // Only the floating window can be dragged around.
    if (m_mode == LayoutMode::Floating && e->button() == Qt::LeftButton && windowHandle()) {
        windowHandle()->startSystemMove();
        e->accept();
        return;
    }
    QWidget::mousePressEvent(e);
}

void PlannerWindow::moveEvent(QMoveEvent *e)
{
    QWidget::moveEvent(e);
    if (m_mode == LayoutMode::Floating && !m_applying) {
        m_floatingGeometry = geometry();
        m_saveTimer.start();
    }
}

void PlannerWindow::resizeEvent(QResizeEvent *e)
{
    QWidget::resizeEvent(e);
    m_grip->move(width() - m_grip->width() - 2, height() - m_grip->height() - 2);
    m_grip->raise();
    if (m_mode == LayoutMode::Floating && !m_applying) {
        m_floatingGeometry = geometry();
        m_saveTimer.start();
    }
}

void PlannerWindow::showEvent(QShowEvent *e)
{
    QWidget::showEvent(e);
    Theme::setRoundedCorners(this, m_mode == LayoutMode::Floating);
#ifdef Q_OS_WIN
    placeAbove(HWND_BOTTOM);
#endif
}

#ifdef Q_OS_WIN
bool PlannerWindow::nativeEvent(const QByteArray &eventType, void *message, qintptr *result)
{
    if (eventType == "windows_generic_MSG") {
        MSG *msg = static_cast<MSG *>(message);
        if (msg->message == WM_WINDOWPOSCHANGING) {
            // Whenever Windows tries to raise us (click, activation), keep us at the bottom.
            auto *wp = reinterpret_cast<WINDOWPOS *>(msg->lParam);
            if (!m_placing && !m_desktopShown && !(wp->flags & SWP_NOZORDER))
                wp->hwndInsertAfter = HWND_BOTTOM;
        }
    }
    return QWidget::nativeEvent(eventType, message, result);
}

void PlannerWindow::placeAbove(void *insertAfter)
{
    m_placing = true;
    SetWindowPos(reinterpret_cast<HWND>(winId()), static_cast<HWND>(insertAfter), 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    m_placing = false;
}

void PlannerWindow::onForegroundChanged(void *hwndPtr)
{
    HWND hwnd = static_cast<HWND>(hwndPtr);
    if (!hwnd)
        return;
    if (isDesktopWindow(hwnd)) {
        // Sit directly above the desktop: on top after Win+D, still under apps otherwise.
        // The desktop is raised a moment after it becomes the foreground window,
        // so check again shortly afterwards.
        m_desktopShown = true;
        auto follow = [this, hwnd] {
            if (!m_desktopShown || GetForegroundWindow() != hwnd)
                return;
            HWND prev = GetWindow(hwnd, GW_HWNDPREV);
            if (prev == reinterpret_cast<HWND>(winId()))
                return;
            placeAbove(prev ? prev : HWND_TOP);
        };
        follow();
        for (int ms : {80, 250, 600})
            QTimer::singleShot(ms, this, follow);
    } else {
        m_desktopShown = false;
        placeAbove(HWND_BOTTOM);
    }
}
#endif
