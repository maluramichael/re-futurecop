// re-futurecop-launcher.exe: the launcher of anvil ("Big Box", docs/launcher-ui.md there) with the controls of
// futurecop_launcher.h. Play writes what was changed to futurecop.ini beside the program and starts futurecop.exe.
// Switches for runs without a mouse: -data, -ini, -set <id>=<value>, -save, -play, -tab <page or number>,
// -shot <png>, -quit, -background, -size WxH, -scale N.
#include <windows.h>

#include <cstdlib>

#include "futurecop_launcher.h"

#pragma comment(linker,                                                                        \
                "/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' " \
                "version='6.0.0.0' processorArchitecture='x86' publicKeyToken='6595b64144ccf1df' language='*'\"")

// A window program: no console opens beside the launcher.
int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    re::launcher::ui::BoxView view(fcop::launcher::theme());
    fcop::launcher::Launcher launcher(fcop::launcher::info(), view);
    return re::launcher::ui::run(launcher, view, __argc, __argv);
}
