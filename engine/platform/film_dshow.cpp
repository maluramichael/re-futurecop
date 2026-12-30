#include "platform/film.h"

#include <windows.h>

#include <dshow.h>

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <thread>
#include <vector>

#include "core/background.h"
#include "platform/volume.h"

namespace fcop {
namespace {

// Every DirectShow call runs on the film's own thread: one of them can block (opening with sound is a call into the
// audio service of Windows), and neither the game nor a test waits for it longer than this.
constexpr DWORD kOpenMs = 30 * 1000;
constexpr DWORD kCloseMs = 5 * 1000;
// No picture and no sound for this long: the film is over, reported or not.
constexpr DWORD kStallMs = 10 * 1000;

// The sample grabber is part of Windows (qedit.dll), but current SDKs no longer ship its header.
struct ISampleGrabber : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE SetOneShot(BOOL) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetMediaType(const AM_MEDIA_TYPE*) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetConnectedMediaType(AM_MEDIA_TYPE*) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetBufferSamples(BOOL) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetCurrentBuffer(long*, long*) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetCurrentSample(IMediaSample**) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetCallback(IUnknown*, long) = 0;
};
const GUID kIidSampleGrabber = {0x6B652FFF, 0x11FE, 0x4FCE, {0x92, 0xAD, 0x02, 0x66, 0xB5, 0xD7, 0xC7, 0x8F}};
const GUID kSampleGrabber = {0xC1F400A0, 0x3F08, 0x11D3, {0x9F, 0x0B, 0x00, 0x60, 0x08, 0x03, 0x9E, 0x37}};
const GUID kNullRenderer = {0xC1F400A4, 0x3F08, 0x11D3, {0x9F, 0x0B, 0x00, 0x60, 0x08, 0x03, 0x9E, 0x37}};

const GUID kIidSampleGrabberCb = {0x0579154A, 0x2B53, 0x4994, {0xB0, 0xD0, 0xE7, 0x73, 0x14, 0x8E, 0xFF, 0x85}};

// Sits in front of a renderer and counts what goes into it. For sound it also takes the largest sample: 16 bit PCM,
// as the MPEG decoder of Windows delivers it. Lives longer than its graph, so it does not count references.
struct Tap : public IUnknown {
    explicit Tap(bool is_sound) : sound(is_sound) {}
    const bool sound;
    std::atomic<long> samples{0};
    std::atomic<long long> bytes{0};
    std::atomic<int> peak{0};

    ULONG STDMETHODCALLTYPE AddRef() override { return 2; }
    ULONG STDMETHODCALLTYPE Release() override { return 1; }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** out) override {
        *out = iid == IID_IUnknown || iid == kIidSampleGrabberCb ? this : nullptr;
        return *out ? S_OK : E_NOINTERFACE;
    }
    // The two methods of ISampleGrabberCB, in their order.
    virtual HRESULT STDMETHODCALLTYPE SampleCB(double, IMediaSample* sample) {
        ++samples;
        if (!sound) return S_OK;
        BYTE* data = nullptr;
        if (FAILED(sample->GetPointer(&data))) return S_OK;
        const long size = sample->GetActualDataLength();
        const short* pcm = reinterpret_cast<const short*>(data);
        int loudest = peak;
        for (long i = 0; i < size / 2; ++i) loudest = std::max(loudest, std::abs(static_cast<int>(pcm[i])));
        peak = loudest;
        bytes += size;
        return S_OK;
    }
    virtual HRESULT STDMETHODCALLTYPE BufferCB(double, BYTE*, long) { return S_OK; }
};

template <typename T>
struct Com {
    T* p = nullptr;
    Com() = default;
    Com(const Com&) = delete;
    ~Com() {
        if (p) p->Release();
    }
    T* operator->() const { return p; }
};

bool create(const GUID& clsid, const IID& iid, void** out) {
    return SUCCEEDED(CoCreateInstance(clsid, nullptr, CLSCTX_INPROC_SERVER, iid, out));
}

// What the film's thread and its caller share. It lives as long as either needs it: a thread stuck in DirectShow
// is left behind with it.
struct Player {
    std::wstring path;
    bool with_sound = false;
    bool hang = false;  // FUTURECOP_FILM_HANG, for the test of the time limits
    HANDLE ready = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    HANDLE stop = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    Tap sound{true}, video{false};
    std::atomic<long> bytes_per_second{0};
    std::atomic<float> volume{1};
    std::atomic<bool> opened{false}, complete{false};
    std::mutex lock;  // for the picture
    Image picture;    // empty until the first one arrived

    Player() = default;
    Player(const Player&) = delete;
    Player& operator=(const Player&) = delete;
    ~Player() {
        CloseHandle(ready);
        CloseHandle(stop);
    }
};

struct Graph {
    Com<IGraphBuilder> graph;
    Com<ICaptureGraphBuilder2> builder;
    Com<IBaseFilter> source, grabber_filter, sink;
    Com<ISampleGrabber> grabber;
    Com<IMediaControl> control;
    Com<IMediaEvent> events;
    Com<IBasicAudio> audio;  // null without sound
    float volume = -1;       // as set there, -1: not yet
    int width = 0, height = 0;
    bool bottom_up = true;
};

// Test runs play through the real device, but nobody hears them.
void apply_volume(const Player& p, Graph& g) {
    const float volume = p.volume;
    if (!g.audio.p || volume == g.volume) return;
    g.volume = volume;
    g.audio->put_Volume(background_mode() ? -10000 : hundredth_decibels(volume));
}

void add_sound(Player& p, Graph& g) {
    Com<IBaseFilter> counter, device;
    Com<ISampleGrabber> grabber;
    if (!create(kSampleGrabber, IID_IBaseFilter, reinterpret_cast<void**>(&counter.p)) ||
        !create(CLSID_DSoundRender, IID_IBaseFilter, reinterpret_cast<void**>(&device.p)) ||
        FAILED(counter->QueryInterface(kIidSampleGrabber, reinterpret_cast<void**>(&grabber.p))))
        return;
    AM_MEDIA_TYPE wanted = {};
    wanted.majortype = MEDIATYPE_Audio;
    wanted.subtype = MEDIASUBTYPE_PCM;
    if (FAILED(grabber->SetMediaType(&wanted)) || FAILED(grabber->SetCallback(&p.sound, 0)) ||
        FAILED(g.graph->AddFilter(counter.p, L"count")) || FAILED(g.graph->AddFilter(device.p, L"device")))
        return;
    if (FAILED(g.builder->RenderStream(nullptr, &MEDIATYPE_Audio, g.source.p, counter.p, device.p))) {
        // A counter without a device behind it would stall the film.
        g.graph->RemoveFilter(counter.p);
        g.graph->RemoveFilter(device.p);
        return;
    }
    AM_MEDIA_TYPE type = {};
    if (SUCCEEDED(grabber->GetConnectedMediaType(&type))) {
        if (type.formattype == FORMAT_WaveFormatEx && type.cbFormat >= sizeof(PCMWAVEFORMAT))
            p.bytes_per_second =
                static_cast<long>(reinterpret_cast<const WAVEFORMATEX*>(type.pbFormat)->nAvgBytesPerSec);
        CoTaskMemFree(type.pbFormat);
    }
    if (SUCCEEDED(g.graph->QueryInterface(IID_IBasicAudio, reinterpret_cast<void**>(&g.audio.p)))) apply_volume(p, g);
}

// Builds the graph of the film and starts it.
bool start(Player& p, Graph& g) {
    if (!create(CLSID_FilterGraph, IID_IGraphBuilder, reinterpret_cast<void**>(&g.graph.p)) ||
        !create(CLSID_CaptureGraphBuilder2, IID_ICaptureGraphBuilder2, reinterpret_cast<void**>(&g.builder.p)) ||
        !create(kSampleGrabber, IID_IBaseFilter, reinterpret_cast<void**>(&g.grabber_filter.p)) ||
        !create(kNullRenderer, IID_IBaseFilter, reinterpret_cast<void**>(&g.sink.p)) ||
        FAILED(g.grabber_filter->QueryInterface(kIidSampleGrabber, reinterpret_cast<void**>(&g.grabber.p))))
        return false;
    AM_MEDIA_TYPE wanted = {};
    wanted.majortype = MEDIATYPE_Video;
    wanted.subtype = MEDIASUBTYPE_RGB32;
    if (FAILED(g.grabber->SetMediaType(&wanted)) || FAILED(g.grabber->SetBufferSamples(TRUE)) ||
        FAILED(g.grabber->SetCallback(&p.video, 0)) || FAILED(g.builder->SetFiltergraph(g.graph.p)) ||
        FAILED(g.graph->AddFilter(g.grabber_filter.p, L"grab")) || FAILED(g.graph->AddFilter(g.sink.p, L"sink")) ||
        FAILED(g.graph->AddSourceFilter(p.path.c_str(), L"file", &g.source.p)) ||
        FAILED(g.builder->RenderStream(nullptr, nullptr, g.source.p, g.grabber_filter.p, g.sink.p)))
        return false;
    // A film without a sound track, or a machine without a sound device, still plays.
    if (p.with_sound) add_sound(p, g);

    AM_MEDIA_TYPE type = {};
    if (FAILED(g.grabber->GetConnectedMediaType(&type))) return false;
    if (type.formattype == FORMAT_VideoInfo && type.cbFormat >= sizeof(VIDEOINFOHEADER)) {
        const BITMAPINFOHEADER& h = reinterpret_cast<const VIDEOINFOHEADER*>(type.pbFormat)->bmiHeader;
        g.width = h.biWidth;
        g.height = h.biHeight < 0 ? -h.biHeight : h.biHeight;
        g.bottom_up = h.biHeight > 0;
    }
    CoTaskMemFree(type.pbFormat);
    if (g.width <= 0 || g.height <= 0 || g.width > 4096 || g.height > 4096) return false;

    return SUCCEEDED(g.graph->QueryInterface(IID_IMediaControl, reinterpret_cast<void**>(&g.control.p))) &&
           SUCCEEDED(g.graph->QueryInterface(IID_IMediaEvent, reinterpret_cast<void**>(&g.events.p))) &&
           SUCCEEDED(g.control->Run());
}

// Hands the picture due now and the end of the film to the caller.
void poll(Player& p, Graph& g, std::vector<uint32_t>& buffer, Image& next) {
    long size = static_cast<long>(buffer.size()) * static_cast<long>(sizeof(uint32_t));
    if (SUCCEEDED(g.grabber->GetCurrentBuffer(&size, reinterpret_cast<long*>(buffer.data())))) {
        next.width = g.width;
        next.height = g.height;
        next.pixels.resize(buffer.size());
        for (int y = 0; y < g.height; ++y) {
            const uint32_t* src = buffer.data() + static_cast<size_t>(g.bottom_up ? g.height - 1 - y : y) * g.width;
            uint32_t* dst = next.pixels.data() + static_cast<size_t>(y) * g.width;
            for (int x = 0; x < g.width; ++x) dst[x] = src[x] & 0xFFFFFF;
        }
        const std::lock_guard<std::mutex> hold(p.lock);
        std::swap(p.picture, next);
    }
    long code = 0;
    LONG_PTR first = 0, second = 0;
    while (SUCCEEDED(g.events->GetEvent(&code, &first, &second, 0))) {
        if (code == EC_COMPLETE || code == EC_ERRORABORT) p.complete = true;
        g.events->FreeEventParams(code, first, second);
    }
}

void play(const std::shared_ptr<Player>& p) {
    if (SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) {
        {  // the graph goes before COM does
            Graph g;
            p->opened = start(*p, g);
            SetEvent(p->ready);
            if (p->opened && p->hang) Sleep(INFINITE);
            if (p->opened) {
                std::vector<uint32_t> buffer(static_cast<size_t>(g.width) * g.height);
                Image next;
                while (WaitForSingleObject(p->stop, 10) == WAIT_TIMEOUT) {
                    apply_volume(*p, g);
                    poll(*p, g, buffer, next);
                }
            }
            if (g.control.p) g.control->Stop();
        }
        CoUninitialize();
    }
    SetEvent(p->ready);
}

}  // namespace

struct Film::Graph {
    std::shared_ptr<Player> player = std::make_shared<Player>();
    std::thread thread;
    long samples = 0;  // seen by finished()
    DWORD since = GetTickCount();
};

Film::Film(std::unique_ptr<Graph> graph) : graph_(std::move(graph)) {}

Film::~Film() {
    SetEvent(graph_->player->stop);
    // ponytail: a thread stuck in DirectShow is left behind, the end of the program takes it.
    if (WaitForSingleObject(graph_->thread.native_handle(), kCloseMs) == WAIT_OBJECT_0)
        graph_->thread.join();
    else
        graph_->thread.detach();
}

Film::Sound Film::sound() const {
    const Player& p = *graph_->player;
    if (p.bytes_per_second <= 0) return {};
    return {static_cast<double>(p.sound.bytes) / p.bytes_per_second, p.sound.peak};
}

std::unique_ptr<Film> Film::open(const std::wstring& path, bool with_sound, float volume) {
    auto g = std::make_unique<Graph>();
    Player& p = *g->player;
    p.path = path;
    p.with_sound = with_sound;
    p.volume = volume;
    p.hang = std::getenv("FUTURECOP_FILM_HANG") != nullptr;
    if (!p.ready || !p.stop) return nullptr;
    g->thread = std::thread(play, g->player);
    auto film = std::unique_ptr<Film>(new Film(std::move(g)));
    if (WaitForSingleObject(p.ready, kOpenMs) != WAIT_OBJECT_0 || !p.opened) return nullptr;
    film->graph_->since = GetTickCount();
    return film;
}

bool Film::frame(Image& out) {
    Player& p = *graph_->player;
    const std::lock_guard<std::mutex> hold(p.lock);
    if (p.picture.pixels.empty()) return false;
    out = p.picture;
    return true;
}

void Film::set_volume(float volume) {
    graph_->player->volume = volume;
}

bool Film::finished() {
    const Player& p = *graph_->player;
    const long samples = p.video.samples + p.sound.samples;
    if (samples != graph_->samples) {
        graph_->samples = samples;
        graph_->since = GetTickCount();
    }
    return p.complete || GetTickCount() - graph_->since >= kStallMs;
}

}  // namespace fcop
