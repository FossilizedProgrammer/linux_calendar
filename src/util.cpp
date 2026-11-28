#include "util.hpp"

#include <cstdlib>
#include <unistd.h>

#ifdef LINUX_CALENDAR_SOURCE_RESOURCE_DIR
#define LINUX_CALENDAR_HAS_SOURCE_DIR 1
#endif

namespace linux_calendar {

std::string FindResourceFile(const std::string& fileName) {
    const auto exists = [](const std::string& path) { return access(path.c_str(), R_OK) == 0; };

    // 1) Installed per-user data directory: ~/.local/share/linux_calendar (or
    //    $XDG_DATA_HOME/linux_calendar), where install.sh puts the font and icon.
    const char* dataHome = std::getenv("XDG_DATA_HOME");
    std::string dataDir;
    if (dataHome != nullptr && dataHome[0] != '\0') {
        dataDir = dataHome;
    } else {
        const char* home = std::getenv("HOME");
        if (home != nullptr && home[0] != '\0') {
            dataDir = std::string(home) + "/.local/share";
        }
    }
    if (!dataDir.empty()) {
        const std::string candidate = dataDir + "/linux_calendar/" + fileName;
        if (exists(candidate)) {
            return candidate;
        }
    }

    // 2) Next to the running executable: build/linux_calendar and ../resources, so a
    //    build-tree binary runs without installing first.
    char buffer[4096];
    const ssize_t length = readlink("/proc/self/exe", buffer, sizeof(buffer) - 1);
    if (length > 0) {
        buffer[length] = '\0';
        const std::string exeDir(buffer, static_cast<size_t>(length));
        const size_t slash = exeDir.rfind('/');
        const std::string dir = slash == std::string::npos ? "." : exeDir.substr(0, slash);
        for (const std::string& base : {dir + "/../resources", dir + "/resources", dir}) {
            const std::string candidate = base + "/" + fileName;
            if (exists(candidate)) {
                return candidate;
            }
        }
    }

#ifdef LINUX_CALENDAR_HAS_SOURCE_DIR
    // 3) The compile-time source fallback, for running straight from a build.
    const std::string candidate = std::string(LINUX_CALENDAR_SOURCE_RESOURCE_DIR) + "/" + fileName;
    if (exists(candidate)) {
        return candidate;
    }
#endif

    return {};
}

}  // namespace linux_calendar
