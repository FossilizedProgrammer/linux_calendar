#pragma once

// The tray icon, shown through the classic XEmbed notification area that the
// MATE panel provides. The image is drawn by the app itself: a small calendar
// page carrying today's Tehran day number, redrawn whenever the day changes.
// Any click opens the app's menu.

#include <functional>

#define GDK_DISABLE_DEPRECATION_WARNINGS

#include <gtk/gtk.h>

namespace linux_calendar {

class TrayIcon {
public:
    TrayIcon() = default;
    ~TrayIcon();

    TrayIcon(const TrayIcon&) = delete;
    TrayIcon& operator=(const TrayIcon&) = delete;

    bool Add(std::function<void()> onMenu);
    void Remove();
    bool IsAdded() const { return icon_ != nullptr; }

    // Renders the calendar image with the given day number in Persian digits.
    void UpdateDayNumber(int day);

private:
    static void ActivateThunk(GtkStatusIcon* icon, gpointer user);
    static void PopupMenuThunk(GtkStatusIcon* icon, guint button, guint activateTime,
                               gpointer user);

    GtkStatusIcon* icon_ = nullptr;
    std::function<void()> onMenu_;
};

}  // namespace linux_calendar
