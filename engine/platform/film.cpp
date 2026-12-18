#include "platform/film.h"

#include <windows.h>

#include <dshow.h>

#include <cstring>
#include <vector>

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
    // A film without a sound track still plays.
    if (with_sound) g->builder->RenderStream(nullptr, &MEDIATYPE_Audio, g->source.p, nullptr, nullptr);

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
