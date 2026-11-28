#pragma once

// Shared painting helpers for the popover card and the tray icon: the milky
// gradient body, the border, hairline separators and the Pango text plumbing
// with the embedded Vazirmatn UI font.

#include <string>

#include <cairo.h>
#include <pango/pango-layout.h>
#include <pango/pango-font.h>

namespace linux_calendar {

// Loads the bundled Vazirmatn UI font into fontconfig once, before the first
// Pango layout is created. Returns false when the font file is missing, in
// which case the system default Persian font is used instead.
bool LoadCardFont();

// The font family Pango should use; "Vazirmatn UI" when the bundled font was
// registered, otherwise the desktop default.
const char* CardFontFamily();

struct Rgb {
    double r;
    double g;
    double b;
};

// Colors from the Direct2D brushes of the original.
constexpr Rgb kCardTop{255.0 / 255.0, 253.0 / 255.0, 248.0 / 255.0};
constexpr Rgb kCardBottom{246.0 / 255.0, 240.0 / 255.0, 229.0 / 255.0};
constexpr Rgb kBorder{221.0 / 255.0, 211.0 / 255.0, 196.0 / 255.0};
constexpr Rgb kText{37.0 / 255.0, 33.0 / 255.0, 28.0 / 255.0};
constexpr Rgb kOccasionText{63.0 / 255.0, 57.0 / 255.0, 49.0 / 255.0};
constexpr Rgb kRed{190.0 / 255.0, 43.0 / 255.0, 43.0 / 255.0};
constexpr Rgb kSeparator{231.0 / 255.0, 223.0 / 255.0, 211.0 / 255.0};
constexpr Rgb kLink{150.0 / 255.0, 94.0 / 255.0, 42.0 / 255.0};
constexpr Rgb kDayNumber{168.0 / 255.0, 128.0 / 255.0, 80.0 / 255.0};
constexpr Rgb kMuted{122.0 / 255.0, 110.0 / 255.0, 93.0 / 255.0};
constexpr Rgb kCheckGreen{45.0 / 255.0, 120.0 / 255.0, 78.0 / 255.0};
constexpr Rgb kSupportFill{255.0 / 255.0, 252.0 / 255.0, 246.0 / 255.0};
constexpr Rgb kSupportBorder{236.0 / 255.0, 227.0 / 255.0, 213.0 / 255.0};

// DIP → device pixels with the per-value minimum the original enforced.
inline int Px(double dip, double scale, int minimum) {
    const int value = static_cast<int>(dip * scale + 0.5);
    return value > minimum ? value : minimum;
}

PangoLayout* CreateLayout(cairo_t* cr, double pxSize);

// A lazily created scratch context for measuring text outside the draw cycle.
cairo_t* ScratchContext();

struct TextMetrics {
    double width = 0;
    double height = 0;
    double baseline = 0;  // first line baseline from the layout top
};

// Measures a single text run; when wrapWidth > 0 the text wraps at that width.
TextMetrics Measure(cairo_t* cr, double pxSize, const std::string& utf8, double wrapWidth = 0.0);

void DrawLayout(cairo_t* cr, PangoLayout* layout, const std::string& utf8, double x, double y,
                Rgb color, bool rtl, int wrapWidth);

// Rounded card body with the vertical milky gradient and 1px border.
void DrawCardBody(cairo_t* cr, double x, double y, double width, double height, double radius);

// Draws one line of text with its right edge at rightX, vertically centred in
// the box [top, top + boxHeight].
void DrawRightText(cairo_t* cr, double pxSize, const std::string& utf8, double rightX, double top,
                   double boxHeight, Rgb color);

// Solid triangle pointing down or up, matching the gradient stop nearest the
// card edge, with 1px stroked slanted edges.
void DrawArrow(cairo_t* cr, double centerX, double baseY, double width, double height,
               bool pointsDown);

void DrawSeparator(cairo_t* cr, double x1, double y, double x2);

// A filled circle bullet, as used by the occasion rows.
void DrawBullet(cairo_t* cr, double centerX, double centerY, double radius, Rgb color);

}  // namespace linux_calendar
