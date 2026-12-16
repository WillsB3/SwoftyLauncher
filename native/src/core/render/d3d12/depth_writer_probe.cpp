#include "core/render/d3d12/depth_writer_probe.hpp"

#include "core/diagnostics/perf.hpp"
#include "core/render/d3d12/hooking.hpp"
#include "core/render/d3d12_hooks.hpp"

#include <swofty/mixin.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <atomic>
#include <cmath>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <unordered_map>
#include <vector>

namespace render::d3d12 {

struct PendingDepthProjection {
    DepthProjectionUpload *upload;
};

namespace {

struct Hooks {
    safetyhook::InlineHook heap, srv, uav;
    safetyhook::InlineHook cbv, dsv, copy, copy_simple, root, pso, map, unmap, draw, indexed, indirect, signature, clear;
};

// Steam 26566308 g_scene layout from the captured draw's DXIL.
constexpr UINT scene_size = 0x1700, projection_offset = 576;

struct Descriptor {
    ID3D12Resource *depth = nullptr;
    bool readonly = false;
};

struct Mapping {
    D3D12_GPU_VIRTUAL_ADDRESS base;
    UINT64 size;
    const std::byte *bytes;
};

struct TableSlot {
    UINT table;
    UINT offset;
};

using Coefficients = std::array<float, 4>;

struct Writes {
    unsigned recognized = 0, unknown_pipeline = 0, unknown_root = 0, unknown_cbv = 0;
    SIZE_T first = 0;
    std::vector<SIZE_T> others;

    void add(SIZE_T address)
    {
        ++recognized;
        if (!first)
            first = address;
        else if (first != address && std::find(others.begin(), others.end(), address) == others.end())
            others.push_back(address);
    }
};

struct WriteProjection {
    unsigned unknown_mapping = 0;
    bool mixed = false;
    std::optional<Coefficients> coefficients;

    void add(const std::optional<Coefficients> &next)
    {
        if (!next) {
            ++unknown_mapping;
            return;
        }
        if (coefficients && *coefficients != *next)
            mixed = true;
        coefficients = next;
    }
};

enum class EventKind { writes, clear, copy, unknown, read };

struct Event {
    EventKind kind;
    ID3D12Resource *depth;
    ID3D12Resource *copy = nullptr;
    Writes writes{};
    std::weak_ptr<PendingDepthProjection> read{};
    bool copied = false;
};

}

struct DepthWriterList {
    ID3D12Resource *target = nullptr;
    std::vector<Event> events;
    ID3D12DescriptorHeap *scene_heap = nullptr;
    UINT64 gpu_begin = 0;
    SIZE_T cpu_begin = 0;
    UINT descriptor_count = 0, descriptor_stride = 0;

    Writes &pending_writes()
    {
        if (events.empty() || events.back().kind != EventKind::writes || events.back().depth != target)
            events.push_back({EventKind::writes, target});
        return events.back().writes;
    }
};

namespace {

struct DepthGeneration {
    ID3D12CommandQueue *queue = nullptr;
    uint64_t clear_submit = 0;
    bool unknown = true;
    std::optional<Coefficients> projection;

    void add(ID3D12CommandQueue *writer_queue, const Writes &writes, const WriteProjection &observed)
    {
        if (writes.recognized == 0 && !writes.unknown_pipeline && !writes.unknown_root && !writes.unknown_cbv)
            return;
        if (queue != writer_queue || observed.mixed || writes.unknown_pipeline || writes.unknown_root || writes.unknown_cbv ||
            observed.unknown_mapping || !observed.coefficients || (projection && *projection != *observed.coefficients))
            unknown = true;
        if (observed.coefficients)
            projection = observed.coefficients;
    }
};

Hooks hooks;
std::atomic<bool> enabled = false;
bool profile_hooks = false;
std::atomic<bool> scene_enabled = false;
SceneDrawProbe scene_probe;
struct SceneViewBindings {
    using Views = std::map<SIZE_T, ID3D12Resource *>;
    std::mutex lock;
    Views views;
    std::unordered_map<ID3D12RootSignature *, std::vector<TableSlot>> roots;

    // Most D3D12 descriptor writes never touch a HUD-less view. The page
    // counts let those writes skip the sparse map and its lock. Hash
    // collisions only make a write take the checked path.
    static constexpr SIZE_T page_shift = 8;
    static constexpr unsigned bucket_bits = 13;
    std::array<std::atomic<unsigned>, 1 << bucket_bits> page_counts{};

    static size_t bucket(SIZE_T page) { return size_t((uint64_t(page) * 0x9e3779b97f4a7c15ull) >> (64 - bucket_bits)); }

    bool may_touch(SIZE_T address, SIZE_T bytes) const
    {
        const SIZE_T first = address >> page_shift;
        const SIZE_T last = (address + bytes - 1) >> page_shift;
        if (last < first || last - first > 64)
            return true;
        for (SIZE_T page = first; page <= last; ++page)
            if (page_counts[bucket(page)].load(std::memory_order_acquire))
                return true;
        return false;
    }

    Views::iterator erase(Views::iterator it)
    {
        const size_t index = bucket(it->first >> page_shift);
        auto next = views.erase(it);
        page_counts[index].fetch_sub(1, std::memory_order_release);
        return next;
    }

    void set(SIZE_T address, ID3D12Resource *resource)
    {
        const auto it = views.find(address);
        if (!resource) {
            if (it != views.end())
                erase(it);
            return;
        }
        if (it != views.end()) {
            it->second = resource;
            return;
        }
        page_counts[bucket(address >> page_shift)].fetch_add(1, std::memory_order_release);
        views.emplace(address, resource);
    }
};

SceneViewBindings &scene_bindings()
{
    // Descriptor heaps may release their metadata after core teardown begins.
    static auto *bindings = new SceneViewBindings;
    return *bindings;
}

#define DEPTH_PROFILE(name)                                                                                                      \
    static const uint32_t profile_id = profile_hooks ? perf::probe("depth writer", name) : 0;                                    \
    perf::Scope profile_scope(profile_id)
DepthResourceFilter watched = nullptr;
std::mutex mutex;
std::shared_mutex pipeline_metadata;
std::map<SIZE_T, Descriptor> descriptors;
std::unordered_map<ID3D12Resource *, Mapping> mappings;
std::unordered_map<ID3D12RootSignature *, TableSlot> roots;
std::unordered_map<ID3D12PipelineState *, bool> pipelines;
std::unordered_map<ID3D12CommandList *, DepthWriterList> command_lists;
uint64_t submitted = 0;
unsigned trace_left = 0;
std::unordered_map<ID3D12CommandSignature *, bool> indirect_draws;
std::unordered_map<ID3D12Resource *, DepthGeneration> generations;
std::unordered_map<ID3D12Resource *, DepthGeneration> copies;

// Successful observer hooks are resident for the process lifetime. Keep
// SafetyHook's synchronized call while the set is still being installed or
// rolled back. Once armed, the trampoline is immutable and can run the
// game's parallel D3D12 calls without a per-method lock.
template <class Ret, class... Args> Ret call_original(safetyhook::InlineHook &hook, Args... args)
{
    if (enabled.load(std::memory_order_acquire) || scene_enabled.load(std::memory_order_acquire))
        return hook.unsafe_call<Ret>(args...);
    return hook.call<Ret>(args...);
}

using CbvSlot = std::atomic<D3D12_GPU_VIRTUAL_ADDRESS>;

struct CbvHeap {
    CbvHeap(SIZE_T begin, UINT stride, UINT count, bool depth, bool scene)
        : begin(begin), stride(stride), count(count), scene(scene), slots(depth ? std::make_unique<CbvSlot[]>(count) : nullptr)
    {
    }

    const SIZE_T begin;
    const UINT stride, count;
    const bool scene;
    const std::unique_ptr<CbvSlot[]> slots;
    std::atomic<bool> alive = true;

    CbvSlot *lookup(SIZE_T at, UINT length) const
    {
        if (!slots || at < begin || !alive.load(std::memory_order_acquire))
            return nullptr;
        const SIZE_T offset = at - begin;
        const SIZE_T index = offset / stride;
        if (index >= count || length > count - index || offset % stride != 0)
            return nullptr;
        return slots.get() + index;
    }
};

struct CbvHeapDirectory {
    std::shared_mutex mutex;
    std::map<SIZE_T, std::shared_ptr<CbvHeap>> heaps;
};

CbvHeapDirectory &cbv_directory()
{
    // D3D12 can destroy heaps during process shutdown.
    static auto *directory = new CbvHeapDirectory;
    return *directory;
}

class CbvHeapLifetime final : public IUnknown {
public:
    explicit CbvHeapLifetime(std::shared_ptr<CbvHeap> heap) : heap_(std::move(heap)) {}

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **out) override
    {
        if (!out)
            return E_POINTER;
        *out = nullptr;
        if (iid != __uuidof(IUnknown))
            return E_NOINTERFACE;
        *out = static_cast<IUnknown *>(this);
        AddRef();
        return S_OK;
    }

    ULONG STDMETHODCALLTYPE AddRef() override { return ++references_; }

    ULONG STDMETHODCALLTYPE Release() override
    {
        const ULONG references = --references_;
        if (!references) {
            heap_->alive.store(false, std::memory_order_release);
            if (heap_->slots) {
                auto &directory = cbv_directory();
                std::unique_lock lock(directory.mutex);
                const auto it = directory.heaps.find(heap_->begin);
                if (it != directory.heaps.end() && it->second == heap_)
                    directory.heaps.erase(it);
            }
            if (heap_->scene) {
                auto &bindings = scene_bindings();
                std::lock_guard lock(bindings.lock);
                const auto end = heap_->begin + SIZE_T(heap_->count) * heap_->stride;
                auto it = bindings.views.lower_bound(heap_->begin);
                while (it != bindings.views.end() && it->first < end)
                    it = bindings.erase(it);
            }
            delete this;
        }
        return references;
    }

private:
    std::atomic<ULONG> references_ = 1;
    std::shared_ptr<CbvHeap> heap_;
};

class CbvSlotCache {
public:
    CbvSlot *lookup(SIZE_T at, UINT length = 1)
    {
        if (heap_) {
            if (auto *slot = heap_->lookup(at, length))
                return slot;
        }

        auto &directory = cbv_directory();
        std::shared_lock lock(directory.mutex);
        auto it = directory.heaps.upper_bound(at);
        if (it == directory.heaps.begin())
            return nullptr;
        --it;
        auto *slot = it->second->lookup(at, length);
        if (slot)
            heap_ = it->second;
        return slot;
    }

private:
    std::shared_ptr<CbvHeap> heap_;
};

HRESULT STDMETHODCALLTYPE create_heap(ID3D12Device *device, const D3D12_DESCRIPTOR_HEAP_DESC *desc, REFIID iid, void **out)
{
    const HRESULT result = call_original<HRESULT>(hooks.heap, device, desc, &iid, out);
    if ((!enabled && !scene_enabled) || FAILED(result) || !out || !*out || !desc ||
        desc->Type != D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV)
        return result;

    ID3D12DescriptorHeap *heap = nullptr;
    if (FAILED(static_cast<IUnknown *>(*out)->QueryInterface(IID_PPV_ARGS(&heap))))
        return result;

    const SIZE_T begin = heap->GetCPUDescriptorHandleForHeapStart().ptr;
    const UINT stride = device->GetDescriptorHandleIncrementSize(desc->Type);
    if (begin && stride && desc->NumDescriptors) {
        auto metadata = std::make_shared<CbvHeap>(begin, stride, desc->NumDescriptors, enabled, scene_enabled);
        auto *lifetime = new CbvHeapLifetime(metadata);
        constexpr GUID key = {0x8310856e, 0x42fe, 0x4d21, {0x92, 0xf9, 0xb5, 0x28, 0x2b, 0xc2, 0x61, 0x83}};
        if (SUCCEEDED(heap->SetPrivateDataInterface(key, lifetime)) && metadata->slots) {
            auto &directory = cbv_directory();
            std::unique_lock lock(directory.mutex);
            directory.heaps.insert_or_assign(begin, std::move(metadata));
        }
        lifetime->Release();
    }
    heap->Release();
    return result;
}

void set_cbv(SIZE_T at, D3D12_GPU_VIRTUAL_ADDRESS address)
{
    thread_local CbvSlotCache cache;
    if (auto *slot = cache.lookup(at))
        slot->store(address, std::memory_order_relaxed);
}

void set_scene_view(SIZE_T handle, ID3D12Resource *resource = nullptr)
{
    if (!scene_enabled)
        return;
    auto &bindings = scene_bindings();
    if (!resource && !bindings.may_touch(handle, 1))
        return;
    std::lock_guard lock(bindings.lock);
    bindings.set(handle, resource);
}

void copy_scene_views(SIZE_T dst, SIZE_T src, UINT count, UINT stride)
{
    if (!scene_enabled || !count || !stride || dst == src)
        return;
    auto &bindings = scene_bindings();
    const SIZE_T bytes = SIZE_T(count) * stride;
    if (!bindings.may_touch(src, bytes) && !bindings.may_touch(dst, bytes))
        return;

    std::lock_guard lock(bindings.lock);
    auto &scene_views = bindings.views;
    if (count == 1) {
        const auto view = scene_views.find(src);
        bindings.set(dst, view != scene_views.end() ? view->second : nullptr);
        return;
    }
    thread_local std::vector<std::pair<SIZE_T, ID3D12Resource *>> copies;
    copies.clear();
    for (auto it = scene_views.lower_bound(src); it != scene_views.end() && it->first - src < bytes; ++it)
        if ((it->first - src) % stride == 0)
            copies.emplace_back(it->first - src, it->second);
    for (auto it = scene_views.lower_bound(dst); it != scene_views.end() && it->first - dst < bytes;)
        if ((it->first - dst) % stride == 0)
            it = bindings.erase(it);
        else
            ++it;
    for (const auto &[offset, resource] : copies)
        bindings.set(dst + offset, resource);
}

void STDMETHODCALLTYPE create_cbv(ID3D12Device *device, const D3D12_CONSTANT_BUFFER_VIEW_DESC *desc,
                                  D3D12_CPU_DESCRIPTOR_HANDLE at)
{
    DEPTH_PROFILE("CBV descriptors");
    call_original<void>(hooks.cbv, device, desc, at);
    if (enabled)
        set_cbv(at.ptr, desc && desc->SizeInBytes == scene_size ? desc->BufferLocation : 0);
    set_scene_view(at.ptr);
}

void STDMETHODCALLTYPE create_srv(ID3D12Device *device, ID3D12Resource *resource, const D3D12_SHADER_RESOURCE_VIEW_DESC *desc,
                                  D3D12_CPU_DESCRIPTOR_HANDLE at)
{
    call_original<void>(hooks.srv, device, resource, desc, at);
    set_scene_view(at.ptr);
    if (enabled)
        set_cbv(at.ptr, 0);
}

void STDMETHODCALLTYPE create_uav(ID3D12Device *device, ID3D12Resource *resource, ID3D12Resource *counter,
                                  const D3D12_UNORDERED_ACCESS_VIEW_DESC *desc, D3D12_CPU_DESCRIPTOR_HANDLE at)
{
    call_original<void>(hooks.uav, device, resource, counter, desc, at);
    if (scene_enabled) {
        const bool base = !desc || (desc->ViewDimension == D3D12_UAV_DIMENSION_TEXTURE2D && desc->Texture2D.MipSlice == 0 &&
                                    desc->Texture2D.PlaneSlice == 0);
        set_scene_view(at.ptr, base && resource && scene_probe.watches_uav(resource) ? resource : nullptr);
    }
    if (enabled)
        set_cbv(at.ptr, 0);
}

void copy_cbvs(SIZE_T dst, SIZE_T src, UINT count)
{
    if (!count || dst == src)
        return;
    thread_local CbvSlotCache sources, destinations;
    auto *destination = destinations.lookup(dst, count);
    if (!destination)
        return;
    auto *source = sources.lookup(src, count);
    // Preserve the source if two contiguous ranges overlap.
    const bool backwards = source && dst > src;
    for (UINT i = 0; i < count; ++i) {
        const UINT index = backwards ? count - 1 - i : i;
        destination[index].store(source ? source[index].load(std::memory_order_relaxed) : 0, std::memory_order_relaxed);
    }
}

void put_dsv(SIZE_T at, Descriptor value)
{
    if (value.depth)
        descriptors[at] = value;
    else
        descriptors.erase(at);
}

void STDMETHODCALLTYPE create_dsv(ID3D12Device *device, ID3D12Resource *resource, const D3D12_DEPTH_STENCIL_VIEW_DESC *desc,
                                  D3D12_CPU_DESCRIPTOR_HANDLE at)
{
    DEPTH_PROFILE("depth views");
    call_original<void>(hooks.dsv, device, resource, desc, at);
    if (!enabled)
        return;
    std::lock_guard lock(mutex);
    put_dsv(at.ptr, {resource, desc && (desc->Flags & D3D12_DSV_FLAG_READ_ONLY_DEPTH)});
}

bool tracked_heap(D3D12_DESCRIPTOR_HEAP_TYPE type)
{
    return type == D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV || type == D3D12_DESCRIPTOR_HEAP_TYPE_DSV;
}

void copy_dsvs(SIZE_T dst, SIZE_T src, UINT count, UINT stride)
{
    if (!count || !stride || dst == src)
        return;
    if (count == 1) {
        const auto it = descriptors.find(src);
        put_dsv(dst, it == descriptors.end() ? Descriptor{} : it->second);
        return;
    }
    // A bulk copy only needs to visit tracked depth views.
    const SIZE_T bytes = SIZE_T(count) * stride;
    thread_local std::vector<std::pair<SIZE_T, Descriptor>> copied;
    copied.clear();
    for (auto it = descriptors.lower_bound(src); it != descriptors.end() && it->first - src < bytes; ++it) {
        if ((it->first - src) % stride == 0)
            copied.emplace_back(it->first - src, it->second);
    }
    for (auto it = descriptors.lower_bound(dst); it != descriptors.end() && it->first - dst < bytes;) {
        if ((it->first - dst) % stride == 0)
            it = descriptors.erase(it);
        else
            ++it;
    }
    for (const auto &[offset, descriptor] : copied)
        descriptors.emplace(dst + offset, descriptor);
}

void STDMETHODCALLTYPE copy_simple(ID3D12Device *device, UINT count, D3D12_CPU_DESCRIPTOR_HANDLE dst,
                                   D3D12_CPU_DESCRIPTOR_HANDLE src, D3D12_DESCRIPTOR_HEAP_TYPE type)
{
    DEPTH_PROFILE("simple descriptor copies");
    call_original<void>(hooks.copy_simple, device, count, dst, src, type);
    if ((!enabled && !scene_enabled) || !tracked_heap(type))
        return;
    if (type == D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV) {
        if (enabled)
            copy_cbvs(dst.ptr, src.ptr, count);
        if (scene_enabled)
            copy_scene_views(dst.ptr, src.ptr, count, device->GetDescriptorHandleIncrementSize(type));
    } else if (enabled) {
        std::lock_guard lock(mutex);
        copy_dsvs(dst.ptr, src.ptr, count, device->GetDescriptorHandleIncrementSize(type));
    }
}

void STDMETHODCALLTYPE copy_descriptors(ID3D12Device *device, UINT nd, const D3D12_CPU_DESCRIPTOR_HANDLE *dst, const UINT *ds,
                                        UINT ns, const D3D12_CPU_DESCRIPTOR_HANDLE *src, const UINT *ss,
                                        D3D12_DESCRIPTOR_HEAP_TYPE type)
{
    DEPTH_PROFILE("descriptor ranges");
    call_original<void>(hooks.copy, device, nd, dst, ds, ns, src, ss, type);
    if ((!enabled && !scene_enabled) || !tracked_heap(type))
        return;
    const bool cbv = type == D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
    if (!cbv && !enabled)
        return;
    std::unique_lock lock(mutex, std::defer_lock);
    if (!cbv)
        lock.lock();
    const UINT stride = device->GetDescriptorHandleIncrementSize(type);
    UINT d = 0, s = 0, di = 0, si = 0;
    while (d < nd && s < ns) {
        const UINT dsize = ds ? ds[d] : 1;
        const UINT ssize = ss ? ss[s] : 1;
        const UINT count = (std::min)(dsize - di, ssize - si);
        const SIZE_T to = dst[d].ptr + SIZE_T(di) * stride;
        const SIZE_T from = src[s].ptr + SIZE_T(si) * stride;
        if (cbv) {
            if (enabled)
                copy_cbvs(to, from, count);
            copy_scene_views(to, from, count, stride);
        } else {
            copy_dsvs(to, from, count, stride);
        }
        di += count;
        si += count;
        if (di == dsize) {
            ++d;
            di = 0;
        }
        if (si == ssize) {
            ++s;
            si = 0;
        }
    }
}

std::optional<TableSlot> scene_table(const void *blob, SIZE_T size, std::vector<TableSlot> &uavs)
{
    auto deserialize = reinterpret_cast<decltype(&D3D12CreateVersionedRootSignatureDeserializer)>(
        GetProcAddress(GetModuleHandleW(L"d3d12.dll"), "D3D12CreateVersionedRootSignatureDeserializer"));
    if (!deserialize)
        return {};
    ID3D12VersionedRootSignatureDeserializer *reader = nullptr;
    if (FAILED(deserialize(blob, size, IID_PPV_ARGS(&reader))))
        return {};
    const D3D12_VERSIONED_ROOT_SIGNATURE_DESC *desc = nullptr;
    std::optional<TableSlot> result;
    if (SUCCEEDED(reader->GetRootSignatureDescAtVersion(D3D_ROOT_SIGNATURE_VERSION_1_1, &desc))) {
        const auto &signature = desc->Desc_1_1;
        for (UINT t = 0; t < signature.NumParameters; ++t) {
            const auto &param = signature.pParameters[t];
            if (param.ParameterType != D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE)
                continue;
            const bool vertex =
                param.ShaderVisibility == D3D12_SHADER_VISIBILITY_ALL || param.ShaderVisibility == D3D12_SHADER_VISIBILITY_VERTEX;
            const bool pixel =
                param.ShaderVisibility == D3D12_SHADER_VISIBILITY_ALL || param.ShaderVisibility == D3D12_SHADER_VISIBILITY_PIXEL;
            UINT offset = 0;
            for (UINT i = 0; i < param.DescriptorTable.NumDescriptorRanges; ++i) {
                const auto &range = param.DescriptorTable.pDescriptorRanges[i];
                if (range.OffsetInDescriptorsFromTableStart != D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND)
                    offset = range.OffsetInDescriptorsFromTableStart;
                if (scene_enabled && pixel && range.RangeType == D3D12_DESCRIPTOR_RANGE_TYPE_UAV && range.NumDescriptors <= 64)
                    for (UINT index = 0; index < range.NumDescriptors; ++index)
                        uavs.push_back({t, offset + index});
                if (vertex && range.RangeType == D3D12_DESCRIPTOR_RANGE_TYPE_CBV && range.RegisterSpace == 0 &&
                    range.BaseShaderRegister <= 4 && 4 - range.BaseShaderRegister < range.NumDescriptors)
                    result = TableSlot{t, offset + 4 - range.BaseShaderRegister};
                offset += range.NumDescriptors;
            }
        }
    }
    reader->Release();
    return result;
}

HRESULT STDMETHODCALLTYPE create_root(ID3D12Device *device, UINT mask, const void *blob, SIZE_T size, REFIID iid, void **out)
{
    auto hr = call_original<HRESULT>(hooks.root, device, mask, blob, size, iid, out);
    if ((!enabled && !scene_enabled) || FAILED(hr) || !out || !*out || iid != __uuidof(ID3D12RootSignature))
        return hr;
    std::vector<TableSlot> uavs;
    auto slot = scene_table(blob, size, uavs);
    auto *root = static_cast<ID3D12RootSignature *>(*out);
    if (scene_enabled) {
        auto &bindings = scene_bindings();
        std::lock_guard lock(bindings.lock);
        if (!uavs.empty())
            bindings.roots[root] = std::move(uavs);
        else
            bindings.roots.erase(root);
    }
    if (enabled) {
        std::lock_guard lock(pipeline_metadata);
        if (slot)
            roots[root] = *slot;
        else
            roots.erase(root);
    }
    return hr;
}

HRESULT STDMETHODCALLTYPE create_pso(ID3D12Device *device, const D3D12_GRAPHICS_PIPELINE_STATE_DESC *desc, REFIID iid, void **out)
{
    auto hr = call_original<HRESULT>(hooks.pso, device, desc, iid, out);
    if (enabled && SUCCEEDED(hr) && out && *out && desc) {
        std::lock_guard lock(pipeline_metadata);
        pipelines[static_cast<ID3D12PipelineState *>(*out)] =
            desc->DepthStencilState.DepthEnable && desc->DepthStencilState.DepthWriteMask == D3D12_DEPTH_WRITE_MASK_ALL;
    }
    return hr;
}

HRESULT STDMETHODCALLTYPE map(ID3D12Resource *resource, UINT sub, const D3D12_RANGE *range, void **out)
{
    auto hr = call_original<HRESULT>(hooks.map, resource, sub, range, out);
    if (enabled && SUCCEEDED(hr) && sub == 0 && out && *out) {
        const auto desc = resource->GetDesc();
        if (desc.Dimension == D3D12_RESOURCE_DIMENSION_BUFFER) {
            std::lock_guard lock(mutex);
            mappings[resource] = {resource->GetGPUVirtualAddress(), desc.Width, static_cast<const std::byte *>(*out)};
        }
    }
    return hr;
}

void STDMETHODCALLTYPE unmap(ID3D12Resource *resource, UINT sub, const D3D12_RANGE *range)
{
    if (enabled && sub == 0) {
        std::lock_guard lock(mutex);
        mappings.erase(resource);
    }
    call_original<void>(hooks.unmap, resource, sub, range);
}

SIZE_T scene_descriptor_slot(const ListState &state, TableSlot slot, DepthWriterList &writer)
{
    if (slot.table >= state.tables || !(state.live_graphics_tables & (uint64_t{1} << slot.table)))
        return 0;
    const bool same_heap =
        writer.scene_heap && std::find(state.heap, state.heap + state.heaps, writer.scene_heap) != state.heap + state.heaps;
    if (!same_heap) {
        writer.scene_heap = nullptr;
        for (UINT i = 0; i < state.heaps; ++i) {
            auto *heap = state.heap[i];
            const auto desc = heap->GetDesc();
            if (desc.Type != D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV)
                continue;
            ID3D12Device *device = nullptr;
            if (FAILED(heap->GetDevice(IID_PPV_ARGS(&device))))
                return 0;
            writer.descriptor_stride = device->GetDescriptorHandleIncrementSize(desc.Type);
            release(device);
            writer.gpu_begin = heap->GetGPUDescriptorHandleForHeapStart().ptr;
            writer.cpu_begin = heap->GetCPUDescriptorHandleForHeapStart().ptr;
            writer.descriptor_count = desc.NumDescriptors;
            writer.scene_heap = heap;
            break;
        }
    }
    const UINT stride = writer.descriptor_stride;
    const UINT64 table = state.table[slot.table];
    if (!writer.scene_heap || !stride || !table || table < writer.gpu_begin || (table - writer.gpu_begin) % stride)
        return 0;
    const UINT64 index = (table - writer.gpu_begin) / stride + slot.offset;
    if (index >= writer.descriptor_count)
        return 0;
    return writer.cpu_begin + SIZE_T(index) * stride;
}

std::optional<Coefficients> read_projection(D3D12_GPU_VIRTUAL_ADDRESS cbv)
{
    const auto address = cbv + projection_offset + 40;
    for (const auto &[resource, region] : mappings) {
        if (address < region.base)
            continue;
        const UINT64 offset = address - region.base;
        std::array<float, 6> row{};
        if (offset > region.size || region.size - offset < sizeof row)
            continue;
        SIZE_T read = 0;
        if (!ReadProcessMemory(GetCurrentProcess(), region.bytes + offset, row.data(), sizeof row, &read) || read != sizeof row ||
            !std::isfinite(row[0]) || row[1] != -1.0f || !std::isfinite(row[4]) || row[4] <= 0 || row[5] != 0.0f)
            return {};
        return Coefficients{row[0], row[1], row[4], row[5]};
    }
    return {};
}

void record_draw(ID3D12GraphicsCommandList *list, ID3D12CommandSignature *indirect = nullptr)
{
    DEPTH_PROFILE("draw binding capture");
    if (!enabled)
        return;
    const auto *state = recorded_depth_bindings(list);
    if (!state)
        return;
    // The command-list recording thread owns these events until the list is closed.
    auto &writes = state->depth_writer->pending_writes();
    std::shared_lock lock(pipeline_metadata);
    if (indirect) {
        auto signature = indirect_draws.find(indirect);
        if (signature == indirect_draws.end() || !signature->second) {
            ++writes.unknown_pipeline;
            return;
        }
    }
    if (!state->known) {
        ++writes.unknown_pipeline;
        return;
    }
    auto pso = pipelines.find(state->pso);
    if (pso == pipelines.end()) {
        ++writes.unknown_pipeline;
        return;
    }
    if (!pso->second)
        return;
    auto root = roots.find(state->graphics_root);
    if (root == roots.end()) {
        ++writes.unknown_root;
        return;
    }
    const TableSlot scene = root->second;
    lock.unlock();
    const SIZE_T descriptor = scene_descriptor_slot(*state, scene, *state->depth_writer);
    if (!descriptor) {
        ++writes.unknown_cbv;
        return;
    }
    writes.add(descriptor);
}

ID3D12Resource *bound_scene_uav(ID3D12GraphicsCommandList *list)
{
    DEPTH_PROFILE("scene draw binding");
    ListState state{};
    if (!list_state(list, state))
        return nullptr;
    ID3D12Resource *match = nullptr;
    {
        auto &bindings = scene_bindings();
        std::lock_guard lock(bindings.lock);
        const auto tables = bindings.roots.find(state.graphics_root);
        if (tables == bindings.roots.end())
            return nullptr;
        DepthWriterList heap{};
        for (const auto slot : tables->second) {
            const auto entry = bindings.views.find(scene_descriptor_slot(state, slot, heap));
            if (entry == bindings.views.end() || !scene_probe.watches_uav(entry->second))
                continue;
            if (match && match != entry->second)
                return nullptr;
            match = entry->second;
        }
    }
    return match;
}

bool is_scene_draw()
{
    // The binding identifies the engine call that records the scene, independently of its outputs.
    void *frames[16]{};
    const auto count = RtlCaptureStackBackTrace(0, 16, frames, nullptr);
    const auto site = reinterpret_cast<void *>(scene_probe.return_site);
    return std::find(frames, frames + count, site) != frames + count;
}

void STDMETHODCALLTYPE draw(ID3D12GraphicsCommandList *list, UINT v, UINT n, UINT first, UINT base)
{
    DEPTH_PROFILE("direct draw dispatch");
    if (v && n)
        record_draw(list);
    const auto route = scene_enabled && v == 3 && n == 1 ? scene_probe.route(list) : SceneDrawRoute::disabled;
    ID3D12Resource *extra_output = nullptr;
    if (route == SceneDrawRoute::backbuffer_and_uav)
        extra_output = bound_scene_uav(list);
    const bool scene = (route == SceneDrawRoute::backbuffer || extra_output) && is_scene_draw();
    call_original<void>(hooks.draw, list, v, n, first, base);
    if (scene)
        scene_probe.recorded(list, route, extra_output);
}

void STDMETHODCALLTYPE indexed(ID3D12GraphicsCommandList *list, UINT indices, UINT n, UINT first, INT base, UINT start)
{
    DEPTH_PROFILE("indexed draw dispatch");
    if (indices && n)
        record_draw(list);
    call_original<void>(hooks.indexed, list, indices, n, first, base, start);
}

HRESULT STDMETHODCALLTYPE create_signature(ID3D12Device *device, const D3D12_COMMAND_SIGNATURE_DESC *desc,
                                           ID3D12RootSignature *root, REFIID iid, void **out)
{
    const auto hr = call_original<HRESULT>(hooks.signature, device, desc, root, iid, out);
    if (!enabled || FAILED(hr) || !out || !*out || !desc)
        return hr;
    // Indirect arguments can modify root constants and root descriptors, but
    // cannot set descriptor tables. The only accepted terminal commands are draws.
    bool draw_signature = false;
    if (desc->NumArgumentDescs) {
        auto type = desc->pArgumentDescs[desc->NumArgumentDescs - 1].Type;
        draw_signature = type == D3D12_INDIRECT_ARGUMENT_TYPE_DRAW || type == D3D12_INDIRECT_ARGUMENT_TYPE_DRAW_INDEXED;
    }
    std::lock_guard lock(pipeline_metadata);
    indirect_draws[static_cast<ID3D12CommandSignature *>(*out)] = draw_signature;
    return hr;
}

void STDMETHODCALLTYPE indirect(ID3D12GraphicsCommandList *list, ID3D12CommandSignature *signature, UINT max,
                                ID3D12Resource *args, UINT64 at, ID3D12Resource *count, UINT64 count_at)
{
    DEPTH_PROFILE("indirect draw dispatch");
    if (max)
        record_draw(list, signature);
    call_original<void>(hooks.indirect, list, signature, max, args, at, count, count_at);
}

void STDMETHODCALLTYPE clear(ID3D12GraphicsCommandList *list, D3D12_CPU_DESCRIPTOR_HANDLE view, D3D12_CLEAR_FLAGS flags,
                             FLOAT depth, UINT8 stencil, UINT count, const D3D12_RECT *rects)
{
    DEPTH_PROFILE("depth clear capture");
    if (enabled && (flags & D3D12_CLEAR_FLAG_DEPTH)) {
        std::lock_guard lock(mutex);
        auto dsv = descriptors.find(view.ptr);
        if (dsv != descriptors.end() && dsv->second.depth && watched(dsv->second.depth)) {
            auto *resource = dsv->second.depth;
            auto &entry = command_lists[list];
            const auto desc = resource->GetDesc();
            const bool entire =
                count == 0 || (count == 1 && rects && rects->left <= 0 && rects->top <= 0 && rects->right >= 0 &&
                               rects->bottom >= 0 && UINT64(rects->right) >= desc.Width && UINT(rects->bottom) >= desc.Height);
            const bool full = entire && desc.MipLevels == 1 && desc.DepthOrArraySize == 1;
            entry.events.push_back({full ? EventKind::clear : EventKind::unknown, resource});
        }
    }
    call_original<void>(hooks.clear, list, view, flags, depth, stencil, count, rects);
}

}

void depth_writer_target(ID3D12GraphicsCommandList *list, const D3D12_CPU_DESCRIPTOR_HANDLE *dsv)
{
    DEPTH_PROFILE("depth target capture");
    if (!enabled)
        return;
    std::lock_guard lock(mutex);
    auto it = dsv ? descriptors.find(dsv->ptr) : descriptors.end();
    const bool writes_depth = it != descriptors.end() && it->second.depth && !it->second.readonly && watched(it->second.depth);
    if (writes_depth) {
        auto &writer = command_lists[list];
        writer.target = it->second.depth;
        note_depth_target(list, &writer);
    } else {
        note_depth_target(list, nullptr);
    }
}

void depth_writer_invalidate_copy(ID3D12Resource *copy)
{
    if (!enabled)
        return;
    std::lock_guard lock(mutex);
    copies.erase(copy);
}

void depth_writer_copy(ID3D12GraphicsCommandList *list, ID3D12Resource *source, ID3D12Resource *copy)
{
    if (!enabled)
        return;
    std::lock_guard lock(mutex);
    command_lists[list].events.push_back({EventKind::copy, source, copy});
}

void depth_writer_texture_write(ID3D12GraphicsCommandList *list, ID3D12Resource *target)
{
    if (!enabled || !target || !watched(target))
        return;
    std::lock_guard lock(mutex);
    command_lists[list].events.push_back({EventKind::unknown, target});
}

bool depth_writer_active() { return enabled.load(std::memory_order_relaxed); }

PendingDepthProjectionPtr depth_writer_read(ID3D12GraphicsCommandList *list, ID3D12Resource *depth, bool copied,
                                            DepthProjectionUpload *upload)
{
    if (!enabled || !depth)
        return {};
    auto pending = std::make_shared<PendingDepthProjection>(PendingDepthProjection{upload});
    std::lock_guard lock(mutex);
    Event event{EventKind::read, depth};
    event.read = pending;
    event.copied = copied;
    command_lists[list].events.push_back(std::move(event));
    return pending;
}

void depth_writer_abandon(PendingDepthProjectionPtr &pending)
{
    if (!pending)
        return;
    std::lock_guard lock(mutex);
    pending->upload = nullptr;
    pending.reset();
}

void depth_writer_trace_next(unsigned limit)
{
    if (!enabled)
        return;
    std::lock_guard lock(mutex);
    trace_left = limit;
}

bool depth_writer_has_events(UINT count, ID3D12CommandList *const *lists)
{
    DEPTH_PROFILE("submission lookup");
    std::lock_guard lock(mutex);
    for (UINT i = 0; i < count; ++i) {
        const auto state = command_lists.find(lists[i]);
        if (state != command_lists.end() && !state->second.events.empty())
            return true;
    }
    return false;
}

void depth_writer_submit(ID3D12CommandQueue *queue, UINT count, ID3D12CommandList *const *lists)
{
    DEPTH_PROFILE("submission resolution");
    if (!enabled)
        return;
    std::lock_guard lock(mutex);
    const auto batch = static_cast<unsigned long long>(++submitted);
    // Every draw still proves its own binding. Read each distinct mapped range only
    // once, as close as possible to the queue submission that uses those bytes.
    std::vector<std::pair<D3D12_GPU_VIRTUAL_ADDRESS, std::optional<Coefficients>>> samples;
    const auto sample = [&samples](D3D12_GPU_VIRTUAL_ADDRESS address) {
        const auto known =
            std::find_if(samples.begin(), samples.end(), [address](const auto &entry) { return entry.first == address; });
        if (known != samples.end())
            return known->second;
        auto observed = read_projection(address);
        samples.emplace_back(address, observed);
        return observed;
    };
    for (UINT index = 0; index < count; ++index) {
        auto it = command_lists.find(lists[index]);
        if (it == command_lists.end())
            continue;
        for (const auto &event : it->second.events) {
            if (event.kind == EventKind::read) {
                auto pending = event.read.lock();
                if (!pending || !pending->upload)
                    continue;
                const auto &sources = event.copied ? copies : generations;
                auto owner = sources.find(event.depth);
                const bool valid = owner != sources.end() && owner->second.queue == queue && !owner->second.unknown &&
                                   owner->second.projection.has_value();
                if (valid)
                    *pending->upload = {1, *owner->second.projection};
                pending->upload = nullptr;
                if (trace_left) {
                    const auto coeff = valid ? *owner->second.projection : Coefficients{};
                    swofty::log("[depth-writer] read submit=%llu list=%u texture=%p copied=%d valid=%d coeff=%.9g,%.9g,%.9g,%.9g",
                                batch, index, static_cast<void *>(event.depth), int(event.copied), int(valid), coeff[0], coeff[1],
                                coeff[2], coeff[3]);
                    --trace_left;
                }
                continue;
            }
            auto &state = generations[event.depth];
            if (event.kind == EventKind::clear) {
                state = {queue, batch, false, {}};
            } else if (event.kind == EventKind::writes) {
                const auto &w = event.writes;
                WriteProjection observed;
                unsigned unknown_cbv = 0;
                const auto observe = [&](SIZE_T at) {
                    thread_local CbvSlotCache cache;
                    const auto *slot = cache.lookup(at);
                    const auto address = slot ? slot->load(std::memory_order_relaxed) : 0;
                    if (address)
                        observed.add(sample(address));
                    else
                        ++unknown_cbv;
                };
                if (w.first)
                    observe(w.first);
                for (auto at : w.others)
                    observe(at);
                state.add(queue, w, observed);
                state.unknown |= unknown_cbv != 0;
                if (!trace_left)
                    continue;
                const auto p = observed.coefficients.value_or(Coefficients{});
                swofty::log("[depth-writer] submit=%llu list=%u queue=%p depth=%p draws=%u unknown=%u/%u/%u/%u mixed=%d "
                            "coeff=%.9g,%.9g,%.9g,%.9g",
                            batch, index, static_cast<void *>(queue), static_cast<void *>(event.depth), w.recognized,
                            w.unknown_pipeline, w.unknown_root, w.unknown_cbv + unknown_cbv, observed.unknown_mapping,
                            int(observed.mixed), p[0], p[1], p[2], p[3]);
                --trace_left;
            } else if (event.kind == EventKind::unknown) {
                state.unknown = true;
            } else {
                const bool valid = queue == state.queue && !state.unknown && state.projection.has_value();
                if (valid)
                    copies[event.copy] = state;
                else
                    copies.erase(event.copy);
                if (!trace_left)
                    continue;
                const auto p = valid ? *state.projection : Coefficients{};
                swofty::log(
                    "[depth-writer] submit=%llu list=%u queue=%p copy=%p source=%p clear=%llu known=%d coeff=%.9g,%.9g,%.9g,%.9g",
                    batch, index, static_cast<void *>(queue), static_cast<void *>(event.copy), static_cast<void *>(event.depth),
                    static_cast<unsigned long long>(state.clear_submit), int(valid), p[0], p[1], p[2], p[3]);
                --trace_left;
            }
        }
    }
}

void depth_writer_reset(ID3D12GraphicsCommandList *list)
{
    DEPTH_PROFILE("list reset");
    if (!enabled)
        return;
    std::lock_guard lock(mutex);
    if (auto entry = command_lists.find(list); entry != command_lists.end()) {
        entry->second.events.clear();
        entry->second.scene_heap = nullptr;
        entry->second.target = nullptr;
    }
}

static bool install_draw_probes(DepthResourceFilter filter, SceneDrawProbe scene)
{
    char profile[8] = {};
    profile_hooks = GetEnvironmentVariableA("SWOFTY_DEPTH_WRITER_PROFILE", profile, sizeof profile) && profile[0] == '1';
    ID3D12Device *device = probe_device();
    if (!device)
        return false;
    ID3D12CommandAllocator *allocator = nullptr;
    ID3D12GraphicsCommandList *list = nullptr;
    ID3D12Resource *buffer = nullptr;
    D3D12_HEAP_PROPERTIES heap{};
    heap.Type = D3D12_HEAP_TYPE_UPLOAD;
    D3D12_RESOURCE_DESC desc{};
    desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    desc.Width = 256;
    desc.Height = 1;
    desc.DepthOrArraySize = 1;
    desc.MipLevels = 1;
    desc.SampleDesc.Count = 1;
    desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    bool ok =
        SUCCEEDED(device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&allocator))) &&
        SUCCEEDED(device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, allocator, nullptr, IID_PPV_ARGS(&list))) &&
        (!filter || SUCCEEDED(device->CreateCommittedResource(
                        &heap, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&buffer))));
    if (ok) {
        auto **d = *reinterpret_cast<void ***>(device);
        auto **l = *reinterpret_cast<void ***>(list);
        ok = install(hooks.heap, d[14], reinterpret_cast<void *>(&create_heap), "draw probe CreateDescriptorHeap") &&
             install(hooks.srv, d[18], reinterpret_cast<void *>(&create_srv), "draw probe CreateShaderResourceView") &&
             install(hooks.uav, d[19], reinterpret_cast<void *>(&create_uav), "draw probe CreateUnorderedAccessView") &&
             install(hooks.cbv, d[17], reinterpret_cast<void *>(&create_cbv), "draw probe CreateConstantBufferView") &&
             install(hooks.copy, d[23], reinterpret_cast<void *>(&copy_descriptors), "draw probe CopyDescriptors") &&
             install(hooks.copy_simple, d[24], reinterpret_cast<void *>(&copy_simple), "draw probe CopyDescriptorsSimple") &&
             install(hooks.root, d[16], reinterpret_cast<void *>(&create_root), "draw probe CreateRootSignature") &&
             install(hooks.draw, l[12], reinterpret_cast<void *>(&draw), "draw probe DrawInstanced");
        if (ok && filter) {
            auto **r = *reinterpret_cast<void ***>(buffer);
            ok = install(hooks.dsv, d[21], reinterpret_cast<void *>(&create_dsv), "depth writer CreateDepthStencilView") &&
                 install(hooks.pso, d[10], reinterpret_cast<void *>(&create_pso), "depth writer CreateGraphicsPipelineState") &&
                 install(hooks.map, r[8], reinterpret_cast<void *>(&map), "depth writer Map") &&
                 install(hooks.unmap, r[9], reinterpret_cast<void *>(&unmap), "depth writer Unmap") &&
                 install(hooks.indexed, l[13], reinterpret_cast<void *>(&indexed), "depth writer DrawIndexedInstanced") &&
                 install(hooks.indirect, l[59], reinterpret_cast<void *>(&indirect), "depth writer ExecuteIndirect") &&
                 install(hooks.signature, d[41], reinterpret_cast<void *>(&create_signature),
                         "depth writer CreateCommandSignature") &&
                 install(hooks.clear, l[47], reinterpret_cast<void *>(&clear), "depth writer ClearDepthStencilView");
        }
    }
    if (list)
        list->Close();
    release(buffer);
    release(list);
    release(allocator);
    release(device);
    if (!ok)
        hooks = {};
    watched = filter;
    scene_probe = scene;
    enabled.store(ok && filter, std::memory_order_release);
    scene_enabled.store(ok && scene.return_site, std::memory_order_release);
    return ok;
}

bool arm_graphics_draw_probes(DepthResourceFilter depth, SceneDrawProbe scene)
{
    static std::once_flag arm;
    std::call_once(arm, [depth, scene] { install_draw_probes(depth, scene); });
    return enabled.load(std::memory_order_acquire) || scene_enabled.load(std::memory_order_acquire);
}

}
