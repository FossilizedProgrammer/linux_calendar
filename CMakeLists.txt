cmake_minimum_required(VERSION 3.16)

project(linux_calendar VERSION 1.0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(PkgConfig REQUIRED)
pkg_check_modules(GTK REQUIRED gtk+-3.0)
pkg_check_modules(CURL REQUIRED libcurl)
pkg_check_modules(X11 REQUIRED x11)
pkg_check_modules(XRANDR REQUIRED xrandr)
pkg_check_modules(FONTCONFIG REQUIRED fontconfig)

add_executable(linux_calendar
    src/main.cpp
    src/clock_app.cpp
    src/util.cpp
    src/calendar/jalali.cpp
    src/calendar/native_calendar.cpp
    src/calendar/tehran_time.cpp
    src/calendar/calendar_service.cpp
    src/graphics/card_motion.cpp
    src/ui/card_painter.cpp
    src/ui/tooltip_window.cpp
    src/panel/panel_clock_locator.cpp
    src/panel/tray_icon.cpp
    src/panel/startup_settings.cpp
)

target_include_directories(linux_calendar PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${GTK_INCLUDE_DIRS}
    ${CURL_INCLUDE_DIRS}
    ${X11_INCLUDE_DIRS}
    ${XRANDR_INCLUDE_DIRS}
    ${FONTCONFIG_INCLUDE_DIRS}
)

target_compile_definitions(linux_calendar PRIVATE
    LINUX_CALENDAR_SOURCE_RESOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/resources"
)

target_compile_options(linux_calendar PRIVATE -Wall -Wextra)

target_link_libraries(linux_calendar PRIVATE
    ${GTK_LIBRARIES}
    ${CURL_LIBRARIES}
    ${X11_LIBRARIES}
    ${XRANDR_LIBRARIES}
    ${FONTCONFIG_LIBRARIES}
)
