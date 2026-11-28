#include "tehran_time.hpp"

#include <ctime>

#include <cstdio>
#include <cstring>

namespace linux_calendar {

long long NetworkClock::BootMs() {
    timespec now{};
    clock_gettime(CLOCK_BOOTTIME, &now);
    return static_cast<long long>(now.tv_sec) * 1000 + now.tv_nsec / 1000000;
}

void NetworkClock::Synchronize(long long serverUtcMs) {
    if (serverUtcMs <= 0) {
        return;
    }
    std::lock_guard<std::mutex> const lock(mutex_);
    offsetMs_ = serverUtcMs - BootMs();
    synced_ = true;
}

long long NetworkClock::UtcNowMs() const {
    std::lock_guard<std::mutex> const lock(mutex_);
    if (synced_) {
        return BootMs() + offsetMs_;
    }
    const long long systemSeconds = static_cast<long long>(time(nullptr));
    return systemSeconds * 1000;
}

bool NetworkClock::IsSynced() const {
    std::lock_guard<std::mutex> const lock(mutex_);
    return synced_;
}

CivilTime NetworkClock::TehranNow() const {
    const long long utcMs = UtcNowMs();
    const time_t tehranSeconds = static_cast<time_t>(utcMs / 1000 + kTehranOffsetSeconds);
    std::tm civil{};
    gmtime_r(&tehranSeconds, &civil);
    CivilTime result;
    result.date = Date{civil.tm_year + 1900, civil.tm_mon + 1, civil.tm_mday};
    result.hour = civil.tm_hour;
    result.minute = civil.tm_min;
    result.second = civil.tm_sec;
    return result;
}

Date NetworkClock::TehranToday() const {
    return TehranNow().date;
}

bool ParseHttpDateUtc(const std::string& value, long long& utcMs) {
    // "Wdy, DD Mon YYYY HH:MM:SS GMT" (or a +HHMM zone). The weekday and the
    // zone carry no information needed here.
    static const char* const kMonths[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                            "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    const char* cursor = value.c_str();
    while (*cursor != '\0' && *cursor != ',') {
        ++cursor;
    }
    if (*cursor == ',') {
        ++cursor;
    }
    int day = 0;
    int year = 0;
    int hour = 0;
    int minute = 0;
    int second = 0;
    char month[4] = {};
    if (std::sscanf(cursor, " %d %3s %d %d:%d:%d", &day, month, &year, &hour, &minute,
                    &second) != 6) {
        return false;
    }
    int monthIndex = -1;
    for (int index = 0; index < 12; ++index) {
        if (std::strncmp(month, kMonths[index], 3) == 0) {
            monthIndex = index;
            break;
        }
    }
    if (monthIndex < 0 || year < 1900 || year > 2200 || day < 1 || day > 31 || hour < 0 ||
        hour > 23 || minute < 0 || minute > 59 || second < 0 || second > 60) {
        return false;
    }
    std::tm civil{};
    civil.tm_year = year - 1900;
    civil.tm_mon = monthIndex;
    civil.tm_mday = day;
    civil.tm_hour = hour;
    civil.tm_min = minute;
    civil.tm_sec = second;
    const time_t utc = timegm(&civil);
    if (utc < 0) {
        return false;
    }
    utcMs = static_cast<long long>(utc) * 1000;
    return true;
}

std::wstring PersianClockText(const CivilTime& time) {
    wchar_t buffer[16] = {};
    std::swprintf(buffer, 16, L"%02d:%02d:%02d", time.hour, time.minute, time.second);
    return ToPersianDigits(buffer);
}

}  // namespace linux_calendar
