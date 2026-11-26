# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.16)
project(Planner VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets)
qt_standard_project_setup()

qt_add_executable(Planner WIN32 MACOSX_BUNDLE
    src/main.cpp
    src/TaskStore.h
    src/TaskStore.cpp
    src/PlannerWindow.h
    src/PlannerWindow.cpp
    src/Theme.h
    src/Theme.cpp
    src/TaskDialog.h
    src/TaskDialog.cpp
    src/TaskListPanel.h
    src/TaskListPanel.cpp
    src/MonthGrid.h
    src/MonthGrid.cpp
    src/Views.h
    src/Views.cpp
    src/Autostart.h
    src/Autostart.cpp
)

target_link_libraries(Planner PRIVATE Qt6::Widgets)

# Debug builds (e.g. running from Qt Creator) are a separate "Planner-dev" app:
# own tasks/settings/lock and no start-at-login, so they never touch the real planner.
target_compile_definitions(Planner PRIVATE $<$<CONFIG:Debug>:PLANNER_DEV_BUILD>)

if(WIN32)
    target_link_libraries(Planner PRIVATE user32 dwmapi)
endif()

if(APPLE)
    # LSUIElement in the plist keeps the app out of the Dock.
    set_target_properties(Planner PROPERTIES
        MACOSX_BUNDLE_INFO_PLIST ${CMAKE_CURRENT_SOURCE_DIR}/cmake/Info.plist.in
        MACOSX_BUNDLE_GUI_IDENTIFIER com.planner.desktop
    )
endif()
