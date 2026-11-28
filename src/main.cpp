#include <glib.h>
#include <gtk/gtk.h>

#include <cstring>
#include <string>
#include <vector>

#include "clock_app.hpp"

int main(int argc, char** argv) {
    bool revealOnStart = false;
    std::vector<char*> cleanArgv;
    cleanArgv.push_back(argv[0]);
    for (int index = 1; index < argc; ++index) {
        if (std::strcmp(argv[index], "--after-install") == 0) {
            revealOnStart = true;
        } else {
            cleanArgv.push_back(argv[index]);
        }
    }
    int cleanArgc = static_cast<int>(cleanArgv.size());
    char** cleanArgvPtr = cleanArgv.data();

    GtkApplication* app = gtk_application_new("org.linuxcalendar.App", G_APPLICATION_DEFAULT_FLAGS);

    static linux_calendar::ClockApp clockApp;
    if (revealOnStart) {
        clockApp.SetRevealOnStart();
    }

    g_signal_connect(app, "startup",
                     G_CALLBACK(+[](GtkApplication* application, gpointer) {
                         if (!static_cast<linux_calendar::ClockApp*>(g_object_get_data(
                                 G_OBJECT(application), "linux_calendar-app"))
                                  ->Initialize(application)) {
                             g_printerr("راه‌اندازی linux_calendar ممکن نشد.\n");
                             g_application_quit(G_APPLICATION(application));
                         }
                     }),
                     nullptr);
    g_signal_connect(app, "activate", G_CALLBACK(+[](GtkApplication*, gpointer) {}), nullptr);
    g_object_set_data(G_OBJECT(app), "linux_calendar-app", &clockApp);

    // A second copy is refused by the application id: its run() forwards
    // activate to the primary and exits, mirroring the instance mutex.
    const int status = g_application_run(G_APPLICATION(app), cleanArgc, cleanArgvPtr);
    g_object_unref(app);
    return status;
}
