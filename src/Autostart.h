// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Planner contributors

#pragma once

namespace Autostart {
// Registers the running executable to start at login (Windows Run key,
// XDG autostart on Linux, LaunchAgent on macOS). On Windows, turning it off
// in Task Manager > Startup apps stays off: that switch is stored separately.
void ensureEnabled();
}
