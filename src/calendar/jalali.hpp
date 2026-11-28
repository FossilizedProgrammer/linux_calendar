#pragma once

#include <string>
#include <string_view>

namespace linux_calendar {

struct Date {
    int year = 0;
    int month = 0;
    int day = 0;
};

// Converts a Gregorian date to the arithmetic Jalali (Persian solar) calendar.
// Valid for the range used by desktop panel dates. Returns {0, 0, 0} for
// invalid input.
Date GregorianToJalali(int year, int month, int day);

// Formats a date as yyyy/MM/dd with ASCII digits.
std::wstring FormatDate(const Date& date);

// Replaces ASCII digits with Persian digits. Other characters are unchanged.
std::wstring ToPersianDigits(std::wstring_view text);

}  // namespace linux_calendar
