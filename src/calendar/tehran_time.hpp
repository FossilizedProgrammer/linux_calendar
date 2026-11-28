#pragma once

// The app's time basis: the official Tehran civil time (UTC+03:30 all year,
// no daylight saving) anchored to internet time. The wall clock of the
// computer is never used as a timezone basis: whenever an HTTP response
// carries a Date header, the offset between that server time and this
// machine's suspend-safe monotonic clock is stored, and every date and time
// shown afterwards is derived from it. Without a sync (e.g. offline) the
// computer's clock, still read as UTC, feeds the same Tehran conversion.

#include <mutex>
#include <string>

#include "jalali.hpp"

namespace linux_calendar {

constexpr int kTehranOffsetSeconds = 3 * 3600 + 30 * 60;  // +03:30, no DST

struct CivilTime {
    Date date{};
    int hour = 0;
    int minute = 0;
    int second = 0;
};

class NetworkClock {
public:
    NetworkClock() = default;

    // Anchors an internet UTC timestamp (milliseconds, e.g. from the HTTP
    // Date header of the last response) to this machine's monotonic clock.
    void Synchronize(long long serverUtcMs);

    // Best-known UTC time in milliseconds: internet-synced when a response
    // has arrived, the computer clock otherwise.
    long long UtcNowMs() const;

    bool IsSynced() const;

    // The official Tehran civil time of UtcNowMs().
    CivilTime TehranNow() const;
    Date TehranToday() const;

private:
    static long long BootMs();  // CLOCK_BOOTTIME: keeps counting through sleep

    mutable std::mutex mutex_;
    long long offsetMs_ = 0;
    bool synced_ = false;
};

// Parses an RFC 7231 Date header value ("Sat, 28 Nov 2026 23:49:00 GMT" or a
// numeric zone) into UTC milliseconds; returns false when it does not match.
bool ParseHttpDateUtc(const std::string& value, long long& utcMs);

// "HH:MM:SS" with Persian digits, for the popover's clock row.
std::wstring PersianClockText(const CivilTime& time);

}  // namespace linux_calendar
