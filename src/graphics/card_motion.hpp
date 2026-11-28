#pragma once

#include <cstdint>

namespace linux_calendar {

// The fade/slide entrance and exit every card shares. This is the port of the
// DirectComposition-driven Windows class: on Linux the same cubic ease-out is
// computed here and the owning GTK window applies the returned alpha (window
// opacity) and vertical offset (window position) on each animation tick.
class CardMotion {
public:
    enum class Phase : std::uint8_t {
        Hidden,
        Showing,
        Shown,
        Hiding,
    };

    CardMotion() = default;

    // direction is the sign applied to the slide offset: +1 slides downward,
    // -1 upward, matching whether the card sits above or below its anchor.
    void BeginShow(int slideDistance, int direction, double durationMs = 125.0);
    void BeginHide(int startAlpha, int slideDistance, int direction, double durationMs = 85.0);
    void HideNow();

    bool IsVisible() const { return phase_ != Phase::Hidden; }
    bool IsAnimating() const { return phase_ == Phase::Showing || phase_ == Phase::Hiding; }
    Phase phase() const { return phase_; }
    int alpha() const { return alpha_; }
    int offset() const { return offset_; }

    // Sets the frame the window should present right now, without changing the
    // phase (used when only the content or hover state changed and the card
    // must not restart its animation).
    void ApplyFrame(int alpha, int offset);

    // Advances the transition by the time elapsed since it began. Returns
    // true on the tick that finishes it.
    bool Tick();

private:
    static double NowMs();

    Phase phase_ = Phase::Hidden;
    double startTick_ = 0;
    int hideStartAlpha_ = 255;
    int slideDistance_ = 6;
    int direction_ = 1;
    double showDurationMs_ = 125.0;
    double hideDurationMs_ = 85.0;
    int alpha_ = 0;
    int offset_ = 0;
};

}  // namespace linux_calendar
