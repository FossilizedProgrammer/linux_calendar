#pragma once

namespace linux_calendar {

// Timing constants, ported from the Windows app_messages.hpp.
constexpr unsigned kPollIntervalMs = 50;

// How long a hover may wait for the first API answer of the day before the
// popover is shown with the local fallback instead.
constexpr unsigned long long kPopoverDataWaitMs = 1200;

// A pointer that only passes over the date on its way to a click must not
// flash the popover, so the card opens only after this much steady hover.
constexpr unsigned long long kPopoverHoverDelayMs = 500;

// Other topmost windows can slip above the cards now and then; they are put
// back on top this often while visible.
constexpr unsigned long long kTopMostReassertIntervalMs = 500;

constexpr unsigned long long kTrayRetryIntervalMs = 5000;

}  // namespace linux_calendar
