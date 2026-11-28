#include "clock_app.hpp"

#include <X11/Xlib.h>
#include <gdk/gdkx.h>
#include <gtk/gtk.h>

#include <algorithm>

#include "panel/startup_settings.hpp"

namespace linux_calendar {
namespace {

// The button mask bits of XQueryPointer used for click detection, standing in
// for the low-level mouse hook and GetAsyncKeyState of the Windows build.
constexpr unsigned kAnyButtonMask = Button1Mask | Button2Mask | Button3Mask;

bool SameOccasions(const std::vector<Occasion>& a, const std::vector<Occasion>& b) {
    if (a.size() != b.size()) {
        return false;
    }
    for (size_t index = 0; index < a.size(); ++index) {
        if (a[index].text != b[index].text || a[index].url != b[index].url ||
            a[index].holiday != b[index].holiday) {
            return false;
        }
    }
    return true;
}

bool SameContent(const PopoverContent& a, const PopoverContent& b) {
    return a.hasHijri == b.hasHijri && a.holiday == b.holiday && a.holidayKnown == b.holidayKnown &&
           a.fromApi == b.fromApi && SameOccasions(a.occasions, b.occasions) &&
           a.jalali.year == b.jalali.year && a.jalali.month == b.jalali.month &&
           a.jalali.day == b.jalali.day && a.gregorian.year == b.gregorian.year &&
           a.gregorian.month == b.gregorian.month && a.gregorian.day == b.gregorian.day &&
           a.hijri.year == b.hijri.year && a.hijri.month == b.hijri.month &&
           a.hijri.day == b.hijri.day && a.jalaliMonthName == b.jalaliMonthName &&
           a.gregorianMonthName == b.gregorianMonthName && a.hijriMonthName == b.hijriMonthName &&
           a.weekday == b.weekday && a.tehranClock == b.tehranClock &&
           a.timeSynced == b.timeSynced;
}

bool SameDate(const Date& a, const Date& b) {
    return a.year == b.year && a.month == b.month && a.day == b.day;
}

bool SameSnapshot(const CalendarSnapshot& a, const CalendarSnapshot& b) {
    return a.valid == b.valid && SameDate(a.jalali, b.jalali) &&
           SameDate(a.gregorian, b.gregorian) && SameDate(a.hijri, b.hijri) &&
           a.jalaliMonthName == b.jalaliMonthName && a.hijriMonthName == b.hijriMonthName &&
           a.holiday == b.holiday && SameOccasions(a.occasions, b.occasions);
}

// The cursor position in physical screen pixels plus the held buttons. The
// Windows build polled the cursor with GetCursorPos and the buttons with
// GetAsyncKeyState; one XQueryPointer does both.
bool QueryCursor(Point& cursor, unsigned& buttons) {
    Display* display = gdk_x11_get_default_xdisplay();
    if (display == nullptr) {
        return false;
    }
    Window root = 0;
    Window child = 0;
    int rootX = 0;
    int rootY = 0;
    int winX = 0;
    int winY = 0;
    unsigned mask = 0;
    if (XQueryPointer(display, DefaultRootWindow(display), &root, &child, &rootX, &rootY, &winX,
                      &winY, &mask) == False) {
        return false;
    }
    cursor = Point{rootX, rootY};
    buttons = mask & kAnyButtonMask;
    return true;
}

// The scale factor the card windows render with. GDK3 X11 scales through the
// GDK_SCALE environment variable; without it everything is 1:1.
int ScreenScale() {
    const char* scale = g_getenv("GDK_SCALE");
    if (scale != nullptr && scale[0] != '\0') {
        const int value = std::atoi(scale);
        if (value > 0) {
            return value;
        }
    }
    return 1;
}

}  // namespace

ClockApp::~ClockApp() {
    Shutdown();
}

bool ClockApp::Initialize(GtkApplication* app) {
    app_ = app;

    // The app runs windowless (the cards are plain popups), so it must hold
    // itself for the duration: GApplication terminates when its use count
    // drops to zero after activation.
    g_application_hold(G_APPLICATION(app));

    if (!tooltip_.Create()) {
        return false;
    }

    // The tray toggle starts out checked, so a fresh copy registers itself for
    // logon; an earlier "off" choice is respected and never re-enabled here.
    if (StartAtLogonPreferred()) {
        SetStartupEntry(true);
    }

    locator_.Start();
    calendar_.Start();
    calendar_.RequestToday();
    AddTrayIcon();

    pollTimerId_ = g_timeout_add(kPollIntervalMs, PollThunk, this);
    return pollTimerId_ != 0;
}

void ClockApp::Shutdown() {
    if (shuttingDown_) {
        return;
    }
    shuttingDown_ = true;

    if (app_ != nullptr) {
        g_application_release(G_APPLICATION(app_));
        app_ = nullptr;
    }

    if (pollTimerId_ != 0) {
        g_source_remove(pollTimerId_);
        pollTimerId_ = 0;
    }
    tooltip_.Destroy();
    calendar_.Stop();
    locator_.Stop();
    tray_.Remove();
}

gboolean ClockApp::PollThunk(gpointer user) {
    static_cast<ClockApp*>(user)->OnPoll();
    return TRUE;
}

void ClockApp::OnPoll() {
    if (shuttingDown_) {
        return;
    }
    const unsigned long long now = SteadyMs();
    if (!tray_.IsAdded() && now - lastTrayRetryTick_ >= kTrayRetryIntervalMs) {
        AddTrayIcon();
    }
    calendar_.RequestToday();

    // Keep the cards above every other window, including other topmost ones
    // that appear later.
    if (now - lastTopMostTick_ >= kTopMostReassertIntervalMs) {
        lastTopMostTick_ = now;
        tooltip_.EnsureTopMost();
    }

    placements_ = locator_.Placements();

    Point cursor{};
    unsigned buttons = 0;
    const bool haveCursor = QueryCursor(cursor, buttons);

    // The active placement is the panel whose clock sits under the cursor.
    // While the pointer is elsewhere (on the popover, say) the previous one is
    // kept as long as its panel still exists, so the card does not jump.
    bool foundUnderCursor = false;
    if (haveCursor) {
        for (const ClockPlacement& candidate : placements_) {
            if (!candidate.valid) {
                continue;
            }
            if (CursorOverClock(candidate, cursor)) {
                placement_ = candidate;
                foundUnderCursor = true;
                break;
            }
        }
    }
    if (!foundUnderCursor) {
        bool stillThere = false;
        for (const ClockPlacement& candidate : placements_) {
            if (candidate.panelWindow == placement_.panelWindow && candidate.valid) {
                placement_ = candidate;
                stillThere = true;
                break;
            }
        }
        if (!stillThere) {
            placement_ = ClockPlacement{};
            for (const ClockPlacement& candidate : placements_) {
                if (candidate.valid) {
                    placement_ = candidate;
                    break;
                }
            }
        }
    }

    RefreshPopoverContent(calendar_.Snapshot());

    // The tray icon is a tiny calendar page showing today's Jalali day — the
    // same number the popover sets large; it is redrawn on day rollover.
    if (tray_.IsAdded()) {
        const Date today = calendar_.TehranToday();
        const int jalaliDay = GregorianToJalali(today.year, today.month, today.day).day;
        if (jalaliDay != trayDayShown_) {
            trayDayShown_ = jalaliDay;
            tray_.UpdateDayNumber(jalaliDay);
        }
    }

    // First run after install: keep the popover on screen until the user
    // clicks outside or moves onto the clock, where normal hover takes over.
    if (revealOnStart_ && haveCursor && placement_.valid && CursorOverClock(placement_, cursor)) {
        revealOnStart_ = false;
    }
    if (revealOnStart_) {
        if (placement_.valid && placement_.panelVisible) {
            if (!tooltip_.IsVisible()) {
                if (tooltip_.Show(popoverContent_, placement_.clock, placement_.monitor,
                                  ScreenScale())) {
                    shownContent_ = popoverContent_;
                    hasShownContent_ = true;
                    hovering_ = true;
                }
            } else if (hasShownContent_ && !SameContent(shownContent_, popoverContent_) &&
                       tooltip_.Update(popoverContent_, placement_.clock, placement_.monitor,
                                       ScreenScale())) {
                shownContent_ = popoverContent_;
            }
            return;
        }
    }

    // Any button press outside the cards closes them at once — the poll-based
    // equivalent of the low-level mouse hook of the Windows build. The click
    // itself reaches the window under the pointer untouched.
    if (haveCursor && buttons != 0) {
        DismissForOutsideClick(cursor);
    }

    if (!haveCursor || !placement_.valid || !placement_.panelVisible) {
        ResetHover();
        return;
    }

    const PopoverContent& content = popoverContent_;
    const bool overClock = CursorOverClock(placement_, cursor);
    // The card stays open while the pointer travels from the clock to one of
    // the events, so its links can be clicked without the popover vanishing.
    // It also forgives a near miss: within a short distance of the card the
    // popover waits, and only a clear move away closes it.
    const int proximity = std::max(10, static_cast<int>((34.0 * ScreenScale()) + 0.5));
    const bool overPopover =
        tooltip_.IsVisible() && tooltip_.ContainsPoint(cursor, proximity);
    if (!overClock && !overPopover) {
        clickSuppressed_ = false;
        ResetHover();
        return;
    }

    // A click on the clock belongs to MATE: it opens the clock's own calendar.
    // Do not immediately cover that flyout with our own popover. Wait until
    // the pointer actually leaves the clock before offering the popover again.
    if (overClock) {
        if (buttons != 0) {
            clickSuppressed_ = true;
            ResetHover();
            return;
        }
        if (clickSuppressed_) {
            ResetHover();
            return;
        }
    }

    if (hoverSinceTick_ == 0) {
        hoverSinceTick_ = now;
    }

    // A click on the date belongs to MATE, so a pointer that is only passing
    // over it should not open the card. Require a short steady hover first.
    if (!tooltip_.IsVisible() && now - hoverSinceTick_ < kPopoverHoverDelayMs) {
        return;
    }

    // Do not open the popover with the local fallback while the first API
    // answer of the day is still on its way: when it lands a moment later the
    // card would visibly grow by a row (the Hijri date). A short wait keeps
    // the card stable; if the request takes longer, show the fallback anyway.
    if (!tooltip_.IsVisible() && !content.fromApi && calendar_.IsPending() &&
        now - hoverSinceTick_ < kPopoverDataWaitMs) {
        return;
    }

    if (!hovering_) {
        hovering_ = true;
        if (!tooltip_.IsVisible() &&
            tooltip_.Show(content, placement_.clock, placement_.monitor, ScreenScale())) {
            shownContent_ = content;
            hasShownContent_ = true;
        }
        return;
    }

    if (!tooltip_.IsVisible()) {
        if (tooltip_.Show(content, placement_.clock, placement_.monitor, ScreenScale())) {
            shownContent_ = content;
            hasShownContent_ = true;
        }
        return;
    }

    if (hasShownContent_ && !SameContent(shownContent_, content) &&
        tooltip_.Update(content, placement_.clock, placement_.monitor, ScreenScale())) {
        shownContent_ = content;
    }
}

void ClockApp::RefreshPopoverContent(const CalendarSnapshot& snapshot) {
    // The clock text is the one part of the content that moves while the app
    // runs, so it is refreshed on every tick; the card's Update() fires each
    // second the popover is open.
    popoverContent_.tehranClock = calendar_.TehranClockText();
    popoverContent_.timeSynced = calendar_.TimeIsSynced();

    // The day the whole card describes is today in Tehran, whatever timezone
    // the computer itself is set to.
    const Date today = calendar_.TehranToday();
    if (contentDayValid_ && SameDate(contentDay_, today) &&
        SameSnapshot(contentSnapshot_, snapshot)) {
        return;
    }
    popoverContent_ = MakePopoverContent(snapshot, today);
    popoverContent_.tehranClock = calendar_.TehranClockText();
    popoverContent_.timeSynced = calendar_.TimeIsSynced();
    contentSnapshot_ = snapshot;
    contentDay_ = today;
    contentDayValid_ = true;
}

void ClockApp::ResetHover() {
    hoverSinceTick_ = 0;
    hovering_ = false;
    hasShownContent_ = false;
    tooltip_.Hide();
}

// A click outside the popover closes it at once: the card leaves the screen
// without its closing animation, so the window that was just clicked is never
// left with a lingering topmost card in front of it. A click inside the card
// belongs to the card, so its links keep working.
void ClockApp::DismissForOutsideClick(Point screenPoint) {
    if (shuttingDown_) {
        return;
    }
    if (!tooltip_.IsVisible()) {
        return;
    }
    if (tooltip_.ContainsPoint(screenPoint)) {
        return;
    }
    tooltip_.HideNow();
    revealOnStart_ = false;
    ResetHover();
}

bool ClockApp::CursorOverClock(const ClockPlacement& placement, Point cursor) {
    return PtInRect(InflateRect(placement.clock, 1, 1), cursor);
}

void ClockApp::AddTrayIcon() {
    lastTrayRetryTick_ = SteadyMs();
    if (tray_.IsAdded()) {
        return;
    }
    if (tray_.Add([this] { ShowTrayMenu(); })) {
        const Date today = calendar_.TehranToday();
        trayDayShown_ = GregorianToJalali(today.year, today.month, today.day).day;
        tray_.UpdateDayNumber(trayDayShown_);
    }
}

void ClockApp::ShowTrayMenu() {
    if (menuOpen_ || shuttingDown_) {
        return;
    }
    menuOpen_ = true;
    ResetHover();

    GtkWidget* menu = gtk_menu_new();
    GtkWidget* startupItem = gtk_check_menu_item_new_with_label("اجرای خودکار هنگام ورود");
    gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(startupItem),
                                   StartupEntryEnabled() ? TRUE : FALSE);
    GtkWidget* exitItem = gtk_menu_item_new_with_label("خروج");
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), startupItem);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), gtk_separator_menu_item_new());
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), exitItem);
    gtk_widget_show_all(menu);

    g_signal_connect(startupItem, "toggled",
                     G_CALLBACK(+[](GtkCheckMenuItem* item, gpointer user) {
                         static_cast<ClockApp*>(user)->ToggleStartupEntry(
                             gtk_check_menu_item_get_active(item) == TRUE);
                     }),
                     this);
    g_signal_connect(exitItem, "activate",
                     G_CALLBACK(+[](GtkMenuItem*, gpointer user) {
                         static_cast<ClockApp*>(user)->Shutdown();
                         if (GtkApplication* app = static_cast<ClockApp*>(user)->app_) {
                             g_application_quit(G_APPLICATION(app));
                         }
                     }),
                     this);
    g_signal_connect(menu, "selection-done",
                     G_CALLBACK(+[](GtkMenu*, gpointer user) {
                         static_cast<ClockApp*>(user)->menuOpen_ = false;
                     }),
                     this);
    gtk_menu_popup_at_pointer(GTK_MENU(menu), nullptr);
}

void ClockApp::ToggleStartupEntry(bool enabled) {
    SetStartupEntry(enabled);
    RememberStartAtLogon(enabled);
}

}  // namespace linux_calendar
