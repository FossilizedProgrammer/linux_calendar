#pragma once

#include <string>
#include <vector>

#include "calendar_service.hpp"
#include "jalali.hpp"

namespace linux_calendar {

struct PopoverContent {
    Date jalali{};
    Date gregorian{};
    Date hijri{};
    bool hasHijri = false;
    std::wstring jalaliMonthName;
    std::wstring gregorianMonthName;
    std::wstring hijriMonthName;
    // Persian name of the weekday, e.g. "یکشنبه". Always available, also when
    // the API is offline, because it only depends on the Gregorian date.
    std::wstring weekday;
    // The day's events in the order time.ir lists them, each with the address
    // of its own page on the site.
    std::vector<Occasion> occasions;
    bool holiday = false;
    bool holidayKnown = false;
    bool fromApi = false;
    // The current official Tehran clock (Persian digits), refreshed by the
    // caller while the popover is open; and whether that clock is anchored to
    // internet time rather than the computer's clock.
    std::wstring tehranClock;
    bool timeSynced = false;
};

// Builds the immediate fallback for the given Tehran date (Jalali, Gregorian
// and an approximate Hijri date). This is shown before the API responds, and
// remains the whole popover when it is offline.
PopoverContent MakeLocalPopoverContent(const Date& today);

// Merges the latest API snapshot with the given Tehran date. When the
// snapshot is missing or stale, the local fallback is returned unchanged.
PopoverContent MakePopoverContent(const CalendarSnapshot& snapshot, const Date& today);

}  // namespace linux_calendar
