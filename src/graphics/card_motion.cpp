#include "card_motion.hpp"

#include <algorithm>
#include <cmath>
#include <ctime>

namespace linux_calendar {

double CardMotion::NowMs() {
    timespec now{};
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (static_cast<double>(now.tv_sec) * 1000.0) + (static_cast<double>(now.tv_nsec) / 1e6);
}

void CardMotion::BeginShow(int slideDistance, int direction, double durationMs) {
    phase_ = Phase::Showing;
    startTick_ = NowMs();
    slideDistance_ = slideDistance;
    direction_ = direction;
    showDurationMs_ = durationMs;
    alpha_ = 0;
    ApplyFrame(0, slideDistance_);
}

void CardMotion::BeginHide(int startAlpha, int slideDistance, int direction, double durationMs) {
    hideStartAlpha_ = startAlpha;
    slideDistance_ = slideDistance;
    direction_ = direction;
    hideDurationMs_ = durationMs;
    phase_ = Phase::Hiding;
    startTick_ = NowMs();
}

void CardMotion::HideNow() {
    phase_ = Phase::Hidden;
    ApplyFrame(0, 0);
}

void CardMotion::ApplyFrame(int alpha, int offset) {
    alpha_ = std::clamp(alpha, 0, 255);
    offset_ = offset;
}

bool CardMotion::Tick() {
    if (phase_ != Phase::Showing && phase_ != Phase::Hiding) {
        return false;
    }

    const double duration = phase_ == Phase::Showing ? showDurationMs_ : hideDurationMs_;
    const double elapsed = NowMs() - startTick_;
    const double t = std::clamp(elapsed / duration, 0.0, 1.0);
    const double eased = 1.0 - std::pow(1.0 - t, 3.0);

    if (phase_ == Phase::Showing) {
        alpha_ = static_cast<int>(std::lround(255.0 * eased));
        offset_ = static_cast<int>(std::lround((1.0 - eased) * slideDistance_));
    } else {
        alpha_ = static_cast<int>(std::lround(hideStartAlpha_ * (1.0 - eased)));
        offset_ = static_cast<int>(std::lround(eased * slideDistance_ * 0.6));
    }

    const bool finished = t >= 1.0;
    if (finished) {
        phase_ = phase_ == Phase::Showing ? Phase::Shown : Phase::Hidden;
        if (phase_ == Phase::Shown) {
            alpha_ = 255;
        }
    }
    return finished;
}

}  // namespace linux_calendar
