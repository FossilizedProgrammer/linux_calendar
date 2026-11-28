#include "panel_clock_locator.hpp"

#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/extensions/Xrandr.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <string>
#include <thread>

namespace linux_calendar {
namespace {

// True when the X window's class hints identify a clock applet. On MATE the
// clock applet window carries the class ("clock-applet" "Clock-applet").
bool IsClockAppletClass(const char* name, const char* className) {
    const auto containsClock = [](const char* text) {
        if (text == nullptr) {
            return false;
        }
        std::string lower(text);
        std::transform(lower.begin(), lower.end(), lower.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return lower.find("clock") != std::string::npos;
    };
    return containsClock(name) || containsClock(className);
}

bool IsPanelClass(const char* name, const char* className) {
    const auto containsPanel = [](const char* text) {
        if (text == nullptr) {
            return false;
        }
        std::string lower(text);
        std::transform(lower.begin(), lower.end(), lower.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return lower.find("panel") != std::string::npos;
    };
    return containsPanel(name) || containsPanel(className);
}

// The X error handler must not kill the process when a window disappears
// mid-query; the scan simply skips that round.
bool g_xError = false;
int HandleXError(Display*, XErrorEvent*) {
    g_xError = true;
    return 0;
}

class XErrorGuard {
public:
    XErrorGuard(Display* display) : display_(display) {
        previous_ = XSetErrorHandler(HandleXError);
    }
    ~XErrorGuard() {
        XSetErrorHandler(previous_);
    }
    XErrorGuard(const XErrorGuard&) = delete;
    XErrorGuard& operator=(const XErrorGuard&) = delete;

    bool Happened() const { return g_xError; }

private:
    Display* display_ = nullptr;
    XErrorHandler previous_ = nullptr;
};

struct PanelWindow {
    Window window = 0;
    Rect bounds{};
};

Rect RootRectOf(Display* display, Window window, int width, int height) {
    int rootX = 0;
    int rootY = 0;
    Window child = 0;
    if (XTranslateCoordinates(display, window, DefaultRootWindow(display), 0, 0, &rootX, &rootY,
                              &child) == False) {
        return {};
    }
    return Rect{rootX, rootY, rootX + width, rootY + height};
}

// Walks a panel's descendants looking for the clock applet window. The panel
// nests its applet buttons a level or two deep.
bool FindClockInPanel(Display* display, Window panel, Rect panelBounds, Rect& result) {
    Window root = 0;
    Window parent = 0;
    Window* children = nullptr;
    unsigned int count = 0;
    if (XQueryTree(display, panel, &root, &parent, &children, &count) == 0) {
        return false;
    }
    bool found = false;
    for (unsigned int index = 0; index < count && !found; ++index) {
        const Window child = children[index];
        XClassHint classHint{};
        bool isClock = false;
        if (XGetClassHint(display, child, &classHint) != 0) {
            isClock = IsClockAppletClass(classHint.res_name, classHint.res_class);
            XFree(classHint.res_name);
            XFree(classHint.res_class);
        }
        if (isClock) {
            XWindowAttributes attributes{};
            if (XGetWindowAttributes(display, child, &attributes) != 0 &&
                attributes.map_state == IsViewable) {
                const Rect rect =
                    RootRectOf(display, child, attributes.width, attributes.height);
                const int width = rect.width();
                const int height = rect.height();
                // Sanity bounds, mirroring the Windows locator: the clock is a
                // smallish button inside the panel. The hidden 10x10 template
                // window every panel keeps fails this check.
                if (width >= 20 && width <= 500 && height >= 15 && height <= 160 &&
                    rect.right > panelBounds.left && rect.left < panelBounds.right) {
                    result = rect;
                    found = true;
                }
            }
            continue;
        }
        // The clock may sit deeper in the hierarchy (inside a container).
        Window innerRoot = 0;
        Window innerParent = 0;
        Window* innerChildren = nullptr;
        unsigned int innerCount = 0;
        if (XQueryTree(display, child, &innerRoot, &innerParent, &innerChildren, &innerCount) !=
            0) {
            for (unsigned int inner = 0; inner < innerCount && !found; ++inner) {
                XClassHint innerHint{};
                if (XGetClassHint(display, innerChildren[inner], &innerHint) != 0) {
                    const bool clock =
                        IsClockAppletClass(innerHint.res_name, innerHint.res_class);
                    XFree(innerHint.res_name);
                    XFree(innerHint.res_class);
                    if (clock) {
                        XWindowAttributes attributes{};
                        if (XGetWindowAttributes(display, innerChildren[inner], &attributes) !=
                                0 &&
                            attributes.map_state == IsViewable) {
                            const Rect rect = RootRectOf(display, innerChildren[inner],
                                                         attributes.width, attributes.height);
                            const int width = rect.width();
                            const int height = rect.height();
                            if (width >= 20 && width <= 500 && height >= 15 && height <= 160 &&
                                rect.right > panelBounds.left &&
                                rect.left < panelBounds.right) {
                                result = rect;
                                found = true;
                            }
                        }
                    }
                }
            }
            XFree(innerChildren);
        }
    }
    XFree(children);
    return found;
}

}  // namespace

PanelClockLocator::~PanelClockLocator() {
    Stop();
}

void PanelClockLocator::Start() {
    if (started_.exchange(true)) {
        return;
    }
    stop_.store(false);
    thread_ = std::thread(&PanelClockLocator::Run, this);
}

void PanelClockLocator::Stop() {
    stop_.store(true);
    if (thread_.joinable()) {
        thread_.join();
    }
    started_.store(false);
}

std::vector<ClockPlacement> PanelClockLocator::Placements() const {
    std::lock_guard<std::mutex> const lock(mutex_);
    return placements_;
}

void PanelClockLocator::Run() {
    Display* display = XOpenDisplay(nullptr);
    if (display == nullptr) {
        return;
    }
    const Window root = DefaultRootWindow(display);
    {
        XErrorGuard guard(display);
        (void)guard;
    }

    while (!stop_.load()) {
        XErrorGuard guard(display);
        std::vector<ClockPlacement> found;

        // The monitors, for anchoring and clamping the card.
        std::vector<Rect> monitors;
        {
            XRRMonitorInfo* infos = nullptr;
            int monitorCount = 0;
            infos = XRRGetMonitors(display, root, True, &monitorCount);
            if (infos != nullptr && monitorCount > 0) {
                for (int index = 0; index < monitorCount; ++index) {
                    monitors.push_back(Rect{infos[index].x, infos[index].y,
                                            infos[index].x + infos[index].width,
                                            infos[index].y + infos[index].height});
                }
                XRRFreeMonitors(infos);
            }
        }
        if (monitors.empty()) {
            XWindowAttributes rootAttributes{};
            if (XGetWindowAttributes(display, root, &rootAttributes) != 0) {
                monitors.push_back(Rect{0, 0, rootAttributes.width, rootAttributes.height});
            }
        }

        // Every mate-panel top-level, then its clock applet below it.
        Window rootReturn = 0;
        Window parentReturn = 0;
        Window* topLevelWindows = nullptr;
        unsigned int topLevelCount = 0;
        if (XQueryTree(display, root, &rootReturn, &parentReturn, &topLevelWindows,
                       &topLevelCount) != 0) {
            for (unsigned int index = 0; index < topLevelCount; ++index) {
                const Window topLevel = topLevelWindows[index];
                XClassHint classHint{};
                if (XGetClassHint(display, topLevel, &classHint) == 0) {
                    continue;
                }
                const bool panel = IsPanelClass(classHint.res_name, classHint.res_class);
                XFree(classHint.res_name);
                XFree(classHint.res_class);
                if (!panel) {
                    continue;
                }

                XWindowAttributes attributes{};
                if (XGetWindowAttributes(display, topLevel, &attributes) == 0 ||
                    attributes.map_state != IsViewable) {
                    continue;
                }
                const Rect panelBounds = RootRectOf(display, topLevel, attributes.width,
                                                    attributes.height);

                Rect clockRect{};
                if (!FindClockInPanel(display, topLevel, panelBounds, clockRect)) {
                    continue;
                }

                ClockPlacement placement;
                placement.panelWindow = static_cast<unsigned long>(topLevel);
                placement.clock = clockRect;
                placement.panelVisible = true;

                // The monitor that holds the clock's centre, for anchoring.
                const Point center{(clockRect.left + clockRect.right) / 2,
                                   (clockRect.top + clockRect.bottom) / 2};
                for (const Rect& monitor : monitors) {
                    if (PtInRect(monitor, center)) {
                        placement.monitor = monitor;
                        break;
                    }
                }
                if (placement.monitor.width() <= 0) {
                    placement.monitor = monitors.empty() ? Rect{} : monitors.front();
                }
                placement.valid = placement.monitor.width() > 0;
                found.push_back(placement);
            }
            XFree(topLevelWindows);
        }

        if (!guard.Happened()) {
            std::lock_guard<std::mutex> const lock(mutex_);
            placements_ = std::move(found);
        }

        // Sleep in short slices so Stop() joins quickly, like the Windows
        // locator thread.
        for (int slice = 0; slice < 8 && !stop_.load(); ++slice) {
            std::this_thread::sleep_for(std::chrono::milliseconds(80));
        }
    }

    XCloseDisplay(display);
}

}  // namespace linux_calendar
