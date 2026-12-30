#include "platform/decoder_ffmpeg.h"

#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

#include <cerrno>

extern char** environ;

namespace fcop {

Decoder::Decoder(const std::string& file, const std::vector<std::string>& output) {
    int ends[2] = {};
    if (::pipe(ends) != 0) return;
    ::fcntl(ends[0], F_SETFD, FD_CLOEXEC);
    ::fcntl(ends[1], F_SETFD, FD_CLOEXEC);
    posix_spawn_file_actions_t actions = {};
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_addopen(&actions, 0, "/dev/null", O_RDONLY, 0);
    posix_spawn_file_actions_adddup2(&actions, ends[1], 1);
    std::vector<std::string> words = {"ffmpeg", "-v", "error", "-i", file};
    words.insert(words.end(), output.begin(), output.end());
    words.emplace_back("-");
    std::vector<char*> args;
    args.reserve(words.size() + 1);
    for (std::string& word : words) args.push_back(word.data());
    args.push_back(nullptr);
    pid_t process = 0;
    const bool started = posix_spawnp(&process, "ffmpeg", &actions, nullptr, args.data(), environ) == 0;
    posix_spawn_file_actions_destroy(&actions);
    ::close(ends[1]);
    if (!started) {
        ::close(ends[0]);
        return;
    }
    process_ = process;
    pipe_ = ends[0];
}

Decoder::~Decoder() {
    if (!started()) return;
    stop();  // before the pipe goes, or it complains
    ::close(pipe_);
    while (::waitpid(process_, nullptr, 0) < 0 && errno == EINTR) {
    }
}

void Decoder::stop() {
    // Not waited for yet, so the number still belongs to it.
    if (started()) ::kill(process_, SIGKILL);
}

std::size_t Decoder::read(void* out, std::size_t size) {
    if (!started()) return 0;
    for (;;) {
        pollfd ready = {pipe_, POLLIN, 0};
        const int found = ::poll(&ready, 1, kStallMs);
        if (found < 0 && errno == EINTR) continue;
        if (found <= 0) return 0;
        const ssize_t n = ::read(pipe_, out, size);
        if (n < 0 && errno == EINTR) continue;
        return n > 0 ? static_cast<std::size_t>(n) : 0;
    }
}

bool Decoder::read_all(void* out, std::size_t size) {
    auto* bytes = static_cast<char*>(out);
    for (std::size_t at = 0; at < size;) {
        const std::size_t n = read(bytes + at, size - at);
        if (!n) return false;
        at += n;
    }
    return true;
}

}  // namespace fcop
