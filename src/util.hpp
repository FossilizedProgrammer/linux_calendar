#pragma once

// Small helpers shared across the Linux port: monotonic time, the local
// Gregorian date, UTF-8 conversion for the std::wstring strings the calendar
// layer speaks, and the RECT/POINT style geometry the Windows original used.

#include <chrono>
#include <string>
#include <string_view>

#include "calendar/jalali.hpp"

namespace linux_calendar {

struct Point {
    int x = 0;
    int y = 0;
};

struct Rect {
    int left = 0;
    int top = 0;
    int right = 0;
    int bottom = 0;

    int width() const { return right - left; }
    int height() const { return bottom - top; }
    bool contains(Point p) const {
        return p.x >= left && p.x < right && p.y >= top && p.y < bottom;
    }
};

inline Rect InflateRect(Rect rect, int dx, int dy) {
    return Rect{rect.left - dx, rect.top - dy, rect.right + dx, rect.bottom + dy};
}

inline bool PtInRect(const Rect& rect, Point point) {
    return rect.contains(point);
}

// Monotonic milliseconds, the replacement for GetTickCount64.
inline unsigned long long SteadyMs() {
    const auto now = std::chrono::steady_clock::now().time_since_epoch();
    return static_cast<unsigned long long>(
        std::chrono::duration_cast<std::chrono::milliseconds>(now).count());
}

// Encodes UTF-32 wchar_t text as UTF-8, for handing the calendar layer's
// strings to GTK/Pango.
inline std::string Utf8FromWide(std::wstring_view text) {
    std::string out;
    out.reserve(text.size());
    for (const wchar_t ch : text) {
        const uint32_t c = static_cast<uint32_t>(ch);
        if (c < 0x80) {
            out.push_back(static_cast<char>(c));
        } else if (c < 0x800) {
            out.push_back(static_cast<char>(0xC0 | (c >> 6)));
            out.push_back(static_cast<char>(0x80 | (c & 0x3F)));
        } else if (c < 0x10000) {
            out.push_back(static_cast<char>(0xE0 | (c >> 12)));
            out.push_back(static_cast<char>(0x80 | ((c >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (c & 0x3F)));
        } else {
            out.push_back(static_cast<char>(0xF0 | (c >> 18)));
            out.push_back(static_cast<char>(0x80 | ((c >> 12) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | ((c >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (c & 0x3F)));
        }
    }
    return out;
}

// Locates the bundled resources (Vazirmatn font, app icon): first the
// installed per-user data directory, then paths relative to the running
// executable, then the build-time source fallback.
std::string FindResourceFile(const std::string& fileName);

}  // namespace linux_calendar
