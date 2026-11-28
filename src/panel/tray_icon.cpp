#include "tray_icon.hpp"

#include <cairo.h>
#include <pango/pangocairo.h>

#include <cmath>
#include <cstdio>

#include "../calendar/jalali.hpp"
#include "../ui/card_painter.hpp"
#include "../util.hpp"

namespace linux_calendar {

TrayIcon::~TrayIcon() {
    Remove();
}

void TrayIcon::ActivateThunk(GtkStatusIcon*, gpointer user) {
    auto* self = static_cast<TrayIcon*>(user);
    if (self->onMenu_) {
        self->onMenu_();
    }
}

void TrayIcon::PopupMenuThunk(GtkStatusIcon*, guint, guint, gpointer user) {
    auto* self = static_cast<TrayIcon*>(user);
    if (self->onMenu_) {
        self->onMenu_();
    }
}

bool TrayIcon::Add(std::function<void()> onMenu) {
    if (icon_ != nullptr) {
        return true;
    }
    icon_ = gtk_status_icon_new();
    if (icon_ == nullptr) {
        return false;
    }
    gtk_status_icon_set_title(icon_, "linux_calendar");
    gtk_status_icon_set_tooltip_text(icon_, "linux_calendar");
    onMenu_ = std::move(onMenu);
    g_signal_connect(icon_, "activate", G_CALLBACK(ActivateThunk), this);
    g_signal_connect(icon_, "popup-menu", G_CALLBACK(PopupMenuThunk), this);
    return true;
}

// Draws the tray image: a rounded calendar page with a red header band, two
// binding tabs and the day number in Persian digits. Rendered large and left
// to the panel to scale down.
void TrayIcon::UpdateDayNumber(int day) {
    if (icon_ == nullptr) {
        return;
    }
    LoadCardFont();

    constexpr int kSize = 128;
    cairo_surface_t* surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, kSize, kSize);
    cairo_t* cr = cairo_create(surface);

    const double margin = 8.0;
    const double radius = 22.0;
    const double width = kSize - margin * 2.0;
    const double headerHeight = 40.0;

    const auto bodyPath = [&] {
        cairo_new_sub_path(cr);
        cairo_arc(cr, margin + width - radius, margin + radius, radius, -M_PI / 2.0, 0.0);
        cairo_arc(cr, margin + width - radius, margin + width - radius, radius, 0.0, M_PI / 2.0);
        cairo_arc(cr, margin + radius, margin + width - radius, radius, M_PI / 2.0, M_PI);
        cairo_arc(cr, margin + radius, margin + radius, radius, M_PI, M_PI * 1.5);
        cairo_close_path(cr);
    };

    // The cream page with its thin border.
    bodyPath();
    cairo_set_source_rgb(cr, kCardTop.r, kCardTop.g, kCardTop.b);
    cairo_fill_preserve(cr);
    cairo_set_source_rgb(cr, kBorder.r, kBorder.g, kBorder.b);
    cairo_set_line_width(cr, 2.0);
    cairo_stroke(cr);

    // The red header band, clipped to the page's rounded shape.
    cairo_save(cr);
    bodyPath();
    cairo_clip(cr);
    cairo_rectangle(cr, margin, margin, width, headerHeight);
    cairo_set_source_rgb(cr, kRed.r, kRed.g, kRed.b);
    cairo_fill(cr);
    cairo_restore(cr);

    // The two binding tabs over the band.
    const auto tab = [&](double centerX) {
        const double tabWidth = 12.0;
        const double tabHeight = 22.0;
        const double x = centerX - tabWidth / 2.0;
        const double y = margin + headerHeight / 2.0 - tabHeight / 2.0;
        const double r = 4.0;
        cairo_new_sub_path(cr);
        cairo_arc(cr, x + tabWidth - r, y + r, r, -M_PI / 2.0, 0.0);
        cairo_arc(cr, x + tabWidth - r, y + tabHeight - r, r, 0.0, M_PI / 2.0);
        cairo_arc(cr, x + r, y + tabHeight - r, r, M_PI / 2.0, M_PI);
        cairo_arc(cr, x + r, y + r, r, M_PI, M_PI * 1.5);
        cairo_close_path(cr);
        cairo_set_source_rgb(cr, kCardTop.r, kCardTop.g, kCardTop.b);
        cairo_fill_preserve(cr);
        cairo_set_source_rgb(cr, kBorder.r, kBorder.g, kBorder.b);
        cairo_set_line_width(cr, 2.0);
        cairo_stroke(cr);
    };
    tab(margin + width * 0.32);
    tab(margin + width * 0.68);

    // The day number, centred in the page below the band.
    wchar_t digits[8] = {};
    std::swprintf(digits, 8, L"%d", day);
    const std::string text = Utf8FromWide(ToPersianDigits(digits));
    PangoLayout* layout = pango_cairo_create_layout(cr);
    PangoFontDescription* description = pango_font_description_new();
    pango_font_description_set_family(description, CardFontFamily());
    pango_font_description_set_absolute_size(description, 56 * PANGO_SCALE);
    pango_layout_set_font_description(layout, description);
    pango_font_description_free(description);
    pango_layout_set_text(layout, text.c_str(), static_cast<int>(text.size()));
    int textWidth = 0;
    int textHeight = 0;
    pango_layout_get_pixel_size(layout, &textWidth, &textHeight);
    cairo_set_source_rgb(cr, kText.r, kText.g, kText.b);
    cairo_move_to(cr, (kSize - textWidth) / 2.0,
                 margin + headerHeight +
                     (width - headerHeight - static_cast<double>(textHeight)) / 2.0);
    pango_cairo_show_layout(cr, layout);
    g_object_unref(layout);

    GdkPixbuf* pixbuf = gdk_pixbuf_get_from_surface(surface, 0, 0, kSize, kSize);
    cairo_destroy(cr);
    cairo_surface_destroy(surface);
    if (pixbuf != nullptr) {
        gtk_status_icon_set_from_pixbuf(icon_, pixbuf);
        g_object_unref(pixbuf);
    }
}

void TrayIcon::Remove() {
    if (icon_ != nullptr) {
        gtk_status_icon_set_visible(icon_, FALSE);
        g_object_unref(icon_);
        icon_ = nullptr;
    }
}

}  // namespace linux_calendar
