# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.16)
project(Planner VERSION 1.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets PrintSupport)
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
    src/Exporter.h
    src/Exporter.cpp
)

# Window and tray icon. The .exe icon comes from planner.rc on Windows.
qt_add_resources(Planner "icons"
    PREFIX "/"
    BASE resources
    FILES resources/planner.png
)

target_link_libraries(Planner PRIVATE Qt6::Widgets Qt6::PrintSupport)

# Debug builds (e.g. running from Qt Creator) are a separate "Planner-dev" app:
# own tasks/settings/lock and no start-at-login, so they never touch the real planner.
target_compile_definitions(Planner PRIVATE $<$<CONFIG:Debug>:PLANNER_DEV_BUILD>
    PLANNER_VERSION="${PROJECT_VERSION}")

if(WIN32)
    configure_file(cmake/planner.rc.in ${CMAKE_CURRENT_BINARY_DIR}/planner.rc @ONLY)
    target_sources(Planner PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/planner.rc)
    target_link_libraries(Planner PRIVATE user32 dwmapi advapi32)
endif()

if(APPLE)
    # LSUIElement in the plist keeps the app out of the Dock.
    set_target_properties(Planner PROPERTIES
        MACOSX_BUNDLE_INFO_PLIST ${CMAKE_CURRENT_SOURCE_DIR}/cmake/Info.plist.in
        MACOSX_BUNDLE_GUI_IDENTIFIER com.planner.desktop
        MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION}
    )
endif()
