#include "render.h"
#include "core.h"
#include "log.h"
#include "images.h"
#include <memory>
#include <windows.h>
#include <d3d11.h>
#include <MinHook.h>
#include <atomic>
#include <mutex>
#include <vector>
#include <cstring>
#include <algorithm>

namespace dti::render
{
using CreateFn = HRESULT(STDMETHODCALLTYPE*)(ID3D11Device*, const D3D11_TEXTURE2D_DESC*,
                                             const D3D11_SUBRESOURCE_DATA*, ID3D11Texture2D**);
using UpdateFn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, ID3D11Resource*, UINT, const D3D11_BOX*,
                                          const void*, UINT, UINT);
using MapFn = HRESULT(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, ID3D11Resource*, UINT, D3D11_MAP, UINT,
                                          D3D11_MAPPED_SUBRESOURCE*);
using UnmapFn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, ID3D11Resource*, UINT);
using CopyFn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, ID3D11Resource*, ID3D11Resource*);
using RegionFn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, ID3D11Resource*, UINT, UINT, UINT, UINT,
                                          ID3D11Resource*, UINT, const D3D11_BOX*);
using DrawFn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, UINT);
using IndexedFn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, UINT, INT);
using InstancedFn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, UINT, UINT, UINT);
using IndexedInstancedFn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, UINT, UINT, INT, UINT);
static InstancedFn originalInstanced = nullptr;
static IndexedInstancedFn originalIndexedInstanced = nullptr;
static std::atomic<bool> drawObserved{false};
static void NoteDraw(const char* kind)
{
    if (!drawObserved.load(std::memory_order_relaxed) && !drawObserved.exchange(true))
        DebugLog("Native rendering observed: %s", kind);
}
static CreateFn originalCreate = nullptr;
static UpdateFn originalUpdate = nullptr;
static DrawFn originalDraw = nullptr;
static IndexedFn originalIndexed = nullptr;
static MapFn originalMap = nullptr;
static UnmapFn originalUnmap = nullptr;
static CopyFn originalCopy = nullptr;
static RegionFn originalRegion = nullptr;
static void* targets[10] = {};
static bool created[10] = {};
static std::atomic<unsigned> flags{0}, callbacks{0}, diagnostics{0}, slotPolicy{3};
static std::atomic<bool> dirty{true}, stopping{true};
static thread_local bool ownUpdate = false;
static std::mutex mutex, lifecycle;
struct Texture
{
    ID3D11Texture2D* texture;
    ID3D11Device* owner;
    bool rgba;
    D3D11_USAGE usage;
};
struct Mapping
{
    ID3D11DeviceContext* context;
    ID3D11Resource* resource;
    D3D11_MAPPED_SUBRESOURCE data;
    D3D11_TEXTURE2D_DESC desc;
};
struct Candidate
{
    ID3D11Texture2D* texture;
    ID3D11Device* owner;
    ID3D11Texture2D* readback;
    D3D11_TEXTURE2D_DESC desc;
    bool submitted;
    unsigned attempts;
};
static std::vector<Candidate> candidates;
static std::atomic<ULONGLONG> nextProbe{0};
static std::atomic<unsigned> candidateCount{0};
static std::unique_ptr<ImageCache> imageCache;
static std::vector<Texture> textures;
static std::vector<Mapping> mappings;
static std::vector<ID3D11Resource*> sources;
static bool initialized = false;
struct CallGuard
{
    CallGuard()
    {
        callbacks.fetch_add(1);
    }
    ~CallGuard()
    {
        callbacks.fetch_sub(1);
    }
};

static bool RGBA(DXGI_FORMAT f)
{
    return f == DXGI_FORMAT_R8G8B8A8_UNORM || f == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
}
static bool Shape(const D3D11_TEXTURE2D_DESC& d)
{
    return d.Width == Width && d.Height == Height && d.MipLevels == 1 && d.ArraySize == 1 &&
           d.SampleDesc.Count == 1 &&
           (RGBA(d.Format) || d.Format == DXGI_FORMAT_B8G8R8A8_UNORM ||
            d.Format == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB);
}
static bool Match(const D3D11_TEXTURE2D_DESC& d, UINT pitch, const void* data)
{
    if (!Shape(d) || !data || pitch < Width * 4)
        return false;
    if (IsOurTexture(d.Width, d.Height, pitch, data))
        return true;
    if (!RGBA(d.Format))
        return false;
    Color marker[8];
    memcpy(marker, data, sizeof(marker));
    for (auto& c : marker)
        std::swap(c.r, c.b);
    return IsOurTexture(d.Width, d.Height, pitch, marker);
}
static bool Description(ID3D11Resource* resource, D3D11_TEXTURE2D_DESC& d)
{
    if (!resource)
        return false;
    D3D11_RESOURCE_DIMENSION dimension;
    resource->GetType(&dimension);
    if (dimension != D3D11_RESOURCE_DIMENSION_TEXTURE2D)
        return false;
    ID3D11Texture2D* t = nullptr;
    if (FAILED(resource->QueryInterface(__uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&t))))
        return false;
    t->GetDesc(&d);
    t->Release();
    return true;
}
static void SourceLocked(ID3D11Resource* resource, bool valid)
{
    auto at = std::find(sources.begin(), sources.end(), resource);
    if (at != sources.end())
    {
        if (!valid)
        {
            (*at)->Release();
            sources.erase(at);
        }
        return;
    }
    if (valid)
    {
        if (sources.size() >= 32)
        {
            sources.front()->Release();
            sources.erase(sources.begin());
        }
        resource->AddRef();
        sources.push_back(resource);
    }
}
static void TrackLocked(ID3D11Resource* resource, const D3D11_TEXTURE2D_DESC& d, const char* path)
{
    if (!Shape(d) || !(d.BindFlags & D3D11_BIND_SHADER_RESOURCE) ||
        (d.Usage != D3D11_USAGE_DEFAULT && d.Usage != D3D11_USAGE_DYNAMIC))
        return;
    ID3D11Texture2D* texture = nullptr;
    if (FAILED(resource->QueryInterface(__uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&texture))))
        return;
    ID3D11Device* owner = nullptr;
    texture->GetDevice(&owner);
    bool exists = false;
    for (auto& t : textures)
        exists = exists || t.texture == texture;
    if (!exists)
    {
        if (textures.size() >= 16)
        {
            textures.front().texture->Release();
            textures.erase(textures.begin());
        }
        texture->AddRef();
        textures.push_back({texture, owner, RGBA(d.Format), d.Usage});
        DebugLog("Dedicated native HUD texture captured via %s (RGBA=%d usage=%u).", path, RGBA(d.Format),
                 static_cast<unsigned>(d.Usage));
    }
    SourceLocked(resource, true);
    dirty.store(true);
    owner->Release();
    texture->Release();
}
static void Track(ID3D11Resource* resource, const D3D11_TEXTURE2D_DESC& d, const char* path)
{
    std::lock_guard<std::mutex> lock(mutex);
    TrackLocked(resource, d, path);
}
static void MarkSource(ID3D11Resource* resource, bool valid)
{
    std::lock_guard<std::mutex> lock(mutex);
    if (!valid)
    {
        ID3D11Texture2D* texture = nullptr;
        if (SUCCEEDED(
                resource->QueryInterface(__uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&texture))))
        {
            auto at = std::find_if(textures.begin(), textures.end(),
                                   [&](const Texture& x) { return x.texture == texture; });
            if (at != textures.end())
            {
                at->texture->Release();
                textures.erase(at);
            }
            // Discard any readback submitted before this write. Resubmit from new pixels.
            for (auto& c : candidates)
                if (c.texture == texture)
                {
                    c.submitted = false;
                    c.attempts = 0;
                }
            texture->Release();
        }
    }
    SourceLocked(resource, valid);
}
// An asynchronous 8-pixel readback also handles upload paths outside these observers.
// Candidate dimensions alone never grant permission to modify an image.
static void QueueCandidate(ID3D11Texture2D* texture, const D3D11_TEXTURE2D_DESC& d)
{
    if (!Shape(d) || !(d.BindFlags & D3D11_BIND_SHADER_RESOURCE) || d.Usage != D3D11_USAGE_DEFAULT)
        return;
    ID3D11Device* owner = nullptr;
    texture->GetDevice(&owner);
    std::lock_guard<std::mutex> lock(mutex);
    if (candidates.size() < 16)
    {
        texture->AddRef();
        candidates.push_back({texture, owner, nullptr, d, false, 0});
        candidateCount.fetch_add(1, std::memory_order_relaxed);
    }
    owner->Release();
}
static void Probe(ID3D11DeviceContext* context)
{
    if (stopping.load() || !candidateCount.load(std::memory_order_relaxed) ||
        GetTickCount64() < nextProbe.load(std::memory_order_relaxed))
        return;
    {
        std::lock_guard<std::mutex> lock(mutex);
        if (candidates.empty() || GetTickCount64() < nextProbe)
            return;
        nextProbe = GetTickCount64() + 16;
        ID3D11Device* owner = nullptr;
        context->GetDevice(&owner);
        for (auto at = candidates.begin(); at != candidates.end();)
        {
            if (at->owner != owner)
            {
                ++at;
                continue;
            }
            bool tracked = false;
            for (auto& x : textures)
                tracked = tracked || x.texture == at->texture;
            if (tracked)
            {
                if (at->readback)
                    at->readback->Release();
                at->texture->Release();
                at = candidates.erase(at);
                candidateCount.fetch_sub(1, std::memory_order_relaxed);
                continue;
            }
            if (!at->readback)
            {
                auto d = at->desc;
                d.Width = 8;
                d.Height = 1;
                d.Usage = D3D11_USAGE_STAGING;
                d.BindFlags = 0;
                d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
                d.MiscFlags = 0;
                if (FAILED(originalCreate(owner, &d, nullptr, &at->readback)))
                {
                    ++at;
                    continue;
                }
            }
            bool remove = false;
            if (at->submitted)
            {
                D3D11_MAPPED_SUBRESOURCE m = {};
                HRESULT hr =
                    originalMap(context, at->readback, 0, D3D11_MAP_READ, D3D11_MAP_FLAG_DO_NOT_WAIT, &m);
                if (SUCCEEDED(hr))
                {
                    // Match only reads the first 8 pixels; no second row is accessed.
                    bool ours = Match(at->desc, Width * 4, m.pData);
                    if (!at->attempts)
                    {
                        const auto* c = static_cast<const Color*>(m.pData);
                        DebugLog("GPU candidate sample BGRA=%u,%u,%u,%u format=%u", c->b, c->g, c->r, c->a,
                                 static_cast<unsigned>(at->desc.Format));
                    }
                    originalUnmap(context, at->readback, 0);
                    at->submitted = false;
                    at->attempts++;
                    if (ours)
                    {
                        TrackLocked(at->texture, at->desc, "verified GPU image");
                        remove = true;
                    }
                    else if (at->attempts >= 600)
                        remove = true;
                }
                else if (hr != DXGI_ERROR_WAS_STILL_DRAWING)
                    remove = true;
            }
            if (remove)
            {
                at->readback->Release();
                at->texture->Release();
                at = candidates.erase(at);
                candidateCount.fetch_sub(1, std::memory_order_relaxed);
                continue;
            }
            if (!at->submitted)
            {
                D3D11_BOX box = {0, 0, 0, 8, 1, 1};
                originalRegion(context, at->readback, 0, 0, 0, 0, at->texture, 0, &box);
                at->submitted = true;
            }
            ++at;
        }
        owner->Release();
    }
}
static bool IsSource(ID3D11Resource* r)
{
    std::lock_guard<std::mutex> lock(mutex);
    return std::find(sources.begin(), sources.end(), r) != sources.end();
}
void SetState(bool active, bool visible)
{
    unsigned next = (active ? 1u : 0u) | (visible ? 2u : 0u);
    if (flags.exchange(next) != next)
        dirty.store(true);
}
bool WantsSlotVisible()
{
    const auto state = flags.load();
    const auto policy = slotPolicy.load();
    return SlotVisible((policy & 1) != 0, (policy & 2) != 0, (state & 1) != 0, (state & 2) != 0);
}
unsigned TextureCount()
{
    std::lock_guard<std::mutex> lock(mutex);
    return static_cast<unsigned>(textures.size());
}
static HRESULT STDMETHODCALLTYPE CreateHook(ID3D11Device* device, const D3D11_TEXTURE2D_DESC* d,
                                            const D3D11_SUBRESOURCE_DATA* data, ID3D11Texture2D** out)
{
    CallGuard guard;
    if (d && Shape(*d) && diagnostics.fetch_add(1) < 32)
        DebugLog("Texture candidate fmt=%u usage=%u cpu=%u bind=%u init=%d", static_cast<unsigned>(d->Format),
                 static_cast<unsigned>(d->Usage), d->CPUAccessFlags, d->BindFlags, data != nullptr);
    bool ours = !stopping.load() && d && data && out && Match(*d, data->SysMemPitch, data->pSysMem);
    D3D11_TEXTURE2D_DESC adjusted = {};
    if (ours)
    {
        adjusted = *d;
        if (d->Usage == D3D11_USAGE_IMMUTABLE && (d->BindFlags & D3D11_BIND_SHADER_RESOURCE))
        {
            adjusted.Usage = D3D11_USAGE_DEFAULT;
            adjusted.CPUAccessFlags = 0;
        }
    }
    HRESULT hr = originalCreate(device, ours ? &adjusted : d, data, out);
    if (SUCCEEDED(hr) && out && *out && d)
    {
        if (ours)
        {
            MarkSource(*out, true);
            Track(*out, adjusted, "creation");
        }
        else if (!stopping.load())
            QueueCandidate(*out, *d);
    }
    return hr;
}
static void STDMETHODCALLTYPE UpdateHook(ID3D11DeviceContext* context, ID3D11Resource* dest, UINT sub,
                                         const D3D11_BOX* box, const void* data, UINT pitch, UINT depth)
{
    CallGuard guard;
    originalUpdate(context, dest, sub, box, data, pitch, depth);
    if (ownUpdate || stopping.load() || !dest || sub || !data)
        return;
    if (box && (box->left || box->top || box->front || box->right != Width || box->bottom != Height ||
                box->back != 1))
    {
        MarkSource(dest, false);
        return;
    }
    D3D11_TEXTURE2D_DESC d;
    if (!Description(dest, d) || !Shape(d))
        return;
    bool ours = Match(d, pitch, data);
    MarkSource(dest, ours);
    if (ours)
        Track(dest, d, "upload");
}
static HRESULT STDMETHODCALLTYPE MapHook(ID3D11DeviceContext* context, ID3D11Resource* resource, UINT sub,
                                         D3D11_MAP type, UINT mf, D3D11_MAPPED_SUBRESOURCE* mapped)
{
    CallGuard guard;
    HRESULT hr = originalMap(context, resource, sub, type, mf, mapped);
    if (ownUpdate || stopping.load() || FAILED(hr) || !mapped || sub || type == D3D11_MAP_READ)
        return hr;
    D3D11_TEXTURE2D_DESC d;
    if (Description(resource, d) && Shape(d))
    {
        std::lock_guard<std::mutex> lock(mutex);
        resource->AddRef();
        mappings.push_back({context, resource, *mapped, d});
    }
    return hr;
}
static void STDMETHODCALLTYPE UnmapHook(ID3D11DeviceContext* context, ID3D11Resource* resource, UINT sub)
{
    CallGuard guard;
    if (!ownUpdate && !stopping.load() && !sub)
    {
        Mapping found = {};
        {
            std::lock_guard<std::mutex> lock(mutex);
            auto at = std::find_if(mappings.begin(), mappings.end(), [&](const Mapping& m)
                                   { return m.context == context && m.resource == resource; });
            if (at != mappings.end())
            {
                found = *at;
                mappings.erase(at);
            }
        }
        if (found.resource)
        {
            bool ours = Match(found.desc, found.data.RowPitch, found.data.pData);
            MarkSource(resource, ours);
            if (ours)
            {
                DebugLog("Fingerprint found in mapped native image (bind=%u usage=%u).", found.desc.BindFlags,
                         static_cast<unsigned>(found.desc.Usage));
                Track(resource, found.desc, "mapped upload");
            }
            found.resource->Release();
        }
    }
    originalUnmap(context, resource, sub);
}
static void AfterCopy(ID3D11Resource* dest, ID3D11Resource* source)
{
    if (stopping.load())
        return;
    D3D11_TEXTURE2D_DESC d;
    if (!Description(dest, d) || !Shape(d))
        return;
    bool ours = IsSource(source);
    MarkSource(dest, ours);
    if (ours)
        Track(dest, d, "GPU copy");
}
static void STDMETHODCALLTYPE CopyHook(ID3D11DeviceContext* context, ID3D11Resource* dest,
                                       ID3D11Resource* source)
{
    CallGuard guard;
    originalCopy(context, dest, source);
    AfterCopy(dest, source);
}
static void STDMETHODCALLTYPE RegionHook(ID3D11DeviceContext* context, ID3D11Resource* dest, UINT sub, UINT x,
                                         UINT y, UINT z, ID3D11Resource* source, UINT ss,
                                         const D3D11_BOX* box)
{
    CallGuard guard;
    originalRegion(context, dest, sub, x, y, z, source, ss, box);
    if (!sub && !ss && !x && !y && !z &&
        (!box || (!box->left && !box->top && !box->front && box->right == Width && box->bottom == Height &&
                  box->back == 1)))
        AfterCopy(dest, source);
    else if (!sub && !stopping.load())
        MarkSource(dest, false);
}
static void Refresh(ID3D11DeviceContext* context)
{
    if (stopping.load() || (!dirty.load() && !candidateCount.load(std::memory_order_relaxed)))
        return;
    if (context->GetType() != D3D11_DEVICE_CONTEXT_IMMEDIATE)
        return;
    Probe(context);
    if (!dirty.load())
        return;
    std::lock_guard<std::mutex> lock(mutex);
    if (textures.empty())
    {
        dirty.store(false);
        return;
    }
    ID3D11Device* device = nullptr;
    context->GetDevice(&device);
    bool found = false;
    for (auto& t : textures)
        found = found || t.owner == device;
    if (found)
    {
        dirty.store(false);
        unsigned state = flags.load();
        ownUpdate = true;
        for (auto& t : textures)
            if (t.owner == device)
            {
                const auto& image = imageCache->Get((state & 1) != 0, (state & 2) != 0, t.rgba);
                if (t.usage == D3D11_USAGE_DYNAMIC)
                {
                    D3D11_MAPPED_SUBRESOURCE m = {};
                    if (SUCCEEDED(originalMap(context, t.texture, 0, D3D11_MAP_WRITE_DISCARD, 0, &m)))
                    {
                        for (unsigned y = 0; y < Height; y++)
                            memcpy(static_cast<char*>(m.pData) + y * m.RowPitch, image.data() + y * Width,
                                   Width * 4);
                        originalUnmap(context, t.texture, 0);
                    }
                    else
                        dirty.store(true);
                }
                else
                    originalUpdate(context, t.texture, 0, nullptr, image.data(), Width * 4, 0);
            }
        ownUpdate = false;
        DebugLog("Native image updated: engaged=%d visible=%d resources=%u", (state & 1) != 0,
                 (state & 2) != 0, static_cast<unsigned>(textures.size()));
    }
    if (device)
        device->Release();
}
static void STDMETHODCALLTYPE InstancedHook(ID3D11DeviceContext* c, UINT n, UINT instances, UINT start,
                                            UINT first)
{
    CallGuard guard;
    NoteDraw("DrawInstanced");
    Refresh(c);
    originalInstanced(c, n, instances, start, first);
}
static void STDMETHODCALLTYPE IndexedInstancedHook(ID3D11DeviceContext* c, UINT n, UINT instances, UINT start,
                                                   INT base, UINT first)
{
    CallGuard guard;
    NoteDraw("DrawIndexedInstanced");
    Refresh(c);
    originalIndexedInstanced(c, n, instances, start, base, first);
}
static void STDMETHODCALLTYPE DrawHook(ID3D11DeviceContext* c, UINT n, UINT start)
{
    CallGuard guard;
    NoteDraw("Draw");
    Refresh(c);
    originalDraw(c, n, start);
}
static void STDMETHODCALLTYPE IndexedHook(ID3D11DeviceContext* c, UINT n, UINT start, INT base)
{
    CallGuard guard;
    NoteDraw("DrawIndexed");
    Refresh(c);
    originalIndexed(c, n, start, base);
}
static void Stop()
{
    stopping.store(true);
    for (unsigned i = 0; i < 10; i++)
        if (created[i])
            MH_DisableHook(targets[i]);
    while (callbacks.load())
        Sleep(1);
    // Retain trampolines and original pointers: a late detour entry must remain callable.
    std::lock_guard<std::mutex> lock(mutex);
    for (auto& t : textures)
        t.texture->Release();
    textures.clear();
    for (auto& c : candidates)
    {
        if (c.readback)
            c.readback->Release();
        c.texture->Release();
    }
    candidates.clear();
    candidateCount.store(0);
    nextProbe.store(0);
    for (auto& m : mappings)
        m.resource->Release();
    mappings.clear();
    for (auto r : sources)
        r->Release();
    sources.clear();
    initialized = false;
    flags.store(0);
    dirty.store(true);
    diagnostics.store(0);
}
bool Configure(const Settings& settings)
{
    std::lock_guard<std::mutex> life(lifecycle);
    if (initialized)
        return false;
    imageCache = std::make_unique<ImageCache>(settings);
    slotPolicy.store((settings.enabled ? 1u : 0u) | (settings.hideInactive ? 2u : 0u));
    dirty.store(true);
    return true;
}
bool Initialize()
{
    std::lock_guard<std::mutex> life(lifecycle);
    if (initialized)
        return true;
    if (!imageCache)
        imageCache = std::make_unique<ImageCache>();
    auto status = MH_Initialize();
    if (status != MH_OK && status != MH_ERROR_ALREADY_INITIALIZED)
        return false;
    ID3D11Device* device = nullptr;
    ID3D11DeviceContext* context = nullptr;
    D3D_FEATURE_LEVEL feature;
    if (FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION,
                                 &device, &feature, &context)))
        return false;
    auto dv = *reinterpret_cast<void***>(device);
    auto cv = *reinterpret_cast<void***>(context);
    void* discovered[] = {dv[5], cv[13], cv[12], cv[48], cv[14], cv[15], cv[47], cv[46], cv[21], cv[20]};
    void* detours[] = {
        reinterpret_cast<void*>(&CreateHook),    reinterpret_cast<void*>(&DrawHook),
        reinterpret_cast<void*>(&IndexedHook),   reinterpret_cast<void*>(&UpdateHook),
        reinterpret_cast<void*>(&MapHook),       reinterpret_cast<void*>(&UnmapHook),
        reinterpret_cast<void*>(&CopyHook),      reinterpret_cast<void*>(&RegionHook),
        reinterpret_cast<void*>(&InstancedHook), reinterpret_cast<void*>(&IndexedInstancedHook)};
    void** originals[] = {
        reinterpret_cast<void**>(&originalCreate),    reinterpret_cast<void**>(&originalDraw),
        reinterpret_cast<void**>(&originalIndexed),   reinterpret_cast<void**>(&originalUpdate),
        reinterpret_cast<void**>(&originalMap),       reinterpret_cast<void**>(&originalUnmap),
        reinterpret_cast<void**>(&originalCopy),      reinterpret_cast<void**>(&originalRegion),
        reinterpret_cast<void**>(&originalInstanced), reinterpret_cast<void**>(&originalIndexedInstanced)};
    bool ok = true;
    for (unsigned i = 0; i < 10 && ok; i++)
    {
        if (created[i])
            ok = targets[i] == discovered[i];
        else
        {
            targets[i] = discovered[i];
            ok = MH_CreateHook(targets[i], detours[i], originals[i]) == MH_OK;
            created[i] = ok;
        }
    }
    context->Release();
    device->Release();
    if (ok)
    {
        stopping.store(false);
        for (unsigned i = 0; i < 10; i++)
            if (MH_EnableHook(targets[i]) != MH_OK)
                ok = false;
    }
    if (!ok)
    {
        Stop();
        return false;
    }
    initialized = true;
    dirty.store(true);
    return true;
}
void Shutdown()
{
    std::lock_guard<std::mutex> life(lifecycle);
    Stop();
}
} // namespace dti::render
