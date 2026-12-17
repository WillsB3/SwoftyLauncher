#include "core/render/postfx/back_buffer_views.hpp"

#include <algorithm>
#include <iterator>
#include <mutex>

namespace render::postfx {
namespace {

class BackBufferLifetime final : public IUnknown {
public:
    explicit BackBufferLifetime(std::shared_ptr<const uint64_t> token) : token(std::move(token)) {}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **out) override
    {
        if (!out)
            return E_POINTER;
        *out = nullptr;
        if (iid != __uuidof(IUnknown))
            return E_NOINTERFACE;
        AddRef();
        *out = static_cast<IUnknown *>(this);
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs; }
    ULONG STDMETHODCALLTYPE Release() override
    {
        const auto left = --refs;
        if (!left)
            delete this;
        return left;
    }

private:
    std::atomic<ULONG> refs{1};
    std::shared_ptr<const uint64_t> token;
};

}

// Keep an identity token on the resource, without keeping any DXGI buffer alive.
void BackBufferViews::watch_lifetime(ID3D12Resource *res)
{
    std::unique_lock g(lock);
    auto existing = lifetimes.find(res);
    if (existing != lifetimes.end() && !existing->second.expired())
        return;
    std::erase_if(lifetimes, [](const auto &entry) { return entry.second.expired(); });
    const auto token = std::make_shared<const uint64_t>(++lifetime_serial);
    auto *lifetime = new BackBufferLifetime(token);
    constexpr GUID key{0xa7796be7, 0x5af2, 0x4551, {0xa1, 0x7c, 0x8b, 0x40, 0x3c, 0x92, 0x3f, 0x81}};
    if (SUCCEEDED(res->SetPrivateDataInterface(key, lifetime)))
        lifetimes[res] = token;
    lifetime->Release();
}

void BackBufferViews::invalidate(SIZE_T at, UINT stride, UINT count)
{
    if (!stride || !count)
        return;
    std::unique_lock g(lock);
    const auto invalidate_range = [&](auto &views) {
        for (auto &view : views)
            if (view.at >= at && (view.at - at) / stride < count && (view.at - at) % stride == 0)
                view = {};
    };
    invalidate_range(back_views);
    invalidate_range(recent_views);
}

void BackBufferViews::named(ID3D12Resource *res)
{
    std::unique_lock g(lock);
    for (const auto &v : recent_views)
        if (v.res == res)
            pin(v.at, res);
}

void BackBufferViews::pin(SIZE_T at, ID3D12Resource *res)
{
    if (!at)
        return;
    const auto lifetime = lifetimes.find(res);
    const auto token = lifetime != lifetimes.end() ? lifetime->second : std::weak_ptr<const uint64_t>{};
    for (auto &v : back_views)
        if (v.at == at) {
            // A descriptor overwritten with another texture releases its entry for reuse.
            v = res ? ViewAt{at, res, ++serial, token} : ViewAt{};
            return;
        }
    if (!res)
        return;
    // Old descriptor heaps can disappear without a call that overwrites their slots.
    // Keep the newest backbuffer views when the game recreates its buffers.
    auto oldest = std::min_element(std::begin(back_views), std::end(back_views),
                                   [](const ViewAt &a, const ViewAt &b) { return a.serial < b.serial; });
    *oldest = {at, res, ++serial, token};
    views_lo.store(std::min(views_lo.load(std::memory_order_relaxed), at), std::memory_order_relaxed);
    views_hi.store(std::max(views_hi.load(std::memory_order_relaxed), at), std::memory_order_relaxed);
}

void BackBufferViews::created(ID3D12Resource *res, D3D12_CPU_DESCRIPTOR_HANDLE at, const ResourceWatch &watched)
{
    std::unique_lock g(lock);
    // A name can be assigned after CreateRenderTargetView. Retain only the newest value at each address.
    auto it = std::find_if(std::begin(recent_views), std::end(recent_views), [&](const ViewAt &v) { return v.at == at.ptr; });
    if (it == std::end(recent_views))
        it = recent_views + (recent_next++ % std::size(recent_views));
    *it = {at.ptr, res, 0, {}};
    pin(at.ptr, res && (watched.bits(res) & W_BACK) ? res : nullptr);
}

BackBufferViews::Binding BackBufferViews::binding(SIZE_T at) const
{
    if (at < views_lo.load(std::memory_order_relaxed) || at > views_hi.load(std::memory_order_relaxed))
        return {};
    std::shared_lock g(lock);
    for (const auto &v : back_views)
        if (v.at == at) {
            const auto token = v.lifetime.lock();
            return {v.res, token ? *token : 0};
        }
    return {};
}

ID3D12Resource *BackBufferViews::bound(SIZE_T at) const { return binding(at).res; }

bool BackBufferViews::live(ID3D12Resource *res, uint64_t lifetime) const
{
    if (!lifetime)
        return false;
    std::shared_lock g(lock);
    const auto entry = lifetimes.find(res);
    if (entry == lifetimes.end())
        return false;
    const auto token = entry->second.lock();
    return token && *token == lifetime;
}

}
