#pragma once

#include <memory>
#include <string>
#include <vector>

#include "jalali.hpp"

namespace linux_calendar {

// One of the day's events exactly as time.ir lists it, together with the
// address of its own page on the site.
struct Occasion {
    std::wstring text;
    std::wstring url;
    // True when the site's item carries the "__holiday" class, i.e. the day is
    // an official holiday and this occasion is the reason.
    bool holiday = false;
};

struct CalendarSnapshot {
    bool valid = false;
    Date jalali{};
    Date gregorian{};
    Date hijri{};
    std::wstring jalaliMonthName;
    std::wstring hijriMonthName;
    std::vector<Occasion> occasions;
    bool holiday = false;
};

// Scrapes https://www.time.ir/today on a worker thread for the three dates and
// the day's events. The UI always stays responsive; when the request fails the
// popover simply keeps the locally calculated Jalali and Gregorian dates.
//
// Every successful response also anchors the app's clock to the internet
// through the HTTP Date header, so the dates and the official Tehran clock
// are derived from internet time instead of the computer's timezone settings.
class CalendarService {
public:
    CalendarService();
    ~CalendarService();

    CalendarService(const CalendarService&) = delete;
    CalendarService& operator=(const CalendarService&) = delete;

    void Start();
    void Stop();
    void RequestToday();
    CalendarSnapshot Snapshot() const;

    // True while a request is queued or in flight, i.e. the UI may receive a
    // snapshot change at any moment.
    bool IsPending() const;

    // The official Tehran civil time, from the internet-anchored clock.
    Date TehranToday() const;
    std::wstring TehranClockText() const;
    bool TimeIsSynced() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace linux_calendar
