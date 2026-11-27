# Planner

A desk planner that lives **on your desktop**, behind your windows, like a paper planner under your keyboard.
Plan by day, week, month and year. Built with C++ and Qt 6.

> **Made with Claude.** This project was designed and written together with [Claude](https://claude.ai)
> (Anthropic's AI assistant) in Claude Code. Every line has been reviewed by a human, but if something
> looks odd, please open an issue.

## Features

- **Always on the desktop.** No taskbar icon, not in Alt+Tab, not closed by Alt+F4. Show Desktop (Win+D) brings it into view.
- **Layouts:** full screen, left, right, top or bottom of the screen, or a floating window. Docked sizes: 25 / 33 / 45 %.
- **Week board:** every day of the week as a column, with this week's, month's and year's goals beside it.
- **Month calendar:** each day's tasks in its cell. Tick, edit or add tasks right in the calendar.
- **Week and year pages** for longer-term goals.
- **Long tasks:** "+ Add task" opens a popup with room to write; Enter saves, Shift+Enter adds a line.
- **60+ calendar regions:** day and month names, first day of the week and weekend days for many countries
  (Arabic, Farsi, Turkish, Tajik, Russian, Chinese, Hindi, Spanish, ...). The region's own digits are used.
- **Right-to-left support:** the whole planner mirrors for Arabic, Farsi, Hebrew and Urdu. Each task follows its
  own language, so a Persian task gets its tick on the right even in an English layout.
- **Export and print:** save all tasks as Excel, CSV, JSON or PDF, or print them.
- **Private and offline.** Tasks are stored in a local JSON file; nothing leaves your computer.

## Download (Windows)

1. Download `Planner-<version>-windows-x64.zip` from the [Releases](../../releases) page.
2. Unzip it somewhere permanent, for example `C:\Program Files\Planner` or `Documents\Planner`.
3. Run `Planner.exe`. It adds itself to start at login from that folder.

Nothing else needs to be installed. Windows SmartScreen may warn about an unknown publisher because the
executable isn't code-signed yet: choose *More info > Run anyway*.

## Using it

Right-click anywhere (not on a task) to open the menu:

| Menu item | What it does |
|---|---|
| Full screen / Left side / Right side / Top / Bottom / Floating window | Where the planner sits |
| Small / Medium / Large | Size of a docked planner |
| Show with days | Show Week, Month and/or Year goals next to the days |
| Calendar region | Day names, week start and weekends for your country |
| Text direction | Automatic (from region), left to right, or right to left |
| Export | Save all tasks as Excel (.xlsx), CSV, JSON or PDF |
| Print... | Print all tasks |
| Run at startup | Start the planner when you log in (on by default) |
| Exit planner | Close it (it starts again at your next login if Run at startup is on) |

- Click a task's box to finish it, double-click to edit it, right-click it to move it to the next period or delete it.
- In the month calendar: click a task's box to finish it, its text to edit it, empty space to add a task,
  the date number to open that week.
- To stop it starting at login: untick **Run at startup** in the right-click menu.

Tasks live in `%APPDATA%\Planner\tasks.json` on Windows, `~/.local/share/Planner` on Linux and
`~/Library/Application Support/Planner` on macOS.

## Building

You need **Qt 6** (6.5 or newer, Widgets module) and **CMake 3.16+**.

### Qt Creator

1. **File > Open File or Project** and pick `CMakeLists.txt`.
2. Choose a Qt 6 desktop kit and click **Configure Project**.
3. Press **Ctrl+R**. Stop it with the red **Stop** button (the window itself can't be closed).

Debug builds run as **Planner-dev**, with their own tasks and settings and no start-at-login,
so they never touch your real planner.

### Windows release package

```powershell
powershell -ExecutionPolicy Bypass -File scripts\package-windows.ps1 -QtDir C:\Qt6\6.8.3\mingw_64 -MinGW C:\Qt6\Tools\mingw1310_64
```

This builds a release, copies in every Qt and MinGW DLL the exe needs, and writes
`dist\Planner-<version>-windows-x64.zip`, ready to attach to a GitHub release.

### Command line (Windows, Qt MinGW)

```powershell
$env:PATH = "C:\Qt6\Tools\mingw1310_64\bin;C:\Qt6\6.8.3\mingw_64\bin;$env:PATH"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=C:/Qt6/6.8.3/mingw_64
cmake --build build
mkdir dist\Planner; Copy-Item build\Planner.exe dist\Planner\
windeployqt --release --no-translations dist\Planner\Planner.exe
```

Adjust the Qt paths to your installation. Pass `--no-autostart` to run without registering start-at-login.

### Linux and macOS

The same CMake build should work with Qt 6, but it has **not been tested yet**. Reports and fixes are very welcome.

## Contributing

Contributions of every size are welcome:

- **Found a bug or have an idea?** Open an [issue](../../issues).
- **Want to fix or build something?** Send a [pull request](../../pulls). For bigger changes, open an issue first so we can agree on the approach.
- **Questions or show-and-tell?** Use [Discussions](../../discussions).
- **Speak another language?** Add your country to the *Calendar region* list, translate the interface, or test right-to-left layouts.
- **On Linux or macOS?** Testing and fixing the build there helps a lot.

See [CONTRIBUTING.md](CONTRIBUTING.md) for how to get started.

### Ideas on the roadmap

- Translations of the interface (it is English only for now)
- Persian (Solar Hijri), Hijri and other calendars
- Export / import of tasks
- Sync with a server, so a team can share plans
- A small ESP32 device with a screen that shows today's plan

## License

Planner is free software, licensed under the **GNU General Public License v3.0 or later**.
See [LICENSE](LICENSE).

In short: you may use, study, change and share it. If you distribute it, or a modified version, you must
release the source code under the same license. It uses [Qt](https://www.qt.io), available under the LGPL.
