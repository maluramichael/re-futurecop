#pragma once
#include <sys/types.h>

#include <cstddef>
#include <string>
#include <vector>

namespace fcop {

// The program ffmpeg from the PATH, decoding a file into a pipe. Its process ends with the object.
class Decoder {
public:
    // output: the arguments behind the input file. The result goes to standard output.
    Decoder(const std::string& file, const std::vector<std::string>& output);
    ~Decoder();
    Decoder(const Decoder&) = delete;
    Decoder& operator=(const Decoder&) = delete;
    Decoder(Decoder&&) = delete;
    Decoder& operator=(Decoder&&) = delete;

    bool started() const { return process_ > 0; }
    // Waits for the next bytes. 0: the end, or nothing came for kStallMs.
    std::size_t read(void* out, std::size_t size);
    // All of it, false when the end comes before.
    bool read_all(void* out, std::size_t size);
    // Ends the process, so that a read() on another thread returns.
    void stop();

private:
    static constexpr int kStallMs = 10 * 1000;

    pid_t process_ = 0;
    int pipe_ = -1;
};

}  // namespace fcop
