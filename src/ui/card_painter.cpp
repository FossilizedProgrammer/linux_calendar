#include "card_painter.hpp"

#include <fontconfig/fontconfig.h>
#include <pango/pangocairo.h>

#include <cmath>

#include "../util.hpp"

namespace linux_calendar {

namespace {

bool g_fontLoaded = false;
bool g_fontAvailable = false;

const char* const kPreferredFamilies[] = {"Vazirmatn UI", "Vazirmatn"};

}  // namespace

bool LoadCardFont() {
    if (g_fontLoaded) {
        return g_fontAvailable;
    }
    g_fontLoaded = true;

    const std::string path = FindResourceFile("vazirmatn-ui-regular.ttf");
    if (path.empty()) {
        return false;
    }
    FcConfig* config = FcConfigGetCurrent();
    if (config == nullptr || !FcConfigAppFontAddFile(config, reinterpret_cast<const FcChar8*>(path.c_str()))) {
        return false;
    }
    g_fontAvailable = true;
    return true;
}

const char* CardFontFamily() {
    // FcConfigAppFontAddFile puts the bundled font ahead of the system
    // families with the same name, so a plain family request resolves to it.
    return g_fontAvailable ? kPreferredFamilies[0] : kPreferredFamilies[1];
}

PangoLayout* CreateLayout(cairo_t* cr, double pxSize) {
    PangoLayout* layout = pango_cairo_create_layout(cr);
    PangoFontDescription* description = pango_font_description_new();
    pango_font_description_set_family(description, CardFontFamily());
    pango_font_description_set_absolute_size(
        description, static_cast<int>(pxSize * PANGO_SCALE));
    pango_layout_set_font_description(layout, description);
    pango_font_description_free(description);
    return layout;
}

cairo_t* ScratchContext() {
    static cairo_surface_t* surface = nullptr;
    static cairo_t* cr = nullptr;
    if (cr == nullptr) {
        surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 16, 16);
        cr = cairo_create(surface);
    }
    return cr;
}

TextMetrics Measure(cairo_t* cr, double pxSize, const std::string& utf8, double wrapWidth) {
    PangoLayout* layout = CreateLayout(cr, pxSize);
    pango_layout_set_text(layout, utf8.c_str(), static_cast<int>(utf8.size()));
    if (wrapWidth > 0.0) {
        pango_layout_set_width(layout, static_cast<int>(wrapWidth * PANGO_SCALE));
        pango_layout_set_wrap(layout, PANGO_WRAP_WORD_CHAR);
    } else {
        pango_layout_set_width(layout, -1);
    }
    pango_layout_set_auto_dir(layout, TRUE);
    pango_layout_set_line_spacing(layout, 1.05);

    PangoRectangle ink{};
    pango_layout_get_pixel_extents(layout, nullptr, &ink);
    TextMetrics metrics;
    metrics.width = ink.width;
    metrics.height = ink.height;
    PangoLayoutIter* iter = pango_layout_get_iter(layout);
    if (iter != nullptr) {
        metrics.baseline = pango_layout_iter_get_baseline(iter) / static_cast<double>(PANGO_SCALE);
        pango_layout_iter_free(iter);
    }
    g_object_unref(layout);
    return metrics;
}

void DrawRightText(cairo_t* cr, double pxSize, const std::string& utf8, double rightX, double top,
                   double boxHeight, Rgb color) {
    const TextMetrics metrics = Measure(cr, pxSize, utf8);
    PangoLayout* layout = CreateLayout(cr, pxSize);
    pango_layout_set_text(layout, utf8.c_str(), static_cast<int>(utf8.size()));
    pango_layout_set_auto_dir(layout, TRUE);
    cairo_set_source_rgb(cr, color.r, color.g, color.b);
    cairo_move_to(cr, rightX - metrics.width, top + (boxHeight - metrics.height) / 2.0);
    pango_cairo_show_layout(cr, layout);
    g_object_unref(layout);
}

void DrawCardBody(cairo_t* cr, double x, double y, double width, double height, double radius) {
    cairo_save(cr);

    cairo_pattern_t* gradient = cairo_pattern_create_linear(x, y, x, y + height);
    cairo_pattern_add_color_stop_rgb(gradient, 0.0, kCardTop.r, kCardTop.g, kCardTop.b);
    cairo_pattern_add_color_stop_rgb(gradient, 1.0, kCardBottom.r, kCardBottom.g, kCardBottom.b);

    cairo_new_sub_path(cr);
    cairo_arc(cr, x + width - radius, y + radius, radius, -M_PI / 2.0, 0.0);
    cairo_arc(cr, x + width - radius, y + height - radius, radius, 0.0, M_PI / 2.0);
    cairo_arc(cr, x + radius, y + height - radius, radius, M_PI / 2.0, M_PI);
    cairo_arc(cr, x + radius, y + radius, radius, M_PI, M_PI * 1.5);
    cairo_close_path(cr);

    cairo_set_source(cr, gradient);
    cairo_fill_preserve(cr);
    cairo_pattern_destroy(gradient);

    cairo_set_source_rgb(cr, kBorder.r, kBorder.g, kBorder.b);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);
    cairo_restore(cr);
}

void DrawArrow(cairo_t* cr, double centerX, double baseY, double width, double height,
               bool pointsDown) {
    const double half = width / 2.0;
    const double baseInset = pointsDown ? baseY - 1.0 : baseY + 1.0;
    const double tip = pointsDown ? baseY + height : baseY - height;

    cairo_save(cr);
    cairo_move_to(cr, centerX - half, baseInset);
    cairo_line_to(cr, centerX + half, baseInset);
    cairo_line_to(cr, centerX, tip);
    cairo_close_path(cr);

    const Rgb fill = pointsDown ? kCardBottom : kCardTop;
    cairo_set_source_rgb(cr, fill.r, fill.g, fill.b);
    cairo_fill_preserve(cr);

    cairo_set_source_rgb(cr, kBorder.r, kBorder.g, kBorder.b);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);
    cairo_restore(cr);
}

void DrawSeparator(cairo_t* cr, double x1, double y, double x2) {
    cairo_save(cr);
    cairo_set_source_rgb(cr, kSeparator.r, kSeparator.g, kSeparator.b);
    cairo_set_line_width(cr, 1.0);
    cairo_move_to(cr, x1, y + 0.5);
    cairo_line_to(cr, x2, y + 0.5);
    cairo_stroke(cr);
    cairo_restore(cr);
}

void DrawBullet(cairo_t* cr, double centerX, double centerY, double radius, Rgb color) {
    cairo_save(cr);
    cairo_set_source_rgb(cr, color.r, color.g, color.b);
    cairo_arc(cr, centerX, centerY, radius, 0.0, M_PI * 2.0);
    cairo_fill(cr);
    cairo_restore(cr);
}

}  // namespace linux_calendar
