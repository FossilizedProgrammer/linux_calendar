#pragma once

// The application core: watches the cursor, opens the compact milky-white
// popover above the MATE panel's clock with the Tehran clock, the weekday
// name, the Jalali, Gregorian and Hijri dates and the occasions of the day,
// and keeps the tray icon and its menu.

#include <functional>
#include <vector>

#include "app_messages.hpp"
#include "calendar/calendar_service.hpp"
#include "calendar/native_calendar.hpp"
#include "panel/panel_clock_locator.hpp"
#include "panel/tray_icon.hpp"
#include "ui/tooltip_window.hpp"
#include "util.hpp"

#include <gtk/gtk.h>

namespace linux_calendar {

class ClockApp {
public:
    ClockApp() = default;
    ~ClockApp();

    ClockApp(const ClockApp&) = delete;
    ClockApp& operator=(const ClockApp&) = delete;

    // Set by the installer-launched first run (--after-install): the popover
    // reveals itself once so the user sees the app started, then behaves
    // normally. Cleared by an outside click or by hovering the clock.
    void SetRevealOnStart() { revealOnStart_ = true; }

    bool Initialize(GtkApplication* app);
    void Shutdown();

private:
    static gboolean PollThunk(gpointer user);
    void OnPoll();
    void RefreshPopoverContent(const CalendarSnapshot& snapshot);
    void ResetHover();
    void DismissForOutsideClick(Point screenPoint);
    void ShowTrayMenu();
    void AddTrayIcon();
    void ToggleStartupEntry(bool enabled);

    static bool CursorOverClock(const ClockPlacement& placement, Point cursor);

    GtkApplication* app_ = nullptr;
    unsigned pollTimerId_ = 0;

    TrayIcon tray_;
    PanelClockLocator locator_;
    CalendarService calendar_;
    TooltipWindow tooltip_;

    // Every clock applet the locator currently sees; placement_ is the one the
    // cursor is on (or the last one it was on), which the popover anchors to.
    std::vector<ClockPlacement> placements_;
    ClockPlacement placement_;

    // The popover content only changes when the API snapshot or the local day
    // changes, so it is rebuilt on demand instead of on every poll tick.
    PopoverContent popoverContent_;
    PopoverContent shownContent_;
    CalendarSnapshot contentSnapshot_{};
    Date contentDay_{};
    bool contentDayValid_ = false;

    bool shuttingDown_ = false;
    bool hovering_ = false;
    bool clickSuppressed_ = false;
    bool hasShownContent_ = false;
    bool menuOpen_ = false;
    bool revealOnStart_ = false;
    unsigned long long lastTrayRetryTick_ = 0;
    unsigned long long lastTopMostTick_ = 0;
    unsigned long long hoverSinceTick_ = 0;
    int trayDayShown_ = 0;
};

}  // namespace linux_calendar
