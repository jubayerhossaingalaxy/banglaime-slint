// Suborno Slint UI host. Bridges Slint screens to the existing
// SettingsStore (src/platform/windows/tsf) in the full build; this
// entry point runs the Settings window standalone for design review.
#include "settings.h"
#include "installer.h"
#include <cstring>

int main(int argc, char** argv) {
    const bool installer = argc > 1 && std::strcmp(argv[1], "--installer") == 0;
    if (installer) {
        auto ui = InstallerWindow::create();
        ui->run();
    } else {
        auto ui = SettingsWindow::create();
        ui->on_save([] { /* persist via SettingsStore */ });
        ui->on_cancel([] { slint::quit_event_loop(); });
        ui->run();
    }
    return 0;
}
