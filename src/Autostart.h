// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Planner contributors

#pragma once

namespace Autostart {
// Registers the running executable to start at login (Windows Run key,
// XDG autostart on Linux, LaunchAgent on macOS). On Windows, turning it off
// in Task Manager > Startup apps stays off: that switch is stored separately.
void ensureEnabled();

// True if the planner will start at the next login.
bool isEnabled();

// Turns start-at-login on or off. Turning it on also clears a "Disabled"
// switch set in Task Manager > Startup apps.
void setEnabled(bool on);
}
