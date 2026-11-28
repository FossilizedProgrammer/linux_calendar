#pragma once

// The run-at-login entry (an autostart .desktop file) that the tray menu
// toggles, and the separate remembered preference so an "off" choice survives
// restarts — the same two stores the Windows build kept in the registry.

#include <string>

namespace linux_calendar {

std::string CurrentExecutablePath();

// The autostart entry in ~/.config/autostart.
bool StartupEntryEnabled();
bool SetStartupEntry(bool enabled);

// The remembered preference in ~/.config/linux_calendar/settings.ini (default: on).
bool StartAtLogonPreferred();
void RememberStartAtLogon(bool enabled);

}  // namespace linux_calendar
