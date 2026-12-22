#include "platform/film.h"

#include <windows.h>

#include <dshow.h>

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "core/background.h"

namespace fcop {
namespace {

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

// Sits in front of the audio renderer and counts what goes into it: 16 bit PCM, as the MPEG decoder of Windows
// delivers it. Lives as long as its Graph, so it does not count references.
struct Tap : public IUnknown {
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

}  // namespace

struct Film::Graph {
    Tap tap;  // first, so it outlives the filters that call it
    long bytes_per_second = 0;
    Com<IGraphBuilder> graph;
    Com<ICaptureGraphBuilder2> builder;
    Com<IBaseFilter> source, grabber_filter, sink;
    Com<ISampleGrabber> grabber;
    Com<IMediaControl> control;
    Com<IMediaEvent> events;
    int width = 0, height = 0;
    bool bottom_up = true;
    std::vector<uint32_t> buffer;
};

Film::Film(std::unique_ptr<Graph> graph) : graph_(std::move(graph)) {}

Film::~Film() {
    if (graph_->control.p) graph_->control->Stop();
}

void Film::add_sound(Graph& g) {
    Com<IBaseFilter> counter, device;
    Com<ISampleGrabber> grabber;
    if (!create(kSampleGrabber, IID_IBaseFilter, reinterpret_cast<void**>(&counter.p)) ||
        !create(CLSID_DSoundRender, IID_IBaseFilter, reinterpret_cast<void**>(&device.p)) ||
        FAILED(counter->QueryInterface(kIidSampleGrabber, reinterpret_cast<void**>(&grabber.p))))
        return;
    AM_MEDIA_TYPE wanted = {};
    wanted.majortype = MEDIATYPE_Audio;
    wanted.subtype = MEDIASUBTYPE_PCM;
    if (FAILED(grabber->SetMediaType(&wanted)) || FAILED(grabber->SetCallback(&g.tap, 0)) ||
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
            g.bytes_per_second =
                static_cast<long>(reinterpret_cast<const WAVEFORMATEX*>(type.pbFormat)->nAvgBytesPerSec);
        CoTaskMemFree(type.pbFormat);
    }
    // Test runs play through the real device, but nobody hears them.
    Com<IBasicAudio> volume;
    if (background_mode() && SUCCEEDED(g.graph->QueryInterface(IID_IBasicAudio, reinterpret_cast<void**>(&volume.p))))
        volume->put_Volume(-10000);
}

Film::Sound Film::sound() const {
    const Graph& g = *graph_;
    if (g.bytes_per_second <= 0) return {};
    return {static_cast<double>(g.tap.bytes) / g.bytes_per_second, g.tap.peak};
}

std::unique_ptr<Film> Film::open(const std::wstring& path, bool with_sound) {
    auto g = std::make_unique<Graph>();
    if (!create(CLSID_FilterGraph, IID_IGraphBuilder, reinterpret_cast<void**>(&g->graph.p)) ||
        !create(CLSID_CaptureGraphBuilder2, IID_ICaptureGraphBuilder2, reinterpret_cast<void**>(&g->builder.p)) ||
        !create(kSampleGrabber, IID_IBaseFilter, reinterpret_cast<void**>(&g->grabber_filter.p)) ||
        !create(kNullRenderer, IID_IBaseFilter, reinterpret_cast<void**>(&g->sink.p)) ||
        FAILED(g->grabber_filter->QueryInterface(kIidSampleGrabber, reinterpret_cast<void**>(&g->grabber.p))))
        return nullptr;
    AM_MEDIA_TYPE wanted = {};
    wanted.majortype = MEDIATYPE_Video;
    wanted.subtype = MEDIASUBTYPE_RGB32;
    if (FAILED(g->grabber->SetMediaType(&wanted)) || FAILED(g->grabber->SetBufferSamples(TRUE)) ||
        FAILED(g->builder->SetFiltergraph(g->graph.p)) || FAILED(g->graph->AddFilter(g->grabber_filter.p, L"grab")) ||
        FAILED(g->graph->AddFilter(g->sink.p, L"sink")) ||
        FAILED(g->graph->AddSourceFilter(path.c_str(), L"file", &g->source.p)) ||
        FAILED(g->builder->RenderStream(nullptr, nullptr, g->source.p, g->grabber_filter.p, g->sink.p)))
        return nullptr;
    // A film without a sound track, or a machine without a sound device, still plays.
    if (with_sound) add_sound(*g);

    AM_MEDIA_TYPE type = {};
    if (FAILED(g->grabber->GetConnectedMediaType(&type))) return nullptr;
    if (type.formattype == FORMAT_VideoInfo && type.cbFormat >= sizeof(VIDEOINFOHEADER)) {
        const BITMAPINFOHEADER& h = reinterpret_cast<const VIDEOINFOHEADER*>(type.pbFormat)->bmiHeader;
        g->width = h.biWidth;
        g->height = h.biHeight < 0 ? -h.biHeight : h.biHeight;
        g->bottom_up = h.biHeight > 0;
    }
    CoTaskMemFree(type.pbFormat);
    if (g->width <= 0 || g->height <= 0 || g->width > 4096 || g->height > 4096) return nullptr;
    g->buffer.resize(static_cast<size_t>(g->width) * g->height);

    if (FAILED(g->graph->QueryInterface(IID_IMediaControl, reinterpret_cast<void**>(&g->control.p))) ||
        FAILED(g->graph->QueryInterface(IID_IMediaEvent, reinterpret_cast<void**>(&g->events.p))) ||
        FAILED(g->control->Run()))
        return nullptr;
    return std::unique_ptr<Film>(new Film(std::move(g)));
}

bool Film::frame(Image& out) {
    Graph& g = *graph_;
    long size = static_cast<long>(g.buffer.size()) * static_cast<long>(sizeof(uint32_t));
    if (FAILED(g.grabber->GetCurrentBuffer(&size, reinterpret_cast<long*>(g.buffer.data())))) return false;
    out.width = g.width;
    out.height = g.height;
    out.pixels.resize(g.buffer.size());
    for (int y = 0; y < g.height; ++y) {
        const uint32_t* src = g.buffer.data() + static_cast<size_t>(g.bottom_up ? g.height - 1 - y : y) * g.width;
        uint32_t* dst = out.pixels.data() + static_cast<size_t>(y) * g.width;
        for (int x = 0; x < g.width; ++x) dst[x] = src[x] & 0xFFFFFF;
    }
    return true;
}

bool Film::finished() {
    long code = 0;
    LONG_PTR first = 0, second = 0;
    bool done = false;
    while (SUCCEEDED(graph_->events->GetEvent(&code, &first, &second, 0))) {
        done = done || code == EC_COMPLETE || code == EC_ERRORABORT;
        graph_->events->FreeEventParams(code, first, second);
    }
    return done;
}

}  // namespace fcop
