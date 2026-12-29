// re-futurecop-launcher (.exe on Windows): the launcher of anvil (docs/launcher-ui.md there) with the controls of
// futurecop_launcher.h. Play writes what was changed to futurecop.ini beside the program and starts futurecop.
// Switches for runs without a mouse: -data, -ini, -set <id>=<value>, -save, -play, -tab <page or number>,
// -shot <png>, -quit, -background, -size WxH, -scale N.
#ifdef _WIN32
#include <windows.h>

#include <cstdlib>
#endif

#include "futurecop_launcher.h"

#ifdef _WIN32
#pragma comment(linker,                                                                        \
                "/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' " \
                "version='6.0.0.0' processorArchitecture='x86' publicKeyToken='6595b64144ccf1df' language='*'\"")
#endif

namespace {

int start(int argc, char** argv) {
    re::launcher::ui::BoxView view(fcop::launcher::theme());
    fcop::launcher::Launcher launcher(fcop::launcher::info(), view);
    return re::launcher::ui::run(launcher, view, argc, argv);
}

}  // namespace

#ifdef _WIN32
// A window program: no console opens beside the launcher.
int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    return start(__argc, __argv);
}
#else
int main(int argc, char** argv) {
    return start(argc, argv);
}
#endif
