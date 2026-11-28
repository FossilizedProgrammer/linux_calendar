#pragma once

// Finds every MATE panel clock applet on the running X session, in physical
// screen pixels, the way the Windows build located the taskbar clock through
// UI Automation. A background thread rescans the window tree about every
// 640 ms and publishes the placements for the hover logic.

#include <atomic>
#include <mutex>
#include <thread>
#include <vector>

#include "../util.hpp"

namespace linux_calendar {

// One panel's clock applet. panelWindow is the X window id of the panel the
// applet lives in; clock is the applet's rectangle in root coordinates.
struct ClockPlacement {
    unsigned long panelWindow = 0;
    Rect clock{};
    Rect monitor{};
    bool valid = false;
    bool panelVisible = true;
};

class PanelClockLocator {
public:
    PanelClockLocator() = default;
    ~PanelClockLocator();

    PanelClockLocator(const PanelClockLocator&) = delete;
    PanelClockLocator& operator=(const PanelClockLocator&) = delete;

    void Start();
    void Stop();

    std::vector<ClockPlacement> Placements() const;

private:
    void Run();

    std::thread thread_;
    std::atomic<bool> started_{false};
    std::atomic<bool> stop_{false};
    mutable std::mutex mutex_;
    std::vector<ClockPlacement> placements_;
};

}  // namespace linux_calendar
