#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "data/game_data.h"
#include "platform/window.h"
#include "re/test.h"
#include "support.h"

using re::test::check;

namespace {

// Largest difference of any colour channel.
int difference(uint32_t a, uint32_t b) {
    int worst = 0;
    for (const int shift : {0, 8, 16}) {
        const int d = std::abs(static_cast<int>((a >> shift) & 0xFF) - static_cast<int>((b >> shift) & 0xFF));
        if (d > worst) worst = d;
    }
    return worst;
}

size_t differing(const fcop::Image& a, const fcop::Image& b, int tolerance) {
    if (a.width != b.width || a.height != b.height) return a.pixels.size() + 1;
    size_t n = 0;
    for (size_t i = 0; i < a.pixels.size(); ++i) n += difference(a.pixels[i], b.pixels[i]) > tolerance;
    return n;
}

fcop::Image gradient(int w, int h) {
    fcop::Image image{w, h, std::vector<uint32_t>(static_cast<size_t>(w) * h)};
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            image.pixels[static_cast<size_t>(y) * w + x] = ((x * 255 / w) << 16) | ((y * 255 / h) << 8) | 0x80;
    return image;
}

// Runs futurecop.exe next to the test, its stderr goes into text. Returns the exit code, -1 when it did not start.
int run_app(const std::wstring& args, std::string& text) {
    const std::wstring log = fcop::test::exe_folder() + L"\\test-app.log";
    SECURITY_ATTRIBUTES inherit = {sizeof(inherit), nullptr, TRUE};
    const HANDLE out = CreateFileW(log.c_str(), GENERIC_WRITE, FILE_SHARE_READ, &inherit, CREATE_ALWAYS, 0, nullptr);
    STARTUPINFOW si = {sizeof(si)};
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = si.hStdError = out;
    PROCESS_INFORMATION pi = {};
    std::wstring line = L"\"" + fcop::test::exe_folder() + L"\\futurecop.exe\" " + args;
    DWORD code = static_cast<DWORD>(-1);
    if (CreateProcessW(nullptr, line.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        if (WaitForSingleObject(pi.hProcess, 60000) != WAIT_OBJECT_0) TerminateProcess(pi.hProcess, 99);
        GetExitCodeProcess(pi.hProcess, &code);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
    CloseHandle(out);
    text.clear();
    if (FILE* f = _wfopen(log.c_str(), L"rb")) {
        char buf[512];
        for (size_t n; (n = std::fread(buf, 1, sizeof(buf), f)) > 0;) text.append(buf, n);
        std::fclose(f);
    }
    DeleteFileW(log.c_str());
    return static_cast<int>(code);
}

}  // namespace

RE_TEST(window_shows_picture_with_black_borders_off_screen) {
    const fcop::Image source = gradient(320, 240);
    fcop::Window window(L"test", 400, 240, source);
    check(MonitorFromWindow(window.handle(), MONITOR_DEFAULTTONULL) == nullptr, "background window is off all screens");
    fcop::Image frame;
    check(window.capture(frame) && frame.width == 400 && frame.height == 240, "capture has the client size");
    if (frame.pixels.size() != 400u * 240u) return;
    size_t borders = 0, inner = 0;
    for (int y = 0; y < 240; ++y)
        for (int x = 0; x < 400; ++x) {
            const uint32_t got = frame.pixels[static_cast<size_t>(y) * 400 + x];
            if (x < 40 || x >= 360)
                borders += difference(got, 0) > 0;
            else
                inner += difference(got, source.pixels[static_cast<size_t>(y) * 320 + x - 40]) > 2;
        }
    check(borders == 0, "borders are black");
    check(inner == 0, "picture is 1:1 in the middle");
}

RE_TEST_DATA(loading_picture_decodes_like_the_file) {
    const std::wstring path = fcop::test::wide(game_dir) + L"\\FCopLAPD\\missions\\Load.BMP";
    fcop::Image image;
    check(fcop::load_bmp(fcop::test::full_path(path), image), "Load.BMP loads");
    check(image.width == 640 && image.height == 480, "640x480");
    // Independent of load_bmp: the file is uncompressed 16 bit X1R5G5B5, rows bottom to top.
    FILE* f = _wfopen(path.c_str(), L"rb");
    check(f != nullptr, "open Load.BMP");
    if (!f || image.pixels.size() != 640u * 480u) return;
    unsigned char header[54] = {};
    std::vector<uint16_t> raw(640u * 480u);
    const bool read = std::fread(header, 1, 54, f) == 54 && header[28] == 16 && header[30] == 0 &&
                      std::fread(raw.data(), 2, raw.size(), f) == raw.size();
    std::fclose(f);
    check(read, "16 bit uncompressed");
    fcop::Image expected{640, 480, std::vector<uint32_t>(640u * 480u)};
    for (int y = 0; y < 480; ++y)
        for (int x = 0; x < 640; ++x) {
            const uint16_t v = raw[static_cast<size_t>(479 - y) * 640 + x];
            expected.pixels[static_cast<size_t>(y) * 640 + x] =
                (((v >> 10) & 31) << 19) | (((v >> 5) & 31) << 11) | ((v & 31) << 3);
        }
    check(differing(image, expected, 7) == 0, "every pixel matches the file");
}

RE_TEST_DATA(headless_shot_equals_the_loading_picture) {
    const std::wstring dir = fcop::test::full_path(fcop::test::wide(game_dir));
    const std::wstring shot = fcop::test::exe_folder() + L"\\test-shot.bmp";
    DeleteFileW(shot.c_str());
    std::string text;
    const int code = run_app(L"-data \"" + dir + L"\" -shot \"" + shot + L"\"", text);
    check(code == 0, "futurecop.exe -shot ends with 0: " + text);
    fcop::Image frame, source;
    check(fcop::load_bmp(shot, frame) && fcop::load_bmp(dir + L"\\FCopLAPD\\missions\\Load.BMP", source), "load both");
    check(differing(frame, source, 2) == 0, "shot equals Load.BMP");
    DeleteFileW(shot.c_str());
}

RE_TEST(app_without_data_explains_itself) {
    std::string text;
    const int code = run_app(L"-background -data \"" + fcop::test::exe_folder() + L"\\no-such-folder\"", text);
    check(code == 1, "exit code 1");
    check(text.find("No Future Cop data found") != std::string::npos && text.find("-data") != std::string::npos,
          "message on stderr: " + text);
}
