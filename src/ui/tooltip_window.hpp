#pragma once

// A compact milky-white popover that opens with the weekday name (red on
// holidays, with a small "امروز تعطیل است" note below it), followed by the
// official Tehran clock, the Jalali, Gregorian and Hijri dates and the day's
// events. Every event opens in the default browser: one with its own page
// goes to that page on time.ir, and one without a page is searched on Google.
// The day number is set large and centred in the free band on the left, and
// each event carries a bullet. Rendering is cairo + Pango on a transparent
// override-redirect GTK window; the native panel is left completely untouched.

#include <functional>
#include <vector>

#include <gtk/gtk.h>

#include "../graphics/card_motion.hpp"
#include "../calendar/native_calendar.hpp"
#include "../util.hpp"

namespace linux_calendar {

class TooltipWindow {
public:
    TooltipWindow() = default;
    ~TooltipWindow();

    TooltipWindow(const TooltipWindow&) = delete;
    TooltipWindow& operator=(const TooltipWindow&) = delete;

    bool Create();
    void Destroy();

    bool Show(const PopoverContent& content, const Rect& clock, const Rect& monitor, int scale);
    bool Update(const PopoverContent& content, const Rect& clock, const Rect& monitor, int scale);
    void Hide();
    // Takes the card off the screen at once, with no closing animation, for the
    // moments when another window has to take over immediately.
    void HideNow();
    bool IsVisible() const { return motion_.IsVisible(); }
    // Puts the open card back at the top of the topmost band if another window
    // has slipped above it.
    void EnsureTopMost();

    // True while the popover itself is under the point, so the caller can keep
    // it open while the pointer travels from the clock to one of the links. A
    // positive tolerance also accepts points up to that many pixels outside the
    // card, so a near miss does not close it. Screen points are physical pixels.
    bool ContainsPoint(Point screenPoint, int tolerance = 0) const;

private:
    // One clickable event row of the rendered card, in device pixels relative
    // to the window. url is empty when the occasion has no page of its own, in
    // which case a click searches its text on Google.
    struct LinkHit {
        Rect rect{};
        std::wstring url;
        std::wstring text;
        bool holiday = false;
    };

    void ComputeGeometry();
    void ApplyFrame();
    void ApplyInputShape();
    static gboolean DrawThunk(GtkWidget* widget, cairo_t* cr, gpointer user);
    static gboolean MotionThunk(GtkWidget* widget, GdkEventMotion* event, gpointer user);
    static gboolean ButtonThunk(GtkWidget* widget, GdkEventButton* event, gpointer user);
    static gboolean AnimTickThunk(gpointer user);
    gboolean HandleDraw(cairo_t* cr);
    gboolean HandleMotion(double x, double y);
    gboolean HandleButton(double x, double y);
    int HitTestLink(Point cardPoint) const;
    void StartAnimationTimer();
    void StopAnimationTimer();

    GtkWidget* window_ = nullptr;
    GdkCursor* handCursor_ = nullptr;
    GdkCursor* defaultCursor_ = nullptr;
    CardMotion motion_;
    unsigned animTickId_ = 0;

    // Content and geometry of the card as last rendered.
    PopoverContent content_;
    Rect clock_{};
    Rect monitor_{};
    int scale_ = 1;
    bool hasContent_ = false;

    // Window placement in physical screen pixels and the geometry inside it.
    int windowX_ = 0;
    int windowY_ = 0;
    int windowW_ = 0;
    int windowH_ = 0;
    int bodyLeft_ = 0;
    int bodyTop_ = 0;
    int bodyWidth_ = 0;
    int bodyHeight_ = 0;
    int arrowWidth_ = 0;
    int arrowHeight_ = 0;
    int arrowCenter_ = 0;
    int slideDistance_ = 6;
    bool above_ = true;
    bool hasAlpha_ = true;

    // Vertical landmarks inside the body, device pixels.
    int headerTop_ = 0;
    int headerHeight_ = 0;
    int holidayTop_ = 0;
    int timeTop_ = 0;
    int rowsTop_ = 0;
    int noteTop_ = 0;
    int noteHeight_ = 0;
    int blockBottom_ = 0;
    int bandLeft_ = 0;
    int bandWidth_ = 0;
    int eventsTop_ = 0;
    std::vector<LinkHit> links_;
    int hoveredLink_ = -1;
};

}  // namespace linux_calendar
