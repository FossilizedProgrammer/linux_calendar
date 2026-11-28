#include "startup_settings.hpp"

#include <glib.h>
#include <glib/gstdio.h>

#include <unistd.h>

#include <cerrno>
#include <fstream>
#include <string>

namespace linux_calendar {
namespace {

constexpr char kAutostartFileName[] = "linux_calendar.desktop";
constexpr char kSettingsFileName[] = "linux_calendar/settings.ini";

std::string ConfigDir() {
    return g_get_user_config_dir();
}

std::string AutostartFilePath() {
    return ConfigDir() + "/autostart/" + kAutostartFileName;
}

// The .desktop file the autostart entry points through, matching the
// application menu entry install.sh writes.
bool ApplicationDesktopFile(std::string& out) {
    const std::string exe = CurrentExecutablePath();
    if (exe.empty()) {
        return false;
    }
    out = "[Desktop Entry]\n"
          "Type=Application\n"
          "Name=\xD8\xB3\xD9\x87\xE2\x80\x8C\xDA\xAF\xD8\xA7\xD9\x87\n"
          "Comment=\xD8\xAA\xD8\xA7\xD8\xB1\xDB\x8C\xD8\xAE \xD8\xAE\xD9\x88\xD8\xB1\xD8\xB4"
          "\xDB\x8C\xD8\xAF\xDB\x8C\xD8\x8C \xD9\x82\xD9\x85\xD8\xB1\xDB\x8C\xD8\x8C \xD9\x85"
          "\xDB\x8C\xD9\x84\xD8\xA7\xD8\xAF\xDB\x8C \xD8\xA8\xD9\x87 \xD9\x87\xD9\x85\xD8\xB1"
          "\xD8\xA7\xD9\x87 \xD9\x85\xD9\x86\xD8\xA7\xD8\xB3\xD8\xA8\xD8\xAA\xE2\x80\x8C\xD9\x87"
          "\xD8\xA7 \xD9\x88 \xD8\xAA\xD8\xB9\xD8\xB7\xDB\x8C\xD9\x84\xD8\xA7\xD8\xAA\n"
          "Exec=" + exe + "\n"
          "Terminal=false\n"
          "Categories=Utility;\n";
    return true;
}

}  // namespace

std::string CurrentExecutablePath() {
    char buffer[4096];
    const ssize_t length = readlink("/proc/self/exe", buffer, sizeof(buffer) - 1);
    if (length <= 0) {
        return {};
    }
    return std::string(buffer, static_cast<size_t>(length));
}

bool StartupEntryEnabled() {
    const std::string path = AutostartFilePath();
    std::ifstream file(path);
    if (!file.good()) {
        return false;
    }
    const std::string exe = CurrentExecutablePath();
    std::string line;
    while (std::getline(file, line)) {
        if (line.rfind("Exec=", 0) == 0 && !exe.empty() && line.substr(5) == exe) {
            return true;
        }
    }
    return false;
}

bool SetStartupEntry(bool enabled) {
    const std::string path = AutostartFilePath();
    if (!enabled) {
        if (g_remove(path.c_str()) == 0 || errno == ENOENT) {
            return true;
        }
        return false;
    }
    std::string content;
    if (!ApplicationDesktopFile(content)) {
        return false;
    }
    const std::string dir = ConfigDir() + "/autostart";
    g_mkdir_with_parents(dir.c_str(), 0755);
    std::ofstream file(path, std::ios::trunc);
    if (!file.good()) {
        return false;
    }
    file << content;
    return file.good();
}

bool StartAtLogonPreferred() {
    GKeyFile* keyFile = g_key_file_new();
    const std::string path = ConfigDir() + "/" + kSettingsFileName;
    bool preferred = true;
    if (g_key_file_load_from_file(keyFile, path.c_str(), G_KEY_FILE_NONE, nullptr)) {
        GError* error = nullptr;
        const gboolean value =
            g_key_file_get_boolean(keyFile, "settings", "startAtLogon", &error);
        if (error == nullptr) {
            preferred = value != FALSE;
        } else {
            g_error_free(error);
        }
    }
    g_key_file_free(keyFile);
    return preferred;
}

void RememberStartAtLogon(bool enabled) {
    GKeyFile* keyFile = g_key_file_new();
    g_key_file_set_boolean(keyFile, "settings", "startAtLogon", enabled ? TRUE : FALSE);
    gsize length = 0;
    gchar* data = g_key_file_to_data(keyFile, &length, nullptr);
    g_key_file_free(keyFile);
    if (data == nullptr) {
        return;
    }
    const std::string path = ConfigDir() + "/" + kSettingsFileName;
    const std::string dir = ConfigDir() + "/linux_calendar";
    g_mkdir_with_parents(dir.c_str(), 0755);
    GError* error = nullptr;
    g_file_set_contents(path.c_str(), data, static_cast<gssize>(length), &error);
    if (error != nullptr) {
        g_error_free(error);
    }
    g_free(data);
}

}  // namespace linux_calendar
