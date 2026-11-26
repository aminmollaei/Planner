# Contributing to Planner

Thanks for helping! Issues, pull requests, translations and testing are all welcome.

## Reporting a bug

Open an issue with:

- what you did, what you expected, and what happened
- your OS and version, Qt version, and the layout / calendar region you were using
- a screenshot if it's visual (please hide anything private on your desktop)

## Sending a change

1. Fork the repository and create a branch from `main`.
2. Build and run it (see the README). Debug builds run as *Planner-dev*, so your real tasks are safe.
3. Keep changes focused: one fix or feature per pull request.
4. Describe what changed and how you tested it. Screenshots help for UI changes,
   including right-to-left (right-click > Text direction > Right to left).
5. By contributing, you agree your work is licensed under GPL-3.0-or-later, like the rest of the project.

## Code layout

| File | What it does |
|---|---|
| `src/main.cpp` | Start-up, single instance, data folder |
| `src/TaskStore.*` | Tasks and the JSON file. The only place that reads or writes data |
| `src/PlannerWindow.*` | The desktop window: layouts, right-click menu, staying behind other windows |
| `src/Views.*` | Compact view (narrow layouts) and board view (Days / Week / Month / Year pages) |
| `src/MonthGrid.*` | The month calendar |
| `src/TaskListPanel.*` | A list of tasks for one period, and how a task row is drawn |
| `src/TaskDialog.*` | The add / edit popup |
| `src/Theme.*` | Colours, fonts, style sheet, right-to-left helpers |
| `src/Autostart.*` | Start at login on Windows, Linux and macOS |

## Style

- C++17, Qt 6, 4-space indents, `m_` for members.
- Comments explain *why*, not *what*.
- Start new files with the SPDX header:
  ```cpp
  // SPDX-License-Identifier: GPL-3.0-or-later
  ```

## Adding a calendar region

Add the locale code (for example `"sq_AL"`) to the right group in `PlannerWindow::buildMenu()`.
Names, first weekday and weekend days come from Qt's locale data; regions Qt doesn't know are skipped.
