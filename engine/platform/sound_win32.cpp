#include <windows.h>

#include <mmsystem.h>

#include <array>
#include <atomic>
#include <thread>
#include <vector>

#include "core/background.h"
#include "platform/mixer.h"
#include "platform/sound_device.h"

namespace fcop {
namespace {

// 50 ms in all: a shot is heard when it is seen, and a thread that wakes late still finds sound queued.
constexpr int kBuffers = 5;
constexpr std::uint32_t kBuffersPerSecond = 100;

class WaveOutDevice : public SoundDevice {
public:
    WaveOutDevice(Mixer& mixer, std::uint32_t rate) : mixer_(mixer), frames_(rate / kBuffersPerSecond) {
        WAVEFORMATEX format = {};
        format.wFormatTag = WAVE_FORMAT_PCM;
        format.nChannels = 2;
        format.wBitsPerSample = 16;
        format.nSamplesPerSec = rate;
        format.nBlockAlign = 4;
        format.nAvgBytesPerSec = rate * format.nBlockAlign;
        if (!wake_ || waveOutOpen(&out_, WAVE_MAPPER, &format, reinterpret_cast<DWORD_PTR>(wake_), 0, CALLBACK_EVENT) !=
                          MMSYSERR_NOERROR) {
            out_ = nullptr;
            return;
        }
        samples_.resize(std::size_t{frames_} * 2 * kBuffers);
        for (std::size_t i = 0; i < headers_.size(); ++i) {
            headers_[i].lpData = reinterpret_cast<LPSTR>(samples_.data() + i * frames_ * 2);
            headers_[i].dwBufferLength = frames_ * format.nBlockAlign;
            waveOutPrepareHeader(out_, &headers_[i], sizeof(WAVEHDR));
        }
        thread_ = std::thread([this] { run(); });
        SetThreadPriority(thread_.native_handle(), THREAD_PRIORITY_TIME_CRITICAL);
    }

    ~WaveOutDevice() override {
        if (thread_.joinable()) {
            stop_ = true;
            SetEvent(wake_);
            thread_.join();
        }
        if (out_) {
            waveOutReset(out_);
            for (WAVEHDR& h : headers_) waveOutUnprepareHeader(out_, &h, sizeof(h));
            waveOutClose(out_);
        }
        if (wake_) CloseHandle(wake_);
    }

    WaveOutDevice(const WaveOutDevice&) = delete;
    WaveOutDevice& operator=(const WaveOutDevice&) = delete;
    WaveOutDevice(WaveOutDevice&&) = delete;
    WaveOutDevice& operator=(WaveOutDevice&&) = delete;

    bool opened() const { return out_ != nullptr; }

private:
    // Fills every buffer the device has given back, oldest first, and sleeps until the next one is.
    void run() {
        for (std::size_t next = 0; !stop_; WaitForSingleObject(wake_, INFINITE))
            for (; !stop_ && !(headers_[next].dwFlags & WHDR_INQUEUE); next = (next + 1) % headers_.size()) {
                mixer_.render(reinterpret_cast<std::int16_t*>(headers_[next].lpData), frames_);
                if (waveOutWrite(out_, &headers_[next], sizeof(WAVEHDR)) != MMSYSERR_NOERROR) break;
            }
    }

    Mixer& mixer_;
    std::uint32_t frames_;  // of one buffer
    HANDLE wake_ = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    HWAVEOUT out_ = nullptr;
    std::vector<std::int16_t> samples_;
    std::array<WAVEHDR, kBuffers> headers_ = {};
    std::atomic<bool> stop_{false};
    std::thread thread_;
};

}  // namespace

std::unique_ptr<SoundDevice> open_sound_device(Mixer& mixer, std::uint32_t rate) {
    if (background_mode()) return nullptr;
    auto device = std::make_unique<WaveOutDevice>(mixer, rate);
    if (!device->opened()) return nullptr;
    return device;
}

}  // namespace fcop
