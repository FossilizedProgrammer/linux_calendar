#include "tooltip_window.hpp"

#include <gtk/gtk.h>

#include <algorithm>
#include <cmath>
#include <numeric>
#include <string>

#include "card_painter.hpp"
#include "../calendar/jalali.hpp"
#include "../util.hpp"

namespace linux_calendar {
namespace {

// Shown when today's page was never downloaded or parsed, so the dates and the
// holiday state come from the local conversion rather than the site.
constexpr wchar_t kOfflineNote[] =
    L"داده‌های time.ir دریافت نشده است؛ تاریخ‌ها تقریبی و با دقت کمتر محاسبه "
    L"شده‌اند.";

constexpr wchar_t kHolidayNote[] = L"امروز تعطیل است";

constexpr wchar_t kTehranClockLabel[] = L"به وقتِ تهران";

struct DateRow {
    std::wstring date;
    std::wstring month;
};

// URL-encodes the occasion text as a Google search query, keeping the RFC 3986
// unreserved characters and turning spaces into plus signs.
std::string GoogleSearchUrl(const std::wstring& text) {
    std::string url = "https://www.google.com/search?q=";
    const std::string utf8 = Utf8FromWide(text);
    static const char kHexDigits[] = "0123456789ABCDEF";
    for (const char character : utf8) {
        const unsigned char byte = static_cast<unsigned char>(character);
        const bool unreserved = (byte >= 'A' && byte <= 'Z') || (byte >= 'a' && byte <= 'z') ||
                                (byte >= '0' && byte <= '9') || byte == '-' || byte == '_' ||
                                byte == '.' || byte == '~';
        if (unreserved) {
            url.push_back(static_cast<char>(byte));
        } else if (byte == ' ') {
            url.push_back('+');
        } else {
            url.push_back('%');
            url.push_back(kHexDigits[byte >> 4U]);
            url.push_back(kHexDigits[byte & 0xFU]);
        }
    }
    return url;
}

void OpenInBrowser(const std::string& url) {
    if (url.empty()) {
        return;
    }
    GError* error = nullptr;
    g_app_info_launch_default_for_uri(url.c_str(), nullptr, &error);
    if (error != nullptr) {
        g_error_free(error);
    }
}

}  // namespace

TooltipWindow::~TooltipWindow() {
    Destroy();
}

bool TooltipWindow::Create() {
    if (window_ != nullptr) {
        return true;
    }
    LoadCardFont();

    window_ = gtk_window_new(GTK_WINDOW_POPUP);
    gtk_window_set_decorated(GTK_WINDOW(window_), FALSE);
    gtk_window_set_accept_focus(GTK_WINDOW(window_), FALSE);
    gtk_window_set_focus_on_map(GTK_WINDOW(window_), FALSE);
    gtk_widget_set_app_paintable(window_, TRUE);

    GdkVisual* visual = gdk_screen_get_rgba_visual(gdk_screen_get_default());
    hasAlpha_ = visual != nullptr;
    if (visual != nullptr) {
        gtk_widget_set_visual(window_, visual);
    }

    gtk_widget_add_events(window_, GDK_POINTER_MOTION_MASK | GDK_BUTTON_PRESS_MASK |
                                       GDK_BUTTON_RELEASE_MASK | GDK_ENTER_NOTIFY_MASK |
                                       GDK_LEAVE_NOTIFY_MASK);

    g_signal_connect(window_, "draw", G_CALLBACK(DrawThunk), this);
    g_signal_connect(window_, "motion-notify-event", G_CALLBACK(MotionThunk), this);
    g_signal_connect(window_, "button-press-event", G_CALLBACK(ButtonThunk), this);
    g_signal_connect(window_, "button-release-event", G_CALLBACK(ButtonThunk), this);

    GdkDisplay* display = gdk_display_get_default();
    handCursor_ = gdk_cursor_new_from_name(display, "hand2");
    defaultCursor_ = gdk_cursor_new_from_name(display, "default");
    return window_ != nullptr;
}

void TooltipWindow::Destroy() {
    StopAnimationTimer();
    if (window_ != nullptr) {
        gtk_widget_destroy(window_);
        window_ = nullptr;
    }
    if (handCursor_ != nullptr) {
        g_object_unref(handCursor_);
        handCursor_ = nullptr;
    }
    if (defaultCursor_ != nullptr) {
        g_object_unref(defaultCursor_);
        defaultCursor_ = nullptr;
    }
}

void TooltipWindow::ComputeGeometry() {
    const double s = scale_;
    cairo_t* cr = ScratchContext();

    const int margin = Px(12, s, 8);
    const int padding = Px(15, s, 11);
    const int rowHeight = Px(29, s, 21);
    const int radius = Px(15, s, 9);
    arrowWidth_ = Px(14, s, 10);
    arrowHeight_ = Px(8, s, 6);
    const int gap = Px(6, s, 4);
    const int headerGap = Px(7, s, 4);
    const int holidayGap = Px(3, s, 2);
    const int holidayHeight = Px(21, s, 16);
    const int noteGap = Px(7, s, 4);
    const int separatorGap = Px(6, s, 4);
    const int eventGap = Px(3, s, 2);
    const int bulletSpace = Px(13, s, 9);
    // The air between the last row and the card's bottom edge.
    const int bottomGap = Px(12, s, 6);

    std::vector<DateRow> rows;
    rows.push_back({ToPersianDigits(FormatDate(content_.jalali)), content_.jalaliMonthName});
    rows.push_back({ToPersianDigits(FormatDate(content_.gregorian)), content_.gregorianMonthName});
    if (content_.hasHijri) {
        rows.push_back({ToPersianDigits(FormatDate(content_.hijri)), content_.hijriMonthName});
    }

    // The header box is exactly as tall as the weekday line.
    int headerHeight = static_cast<int>(
        std::ceil(Measure(cr, 18.0 * s, Utf8FromWide(content_.weekday)).height));
    if (headerHeight <= 0) {
        headerHeight = Px(26, s, 19);
    }
    headerHeight_ = headerHeight;

    const int minimumBodyWidth = Px(248, s, 248);
    const int bodyWidth =
        std::min(std::max(minimumBodyWidth, static_cast<int>(std::lround(340.0 * s))),
                 std::max(minimumBodyWidth, monitor_.width() - (margin * 4)));
    bodyWidth_ = bodyWidth;

    // The offline note is wrapped over as many lines as it needs.
    int noteHeight = 0;
    if (!content_.fromApi) {
        noteHeight = static_cast<int>(
            std::ceil(Measure(cr, 11.5 * s, Utf8FromWide(kOfflineNote), bodyWidth - (padding * 2))
                          .height +
                      1.0));
    }
    noteHeight_ = noteHeight;

    // The occasions without text are dropped; the rest get a wrapped layout.
    std::vector<const Occasion*> events;
    for (const Occasion& occasion : content_.occasions) {
        if (!occasion.text.empty()) {
            events.push_back(&occasion);
        }
    }
    std::vector<int> eventHeights;
    for (const Occasion* occasion : events) {
        const double height = std::max(
            1.0, std::ceil(Measure(cr, 12.0 * s, Utf8FromWide(occasion->text),
                                   bodyWidth - (padding * 2) - bulletSpace)
                               .height +
                           1.0));
        eventHeights.push_back(std::max(1, static_cast<int>(height)));
    }

    int contentHeight = headerHeight + headerGap + (static_cast<int>(rows.size()) * rowHeight);
    if (content_.holiday) {
        contentHeight += holidayGap + holidayHeight;
    }
    // The official Tehran clock takes one more row of its own.
    contentHeight += rowHeight;
    if (noteHeight > 0) {
        contentHeight += noteGap + noteHeight;
    }
    if (!eventHeights.empty()) {
        const int eventsHeight =
            static_cast<int>(std::accumulate(eventHeights.begin(), eventHeights.end(), 0)) +
            eventGap * static_cast<int>(eventHeights.size() - 1);
        contentHeight += separatorGap + 1 + padding + eventsHeight;
    }
    contentHeight += bottomGap;
    bodyHeight_ = std::max(padding + contentHeight, (padding * 2) + rowHeight);

    // The day number is measured first: the date columns start where its
    // column ends.
    wchar_t dayBuffer[8]{};
    std::swprintf(dayBuffer, 8, L"%d", content_.jalali.day);
    const std::string dayText = Utf8FromWide(ToPersianDigits(dayBuffer));
    const TextMetrics dayMetrics = Measure(cr, 54.0 * s, dayText);
    const double dayTextWidth = std::ceil(dayMetrics.width);
    const int dayColumnGap = std::max(3, Px(6, s, 6));
    const int dayColumnWidth =
        static_cast<int>(dayTextWidth > 0.0 ? dayTextWidth : 24.0 * s) + dayColumnGap;
    const int left = padding;
    const int right = bodyWidth - padding;
    const int contentLeft = left + dayColumnWidth;
    const int dateColumnWidth = static_cast<int>(90.0 * s);
    const int columnGap = static_cast<int>(8.0 * s);
    const int dateLeft = right - dateColumnWidth;
    const int monthRight = dateLeft - columnGap;

    // The band for the day number runs from the card's padding to the leftmost
    // glyph of the header and date rows, floored at the number's own width.
    double textLeftEdge = right;
    if (!content_.weekday.empty()) {
        const double weekdayWidth = Measure(cr, 18.0 * s, Utf8FromWide(content_.weekday)).width;
        if (weekdayWidth > 0.0) {
            textLeftEdge = std::min(textLeftEdge, right - weekdayWidth);
        }
    }
    if (!content_.tehranClock.empty()) {
        const double clockWidth = Measure(cr, 16.0 * s, Utf8FromWide(content_.tehranClock)).width;
        if (clockWidth > 0.0) {
            textLeftEdge = std::min(textLeftEdge, right - clockWidth);
        }
        const double labelWidth = Measure(cr, 12.0 * s, Utf8FromWide(kTehranClockLabel)).width;
        if (labelWidth > 0.0) {
            textLeftEdge = std::min(textLeftEdge, monthRight - labelWidth);
        }
    }
    for (const DateRow& row : rows) {
        const double dateWidth = Measure(cr, 16.0 * s, Utf8FromWide(row.date)).width;
        if (dateWidth > 0.0) {
            textLeftEdge = std::min(textLeftEdge, right - dateWidth);
        }
        const double monthWidth = Measure(cr, 16.0 * s, Utf8FromWide(row.month)).width;
        if (monthWidth > 0.0) {
            textLeftEdge = std::min(textLeftEdge, monthRight - monthWidth);
        }
    }
    textLeftEdge = std::max(textLeftEdge, static_cast<double>(contentLeft));
    bandLeft_ = left;
    bandWidth_ = static_cast<int>(
        std::max(dayTextWidth, textLeftEdge - dayColumnGap - static_cast<double>(left)));

    // Vertical landmarks, body-relative.
    int y = padding;
    headerTop_ = y;
    y += headerHeight + headerGap;
    if (content_.holiday) {
        holidayTop_ = y;
        y += holidayGap + holidayHeight;
    } else {
        holidayTop_ = -1;
    }
    timeTop_ = y;
    y += rowHeight;
    rowsTop_ = y;
    y += static_cast<int>(rows.size()) * rowHeight;
    if (noteHeight > 0) {
        noteTop_ = y;
        y += noteGap + noteHeight;
    } else {
        noteTop_ = -1;
    }
    blockBottom_ = y;

    // The occasion rows sit between a separator and the footer.
    links_.clear();
    if (!eventHeights.empty()) {
        y += separatorGap + 1 + padding;
        for (size_t index = 0; index < events.size(); ++index) {
            LinkHit hit;
            hit.rect = Rect{left, y, right, y + eventHeights[index]};
            hit.url = events[index]->url;
            hit.text = events[index]->text;
            hit.holiday = events[index]->holiday;
            links_.push_back(hit);
            y += eventHeights[index] + eventGap;
        }
    }

    // Placement: above the clock by default, below when the top would not fit.
    const int windowWidth = bodyWidth + (margin * 2);
    bodyLeft_ = margin;
    const int aboveHeight = margin + bodyHeight_ + arrowHeight_ + margin;
    const int aboveTargetY = clock_.top - gap - (margin + bodyHeight_ + arrowHeight_);
    const int belowHeight = margin + arrowHeight_ + bodyHeight_ + margin;
    above_ = true;
    if (aboveTargetY < monitor_.top + 2) {
        above_ = false;
    }
    if (!above_) {
        const int belowTargetY = clock_.bottom + gap - margin;
        if (belowTargetY + belowHeight > monitor_.bottom - 2) {
            above_ = true;
        }
    }

    const int clockCenter = (clock_.left + clock_.right) / 2;
    const int minimumX = monitor_.left + 2;
    int maximumX = monitor_.right - windowWidth - 2;
    maximumX = std::max(maximumX, minimumX);
    windowX_ = std::clamp(clockCenter - (windowWidth / 2), minimumX, maximumX);
    if (above_) {
        bodyTop_ = margin;
        windowY_ = std::max(monitor_.top + 2, aboveTargetY);
    } else {
        bodyTop_ = margin + arrowHeight_;
        windowY_ = clock_.bottom + gap - margin;
    }
    const int leftArrowLimit = bodyLeft_ + radius + (arrowWidth_ / 2);
    const int rightArrowLimit = bodyLeft_ + bodyWidth - radius - (arrowWidth_ / 2);
    arrowCenter_ = std::clamp(clockCenter - windowX_, leftArrowLimit, rightArrowLimit);
    windowW_ = windowWidth;
    windowH_ = above_ ? aboveHeight : belowHeight;
    slideDistance_ = std::max(4, static_cast<int>(std::lround(6.0 * s)));
}

void TooltipWindow::ApplyFrame() {
    if (window_ == nullptr || !gtk_widget_get_realized(window_)) {
        return;
    }
    GdkWindow* gdkWindow = gtk_widget_get_window(window_);
    if (gdkWindow == nullptr) {
        return;
    }
    if (hasAlpha_) {
        gdk_window_set_opacity(gdkWindow, motion_.alpha() / 255.0);
    }
    const int offsetY = above_ ? motion_.offset() : -motion_.offset();
    gdk_window_move(gdkWindow, windowX_ / scale_, (windowY_ + offsetY) / scale_);
}

void TooltipWindow::ApplyInputShape() {
    GdkWindow* gdkWindow = gtk_widget_get_window(window_);
    if (gdkWindow == nullptr) {
        return;
    }
    if (hasAlpha_) {
        // Clicks in the transparent margin and on the arrow fall through to the
        // window underneath; only the card body takes input.
        cairo_rectangle_int_t bodyRect{bodyLeft_ / scale_, bodyTop_ / scale_,
                                       std::max(1, bodyWidth_ / scale_),
                                       std::max(1, bodyHeight_ / scale_)};
        cairo_region_t* region = cairo_region_create_rectangle(&bodyRect);
        gdk_window_input_shape_combine_region(gdkWindow, region, 0, 0);
        cairo_region_destroy(region);
    } else {
        gdk_window_input_shape_combine_region(gdkWindow, nullptr, 0, 0);
    }
}

bool TooltipWindow::Show(const PopoverContent& content, const Rect& clock, const Rect& monitor,
                         int scale) {
    if (window_ == nullptr) {
        return false;
    }
    content_ = content;
    clock_ = clock;
    monitor_ = monitor;
    scale_ = scale > 0 ? scale : 1;
    hoveredLink_ = -1;

    GdkVisual* visual = gdk_screen_get_rgba_visual(gdk_screen_get_default());
    hasAlpha_ = visual != nullptr;
    if (visual != nullptr && gtk_widget_get_visual(window_) != visual) {
        gtk_widget_set_visual(window_, visual);
    }

    ComputeGeometry();
    hasContent_ = true;

    gtk_window_resize(GTK_WINDOW(window_), std::max(1, windowW_ / scale_),
                      std::max(1, windowH_ / scale_));
    gtk_widget_show(window_);
    ApplyInputShape();

    motion_.BeginShow(slideDistance_, above_ ? +1 : -1);
    ApplyFrame();
    StartAnimationTimer();
    return true;
}

bool TooltipWindow::Update(const PopoverContent& content, const Rect& clock, const Rect& monitor,
                           int scale) {
    if (window_ == nullptr) {
        return false;
    }
    if (!IsVisible()) {
        return Show(content, clock, monitor, scale);
    }
    content_ = content;
    clock_ = clock;
    monitor_ = monitor;
    scale_ = scale > 0 ? scale : 1;
    hoveredLink_ = -1;
    ComputeGeometry();

    gtk_window_resize(GTK_WINDOW(window_), std::max(1, windowW_ / scale_),
                      std::max(1, windowH_ / scale_));
    ApplyInputShape();
    motion_.ApplyFrame(motion_.alpha(), motion_.offset());
    ApplyFrame();
    gtk_widget_queue_draw(window_);
    return true;
}

void TooltipWindow::Hide() {
    if (!IsVisible()) {
        return;
    }
    if (!hasAlpha_) {
        HideNow();
        return;
    }
    motion_.BeginHide(motion_.alpha(), slideDistance_, above_ ? +1 : -1);
    StartAnimationTimer();
}

void TooltipWindow::HideNow() {
    StopAnimationTimer();
    motion_.HideNow();
    if (window_ != nullptr && gtk_widget_get_realized(window_)) {
        gtk_widget_hide(window_);
        GdkWindow* gdkWindow = gtk_widget_get_window(window_);
        if (gdkWindow != nullptr) {
            gdk_window_set_opacity(gdkWindow, 1.0);
        }
    }
}

void TooltipWindow::EnsureTopMost() {
    if (window_ == nullptr || !gtk_widget_get_realized(window_)) {
        return;
    }
    GdkWindow* gdkWindow = gtk_widget_get_window(window_);
    if (gdkWindow != nullptr && gdk_window_is_visible(gdkWindow)) {
        gdk_window_raise(gdkWindow);
    }
}

bool TooltipWindow::ContainsPoint(Point screenPoint, int tolerance) const {
    if (!IsVisible()) {
        return false;
    }
    const Rect windowRect{windowX_, windowY_, windowX_ + windowW_, windowY_ + windowH_};
    return PtInRect(InflateRect(windowRect, tolerance, tolerance), screenPoint);
}

void TooltipWindow::StartAnimationTimer() {
    if (animTickId_ != 0) {
        return;
    }
    animTickId_ = g_timeout_add(15, AnimTickThunk, this);
}

void TooltipWindow::StopAnimationTimer() {
    if (animTickId_ != 0) {
        g_source_remove(animTickId_);
        animTickId_ = 0;
    }
}

gboolean TooltipWindow::AnimTickThunk(gpointer user) {
    auto* self = static_cast<TooltipWindow*>(user);
    self->motion_.Tick();
    self->ApplyFrame();
    if (!self->motion_.IsAnimating()) {
        self->animTickId_ = 0;
        if (self->motion_.phase() == CardMotion::Phase::Hidden && self->window_ != nullptr &&
            gtk_widget_get_realized(self->window_)) {
            gtk_widget_hide(self->window_);
        }
        return FALSE;  // stop the timer
    }
    return TRUE;
}

int TooltipWindow::HitTestLink(Point cardPoint) const {
    for (size_t index = 0; index < links_.size(); ++index) {
        if (PtInRect(links_[index].rect, cardPoint)) {
            return static_cast<int>(index);
        }
    }
    return -1;
}

gboolean TooltipWindow::DrawThunk(GtkWidget*, cairo_t* cr, gpointer user) {
    return static_cast<TooltipWindow*>(user)->HandleDraw(cr);
}

gboolean TooltipWindow::HandleDraw(cairo_t* cr) {
    if (!hasContent_) {
        return TRUE;
    }
    const double s = scale_;
    const int padding = Px(15, s, 11);
    const int rowHeight = Px(29, s, 21);
    const int radius = Px(15, s, 9);
    const int holidayHeight = Px(21, s, 16);
    const int separatorGap = Px(6, s, 4);
    const int eventGap = Px(3, s, 2);
    const int bulletSpace = Px(13, s, 9);

    // Everything below is computed in device pixels; the GTK draw context is
    // already scaled by the window scale factor, so undo that first.
    cairo_save(cr);
    cairo_scale(cr, 1.0 / s, 1.0 / s);

    // Clear the whole window to fully transparent: a popup window's backing
    // store starts undefined.
    cairo_set_operator(cr, CAIRO_OPERATOR_SOURCE);
    cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.0);
    cairo_paint(cr);
    cairo_set_operator(cr, CAIRO_OPERATOR_OVER);

    if (hasAlpha_) {
        DrawCardBody(cr, bodyLeft_, bodyTop_, bodyWidth_, bodyHeight_, radius);
        // The arrow fill starts one pixel inside the body so it does not paint
        // over the border seam.
        const double baseY = above_ ? bodyTop_ + bodyHeight_ - 1.0 : bodyTop_ + 1.0;
        DrawArrow(cr, arrowCenter_, baseY, arrowWidth_, arrowHeight_, above_);
    } else {
        // No compositor: no transparent margins, no arrow, hard edges.
        DrawCardBody(cr, 0, 0, windowW_, windowH_, 0);
    }

    const double bodyX = hasAlpha_ ? bodyLeft_ : 0.0;
    const double bodyY = hasAlpha_ ? bodyTop_ : 0.0;
    const double left = bodyX + padding;
    const double right = bodyX + bodyWidth_ - padding;

    std::vector<DateRow> rows;
    rows.push_back({ToPersianDigits(FormatDate(content_.jalali)), content_.jalaliMonthName});
    rows.push_back({ToPersianDigits(FormatDate(content_.gregorian)), content_.gregorianMonthName});
    if (content_.hasHijri) {
        rows.push_back({ToPersianDigits(FormatDate(content_.hijri)), content_.hijriMonthName});
    }

    // The day number column; the numeric dates sit flush right and the month
    // names left of them.
    wchar_t dayBuffer[8]{};
    std::swprintf(dayBuffer, 8, L"%d", content_.jalali.day);
    const std::string dayText = Utf8FromWide(ToPersianDigits(dayBuffer));
    const TextMetrics dayMetrics = Measure(cr, 54.0 * s, dayText);
    const double dayTextWidth = std::ceil(dayMetrics.width);
    const double dayTextHeight = std::max(1.0, std::ceil(dayMetrics.height));
    const int dayColumnGap = std::max(3, Px(6, s, 6));
    const double dayColumnWidth = (dayTextWidth > 0.0 ? dayTextWidth : 24.0 * s) + dayColumnGap;
    const double contentLeft = left + dayColumnWidth;
    const double dateColumnWidth = 90.0 * s;
    const double columnGap = 8.0 * s;
    const double dateLeft = right - dateColumnWidth;
    const double monthRight = dateLeft - columnGap;

    double textLeftEdge = right;
    if (!content_.weekday.empty()) {
        const double weekdayWidth = Measure(cr, 18.0 * s, Utf8FromWide(content_.weekday)).width;
        if (weekdayWidth > 0.0) {
            textLeftEdge = std::min(textLeftEdge, right - weekdayWidth);
        }
    }
    for (const DateRow& row : rows) {
        const double dateWidth = Measure(cr, 16.0 * s, Utf8FromWide(row.date)).width;
        if (dateWidth > 0.0) {
            textLeftEdge = std::min(textLeftEdge, right - dateWidth);
        }
        const double monthWidth = Measure(cr, 16.0 * s, Utf8FromWide(row.month)).width;
        if (monthWidth > 0.0) {
            textLeftEdge = std::min(textLeftEdge, monthRight - monthWidth);
        }
    }
    textLeftEdge = std::max(textLeftEdge, contentLeft);
    const double dayBandWidth =
        std::max(dayTextWidth, textLeftEdge - dayColumnGap - static_cast<double>(padding));

    // Weekday, red on holidays.
    if (!content_.weekday.empty()) {
        DrawRightText(cr, 18.0 * s, Utf8FromWide(content_.weekday), right, bodyY + headerTop_,
                         headerHeight_, content_.holiday ? kRed : kText);
    }

    // The holiday note under the weekday, in red.
    if (holidayTop_ >= 0) {
        DrawRightText(cr, 12.5 * s, Utf8FromWide(kHolidayNote), right, bodyY + holidayTop_,
                         holidayHeight, kRed);
    }

    // The official Tehran clock, refreshed live while the card is open: the
    // digits sit in the date column and the label to their left, mirroring
    // the date rows.
    if (!content_.tehranClock.empty()) {
        const double top = bodyY + timeTop_;
        DrawRightText(cr, 16.0 * s, Utf8FromWide(content_.tehranClock), right, top, rowHeight,
                      kText);
        DrawRightText(cr, 12.0 * s, Utf8FromWide(kTehranClockLabel), monthRight, top,
                      rowHeight, kMuted);
    }

    // The three date rows: numeric date flush right in its column, month name
    // to the left of it, both vertically centred.
    for (size_t index = 0; index < rows.size(); ++index) {
        const double top = bodyY + rowsTop_ + (static_cast<double>(index) * rowHeight);
        DrawRightText(cr, 16.0 * s, Utf8FromWide(rows[index].date), right, top, rowHeight,
                         kText);
        DrawRightText(cr, 16.0 * s, Utf8FromWide(rows[index].month), monthRight, top, rowHeight,
                         kText);
    }

    // The offline note closes the date block, at the card's left padding.
    if (noteTop_ >= 0 && !content_.fromApi) {
        std::wstring note = kOfflineNote;
        if (!content_.timeSynced) {
            note += L" ساعتِ رسمی هم بر اساسِ ساعتِ رایانه است.";
        }
        PangoLayout* noteLayout = CreateLayout(cr, 11.5 * s);
        pango_layout_set_text(noteLayout, Utf8FromWide(note).c_str(), -1);
        pango_layout_set_width(noteLayout,
                               static_cast<int>((bodyWidth_ - (padding * 2)) * PANGO_SCALE));
        pango_layout_set_wrap(noteLayout, PANGO_WRAP_WORD_CHAR);
        pango_layout_set_auto_dir(noteLayout, TRUE);
        pango_layout_set_line_spacing(noteLayout, 1.05);
        cairo_set_source_rgb(cr, kLink.r, kLink.g, kLink.b);
        cairo_move_to(cr, left, bodyY + noteTop_);
        pango_cairo_show_layout(cr, noteLayout);
        g_object_unref(noteLayout);
    }

    // The day number is the quiet counterweight: large, low contrast, centred
    // both ways in the free band on the left.
    {
        PangoLayout* layout = CreateLayout(cr, 54.0 * s);
        pango_layout_set_text(layout, dayText.c_str(), -1);
        pango_layout_set_width(layout, static_cast<int>(dayBandWidth * PANGO_SCALE));
        pango_layout_set_alignment(layout, PANGO_ALIGN_CENTER);
        pango_layout_set_auto_dir(layout, TRUE);
        const Rgb color = content_.holiday ? kRed : kDayNumber;
        cairo_set_source_rgb(cr, color.r, color.g, color.b);
        const double dayTop = (bodyY + headerTop_) +
                              std::max(0.0, (blockBottom_ - headerTop_ - dayTextHeight) / 2.0);
        cairo_move_to(cr, bodyX + bandLeft_, dayTop);
        pango_cairo_show_layout(cr, layout);
        g_object_unref(layout);
    }

    // The occasions, each with a bullet at the right edge of the card, between
    // a separator above and the footer below.
    if (!links_.empty()) {
        double y = bodyY + blockBottom_ + separatorGap;
        DrawSeparator(cr, left, y, right);
        y += 1.0 + padding;
        const double bulletRadius = std::max(1.5, 1.9 * s);
        const double bulletX = right - bulletRadius - (2.0 * s);
        for (size_t index = 0; index < links_.size(); ++index) {
            const LinkHit& hit = links_[index];
            const Rgb color = (hit.holiday || static_cast<int>(index) == hoveredLink_)
                                  ? kRed
                                  : kOccasionText;

            PangoLayout* layout = CreateLayout(cr, 12.0 * s);
            pango_layout_set_text(layout, Utf8FromWide(hit.text).c_str(), -1);
            pango_layout_set_width(
                layout,
                static_cast<int>((bodyWidth_ - (padding * 2) - bulletSpace) * PANGO_SCALE));
            pango_layout_set_wrap(layout, PANGO_WRAP_WORD_CHAR);
            pango_layout_set_auto_dir(layout, TRUE);
            pango_layout_set_line_spacing(layout, 1.05);
            cairo_set_source_rgb(cr, color.r, color.g, color.b);
            cairo_move_to(cr, left, bodyY + hit.rect.top);
            pango_cairo_show_layout(cr, layout);
            g_object_unref(layout);

            double firstLineCenter = 8.0 * s;
            const TextMetrics metrics =
                Measure(cr, 12.0 * s, Utf8FromWide(hit.text), bodyWidth_ - (padding * 2) - bulletSpace);
            if (metrics.baseline > 0.0) {
                firstLineCenter = std::max(4.0, metrics.baseline - (4.2 * s));
            }
            DrawBullet(cr, bulletX, bodyY + hit.rect.top + firstLineCenter, bulletRadius, color);
            y += static_cast<double>(hit.rect.bottom - hit.rect.top) + eventGap;
        }
    }

    cairo_restore(cr);
    return TRUE;
}

gboolean TooltipWindow::MotionThunk(GtkWidget*, GdkEventMotion* event, gpointer user) {
    auto* self = static_cast<TooltipWindow*>(user);
    return self->HandleMotion(event->x * self->scale_, event->y * self->scale_);
}

gboolean TooltipWindow::HandleMotion(double x, double y) {
    const Point cardPoint{static_cast<int>(x), static_cast<int>(y)};
    const int link = HitTestLink(cardPoint);
    if (link != hoveredLink_) {
        hoveredLink_ = link;
        if (window_ != nullptr && gtk_widget_get_realized(window_)) {
            gdk_window_set_cursor(gtk_widget_get_window(window_),
                                  link >= 0 ? handCursor_ : defaultCursor_);
        }
        gtk_widget_queue_draw(window_);
    }
    return TRUE;
}

gboolean TooltipWindow::ButtonThunk(GtkWidget*, GdkEventButton* event, gpointer user) {
    if (event->type != GDK_BUTTON_PRESS || event->button != 1) {
        return FALSE;
    }
    auto* self = static_cast<TooltipWindow*>(user);
    return self->HandleButton(event->x * self->scale_, event->y * self->scale_);
}

gboolean TooltipWindow::HandleButton(double x, double y) {
    const Point cardPoint{static_cast<int>(x), static_cast<int>(y)};
    const int link = HitTestLink(cardPoint);
    if (link >= 0) {
        const LinkHit& hit = links_[static_cast<size_t>(link)];
        if (!hit.url.empty()) {
            OpenInBrowser(Utf8FromWide(hit.url));
        } else {
            OpenInBrowser(GoogleSearchUrl(hit.text));
        }
        return TRUE;
    }
    return FALSE;
}

}  // namespace linux_calendar
