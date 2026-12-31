#pragma once
#include <algorithm>
#include <cstdio>
#include <memory>
#include <string>

#include "core/os.h"

#ifndef _WIN32
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

#include <vector>

extern char** environ;
#endif

namespace fcop::test {

// The folder of the test exe (.local/bin or a check build) takes the files of the tests, never the system temp folder.
// Full paths: LoadImageW and child processes need no particular working directory then.
using fcop::exe_folder;
using fcop::full_path;
using fcop::utf8;

// An argument of the test program.
#ifdef _WIN32
inline std::wstring wide(const std::string& text) {
    const int n = MultiByteToWideChar(CP_ACP, 0, text.c_str(), -1, nullptr, 0);
    std::wstring out(n > 0 ? n - 1 : 0, L'\0');
    if (n > 1) MultiByteToWideChar(CP_ACP, 0, text.c_str(), -1, out.data(), n);
    return out;
}

#else
inline std::wstring wide(const std::string& text) {
    return fcop::wide(text);
}
#endif

// The ASCII text of an ini as the engine writes it (UTF-16 LE with its mark on Windows).
inline std::string ascii(std::string bytes) {
    if (bytes.compare(0, 2, "\xFF\xFE") == 0) bytes.erase(0, 2);
    bytes.erase(std::remove(bytes.begin(), bytes.end(), '\0'), bytes.end());
    return bytes;
}

// How long a started program may take. tools/check.py runs below normal priority, on a saturated machine a run of
// seconds took 83 s. The limit of a whole case (FUTURECOP_TEST_TIMEOUT_S, 1800 s unless set) has to stay above the
// waits of its programs, else the runner ends the test and leaves the program running: the setup case starts five.
constexpr DWORD kProgramWaitMs = 5 * 60 * 1000;

// Runs a program of the build and waits for it, its stderr goes into text. Prints exit code and duration, a program
// that does not end in time is ended. Returns the exit code, -1 when it did not start.
inline int run_program(const std::wstring& exe, const std::wstring& args, std::string& text) {
    const std::wstring log = exe_folder() + L"\\test-app.log";
    const std::string name = utf8(exe.substr(exe.rfind(L'\\') + 1));
    const DWORD start = GetTickCount();
#ifdef _WIN32
    SECURITY_ATTRIBUTES inherit = {sizeof(inherit), nullptr, TRUE};
    const HANDLE out = CreateFileW(log.c_str(), GENERIC_WRITE, FILE_SHARE_READ, &inherit, CREATE_ALWAYS, 0, nullptr);
    STARTUPINFOW si = {sizeof(si)};
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = si.hStdError = out;
    PROCESS_INFORMATION pi = {};
    std::wstring line = L"\"" + exe + L"\" " + args;
    DWORD code = static_cast<DWORD>(-1);
    if (CreateProcessW(nullptr, line.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        if (WaitForSingleObject(pi.hProcess, kProgramWaitMs) != WAIT_OBJECT_0) {
            std::printf("     %s: no end in time, ending pid %lu\n", name.c_str(), pi.dwProcessId);
            TerminateProcess(pi.hProcess, 99);
            // TerminateProcess only asks for the end: without this wait the code reads STILL_ACTIVE.
            WaitForSingleObject(pi.hProcess, 10000);
        }
        GetExitCodeProcess(pi.hProcess, &code);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
    CloseHandle(out);
#else
    // The programs have no .exe here. "-a \"b c\"" becomes the words -a and b c.
    std::vector<std::string> words = {utf8(exe.substr(0, exe.rfind(L".exe")))};
    bool quoted = false, open = false;
    for (const char c : utf8(args)) {
        if (c == '"') quoted = !quoted;
        if (c == ' ' && !quoted) open = false;
        if (c == '"' || (c == ' ' && !quoted)) continue;
        if (!open) words.emplace_back();
        open = true;
        words.back() += c;
    }
    std::vector<char*> argv;
    for (std::string& word : words) {
        if (word[0] == '/') std::replace(word.begin(), word.end(), '\\', '/');
        argv.push_back(word.data());
    }
    argv.push_back(nullptr);
    std::string file = utf8(log);
    std::replace(file.begin(), file.end(), '\\', '/');
    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_addopen(&actions, 2, file.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0666);
    posix_spawn_file_actions_adddup2(&actions, 2, 1);
    pid_t child = 0;
    int code = -1;
    if (posix_spawn(&child, argv[0], &actions, nullptr, argv.data(), environ) == 0) {
        int status = 0;
        while (waitpid(child, &status, WNOHANG) == 0) {
            if (GetTickCount() - start > kProgramWaitMs) kill(child, SIGKILL);
            Sleep(5);
        }
        code = WIFEXITED(status) ? WEXITSTATUS(status) : 99;
    }
    posix_spawn_file_actions_destroy(&actions);
#endif
    std::printf("     %s: exit %d after %.1f s\n", name.c_str(), static_cast<int>(code),
                (GetTickCount() - start) / 1000.0);
    text.clear();
    if (FILE* f = _wfopen(log.c_str(), L"rb")) {
        char buf[512];
        for (size_t n; (n = std::fread(buf, 1, sizeof(buf), f)) > 0;) text.append(buf, n);
        std::fclose(f);
    }
    // Windows ends the lines with a carriage return as well.
    text.erase(std::remove(text.begin(), text.end(), '\r'), text.end());
    DeleteFileW(log.c_str());
    return static_cast<int>(code);
}

// Runs futurecop.exe next to the test, its stderr goes into text. Returns the exit code, -1 when it did not start.
inline int run_app(const std::wstring& args, std::string& text) {
    return run_program(exe_folder() + L"\\futurecop.exe", args, text);
}

// Writes a file, no bytes delete it.
inline void put(const std::wstring& path, const std::string& bytes) {
    if (bytes.empty()) {
        DeleteFileW(path.c_str());
        return;
    }
    const std::unique_ptr<FILE, int (*)(FILE*)> file(_wfopen(path.c_str(), L"wb"), &std::fclose);
    if (file) std::fwrite(bytes.data(), 1, bytes.size(), file.get());
}

}  // namespace fcop::test
