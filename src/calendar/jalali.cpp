#include "jalali.hpp"

#include <array>
#include <cstdio>
#include <cwchar>

namespace linux_calendar {
namespace {

constexpr std::array<int, 12> kGregorianMonthDays = {
    31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31,
};
constexpr std::array<int, 12> kJalaliMonthDays = {31, 31, 31, 31, 31, 31, 30, 30, 30, 30, 30, 29};
constexpr wchar_t kPersianDigits[] = L"۰۱۲۳۴۵۶۷۸۹";

bool IsGregorianLeap(int year) {
    return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
}

bool IsValidGregorianDate(int year, int month, int day) {
    if (year < 1600 || year > 9999 || month < 1 || month > 12 || day < 1) {
        return false;
    }
    int maxDay = kGregorianMonthDays[static_cast<size_t>(month - 1)];
    if (month == 2 && IsGregorianLeap(year)) {
        maxDay = 29;
    }
    return day <= maxDay;
}

}  // namespace

Date GregorianToJalali(int year, int month, int day) {
    if (!IsValidGregorianDate(year, month, day)) {
        return {};
    }

    const int gy = year - 1600;
    const int gm = month - 1;
    const int gd = day - 1;

    int gregorianDayNumber = (365 * gy) + ((gy + 3) / 4) - ((gy + 99) / 100) + ((gy + 399) / 400);
    for (int i = 0; i < gm; ++i) {
        gregorianDayNumber += kGregorianMonthDays[static_cast<size_t>(i)];
    }
    if (gm > 1 && IsGregorianLeap(year)) {
        ++gregorianDayNumber;
    }
    gregorianDayNumber += gd;

    int jalaliDayNumber = gregorianDayNumber - 79;
    const int cycle = jalaliDayNumber / 12053;
    jalaliDayNumber %= 12053;

    int jalaliYear = 979 + (33 * cycle) + (4 * (jalaliDayNumber / 1461));
    jalaliDayNumber %= 1461;
    if (jalaliDayNumber >= 366) {
        jalaliYear += (jalaliDayNumber - 1) / 365;
        jalaliDayNumber = (jalaliDayNumber - 1) % 365;
    }

    int jalaliMonth = 0;
    while (jalaliMonth < 11 &&
           jalaliDayNumber >= kJalaliMonthDays[static_cast<size_t>(jalaliMonth)]) {
        jalaliDayNumber -= kJalaliMonthDays[static_cast<size_t>(jalaliMonth)];
        ++jalaliMonth;
    }

    return {jalaliYear, jalaliMonth + 1, jalaliDayNumber + 1};
}

std::wstring FormatDate(const Date& date) {
    wchar_t buffer[32] = {};
    std::swprintf(buffer, 32, L"%04d/%02d/%02d", date.year, date.month, date.day);
    return buffer;
}

std::wstring ToPersianDigits(std::wstring_view text) {
    std::wstring result;
    result.reserve(text.size());
    for (wchar_t const ch : text) {
        if (ch >= L'0' && ch <= L'9') {
            result.push_back(kPersianDigits[ch - L'0']);
        } else {
            result.push_back(ch);
        }
    }
    return result;
}

}  // namespace linux_calendar
