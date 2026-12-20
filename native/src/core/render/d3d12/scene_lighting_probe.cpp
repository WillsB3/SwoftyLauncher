#include "core/render/d3d12/scene_lighting_probe.hpp"
#include "core/render/d3d12/scene_lighting_logic.hpp"
#include "core/render/d3d12/scene_lighting_address_filter.hpp"
#include "core/render/d3d12_hooks.hpp"

#include <swofty/mixin.hpp>
#include <algorithm>
#include <atomic>
#include <map>
#include <mutex>
#include <string>
#include <string_view>
#include <climits>
#include <cstddef>
#include <unordered_map>
#include <vector>

namespace render::d3d12::scene_lighting {
namespace {
using Resource = std::shared_ptr<ID3D12Resource>;
Resource hold(ID3D12Resource *resource)
{
    if (!resource)
        return {};
    resource->AddRef();
    return Resource(resource, [](ID3D12Resource *r) { r->Release(); });
}
enum class Kind { none, primary, tonemap, volume, exposure, sky, point, spot, diffuse, probes, shadow };
Kind name_kind(LPCWSTR name)
{
    if (!name)
        return Kind::none;
    const std::wstring_view n(name);
    if (n == L"eaid://ego_package/mainRenderTarget.image")
        return Kind::primary;
    if (n == L"eaid://ego_package/tonemap_output.image")
        return Kind::tonemap;
    if (n == L"eaid://ego_package/IBL_VolumeTexture.image")
        return Kind::volume;
    if (n == L"eaid://ego_package/sceneExposureAndLuminance")
        return Kind::exposure;
    if (n.starts_with(L"eaid://ego_package/skyLight_buffer.srv"))
        return Kind::sky;
    if (n.starts_with(L"eaid://ego_package/pointLight_buffer.srv"))
        return Kind::point;
    if (n.starts_with(L"eaid://ego_package/spotLight_buffer.srv"))
        return Kind::spot;
    if (n == L"eaid://ego_package/IBL_interpolated_diffuse")
        return Kind::diffuse;
    if (n.starts_with(L"eaid://ego_package/imageBasedLight_buffer.srv"))
        return Kind::probes;
    if (n == L"eaid://ego_package/g_skyShadowTex.image")
        return Kind::shadow;
    return Kind::none;
}
struct Descriptor {
    ID3D12Resource *resource = nullptr;
    D3D12_SHADER_RESOURCE_VIEW_DESC srv{};
    D3D12_GPU_VIRTUAL_ADDRESS address = 0;
    UINT bytes = 0;
    Resource owned;
    DescriptorValue slot_value() const { return resource ? sparse_slot : cbv_value(address, bytes); }
    static Descriptor from_value(DescriptorValue value) { return {nullptr, {}, cbv_address(value), cbv_size(value), {}}; }
};
struct Mapping {
    D3D12_GPU_VIRTUAL_ADDRESS base;
    UINT64 bytes;
    const std::byte *data;
};
struct Root {
    std::optional<Slot> scene, grid;
    std::array<std::optional<Slot>, resource_count> views;
};
struct Handles {
    SIZE_T camera = 0, grid = 0;
    std::array<SIZE_T, resource_count> views{};
};
struct Source {
    Camera camera;
    Upload data;
    std::array<Descriptor, resource_count> resources;
    uintptr_t exposure_identity() const { return reinterpret_cast<uintptr_t>(resources[1].resource); }
    bool same_scene(const Source &other) const
    {
        if (!camera.same_view(other.camera))
            return false;
        if (!std::equal(std::begin(data.world_to_grid), std::end(data.world_to_grid), std::begin(other.data.world_to_grid)))
            return false;
        if (!std::equal(std::begin(data.grid_bounds), std::end(data.grid_bounds), std::begin(other.data.grid_bounds)))
            return false;
        if (!std::equal(std::begin(data.light_counts), std::end(data.light_counts), std::begin(other.data.light_counts)) ||
            !std::equal(std::begin(data.probe_counts), std::end(data.probe_counts), std::begin(other.data.probe_counts)))
            return false;
        if (resources[7].resource && other.resources[7].resource &&
            !std::equal(std::begin(data.sky_cascade), std::end(data.sky_cascade), std::begin(other.data.sky_cascade)))
            return false;
        for (unsigned i = 0; i < resource_count; ++i)
            if (resources[i].resource && other.resources[i].resource && resources[i].resource != other.resources[i].resource)
                return false;
        return true;
    }
    // Materials bind complementary subsets of a single scene's lights.
    // Merge only bindings proven to belong to the same scene and picture.
    void merge(Source other)
    {
        if (!resources[7].resource && other.resources[7].resource)
            std::copy(std::begin(other.data.sky_cascade), std::end(other.data.sky_cascade), data.sky_cascade);
        for (unsigned i = 0; i < resource_count; ++i)
            if (!resources[i].resource && other.resources[i].resource)
                resources[i] = std::move(other.resources[i]);
    }
};
enum class EventKind { forward, tone, barrier, read };
struct Event {
    EventKind kind;
    Handles bindings{};
    Resource resource;
    D3D12_RESOURCE_STATES state{};
    bool known = false;
    std::weak_ptr<Pending> pending;
};
struct List {
    Kind target = Kind::none;
    std::vector<Event> events;
    std::array<uintptr_t, resource_count + 2> last{};
    ID3D12DescriptorHeap *heap = nullptr;
    UINT64 gpu_base = 0;
    SIZE_T cpu_base = 0;
    UINT count = 0, stride = 0;
};
struct Queue {
    Timeline<Source> timeline;
    std::optional<Source> sample;
    uint64_t frame_key = 0;
    const char *reason = "no tone map";
};
struct Named {
    Kind kind;
    Resource resource;
};
struct State {
    AddressMembershipFilter lighting_resources;
    AddressMembershipFilter target_views;
    AddressMembershipFilter target_lists;
    std::mutex lock;
    std::map<SIZE_T, Descriptor> descriptors;
    std::unordered_map<ID3D12Resource *, Mapping> mappings;
    std::unordered_map<ID3D12RootSignature *, Root> roots;
    std::map<std::wstring, Named> names;
    std::unordered_map<ID3D12Resource *, Kind> named;
    std::unordered_map<SIZE_T, ID3D12Resource *> rtvs;
    std::unordered_map<ID3D12CommandList *, List> lists;
    std::unordered_map<ID3D12CommandQueue *, Queue> queues;
    std::unordered_map<ID3D12Resource *, D3D12_RESOURCE_STATES> states;
    unsigned reports = 0;
    bool trace = false;
};
State &state()
{
    static auto *value = new State;
    return *value;
}
std::atomic<bool> active = false;
thread_local ID3D12GraphicsCommandList *target_list = nullptr;
thread_local Kind target_kind = Kind::none;
constexpr Kind expected[] = {Kind::volume, Kind::exposure, Kind::sky,    Kind::point,
                             Kind::spot,   Kind::diffuse,  Kind::probes, Kind::shadow};
constexpr UINT registers[] = {48, 39, 77, 78, 79, 26, 81, 32};
bool is_scene_target(Kind kind)
{
    return kind == Kind::primary || kind == Kind::tonemap;
}
Kind kind_of(State &s, ID3D12Resource *r)
{
    auto it = s.named.find(r);
    return it == s.named.end() ? Kind::none : it->second;
}
const Descriptor *descriptor(State &s, SIZE_T handle)
{
    auto it = s.descriptors.find(handle);
    return it == s.descriptors.end() ? nullptr : &it->second;
}
std::optional<Descriptor> cbv_descriptor(State &s, SIZE_T handle)
{
    if (const auto value = cached_value(handle); value && *value != sparse_slot) {
        if (is_cbv_value(*value))
            return Descriptor::from_value(*value);
        return {};
    }
    const auto *entry = descriptor(s, handle);
    if (entry && entry->bytes)
        return *entry;
    return {};
}
void on_name(ID3D12Object *object, LPCWSTR name)
{
    if (!enabled() || !name)
        return;
    auto &s = state();
    std::lock_guard guard(s.lock);
    const auto kind = name_kind(name);
    auto *candidate = reinterpret_cast<ID3D12Resource *>(object);
    if (kind == Kind::none && !s.named.contains(candidate))
        return;
    ID3D12Resource *resource = nullptr;
    if (FAILED(object->QueryInterface(IID_PPV_ARGS(&resource))))
        return;
    auto reference = hold(resource);
    resource->Release();
    for (auto it = s.names.begin(); it != s.names.end();) {
        if (it->second.resource.get() == resource || it->first == name) {
            auto *old = it->second.resource.get();
            s.named.erase(old);
            s.states.erase(old);
            it = s.names.erase(it);
        } else
            ++it;
    }
    if (kind != Kind::none) {
        if (kind >= Kind::volume)
            s.lighting_resources.insert(reinterpret_cast<uintptr_t>(resource));
        if (is_scene_target(kind)) {
            // A resource can be named after its RTV has already been created.
            for (const auto &[handle, target] : s.rtvs)
                if (target == resource)
                    s.target_views.insert(handle);
        }
        s.named[resource] = kind;
        s.names.emplace(name, Named{kind, std::move(reference)});
    }
}
void on_rtv(ID3D12Resource *resource, D3D12_CPU_DESCRIPTOR_HANDLE at)
{
    if (!enabled())
        return;
    auto &s = state();
    std::lock_guard guard(s.lock);
    if (resource) {
        if (is_scene_target(kind_of(s, resource)))
            s.target_views.insert(at.ptr);
        s.rtvs[at.ptr] = resource;
    } else
        s.rtvs.erase(at.ptr);
}
void on_targets(ID3D12GraphicsCommandList *list, UINT count, const D3D12_CPU_DESCRIPTOR_HANDLE *rtvs, BOOL)
{
    if (!enabled())
        return;
    auto &s = state();
    const bool possible_target = count && rtvs && s.target_views.may_contain(rtvs[0].ptr);
    target_list = list;
    target_kind = Kind::none;
    // A command list that has never bound a scene target has no target state
    // to clear. This is safe across recording threads and list reuse.
    if (!possible_target && !s.target_lists.may_contain(reinterpret_cast<uintptr_t>(list)))
        return;
    std::lock_guard guard(s.lock);
    if (possible_target) {
        auto it = s.rtvs.find(rtvs[0].ptr);
        if (it != s.rtvs.end()) {
            const auto kind = kind_of(s, it->second);
            if (is_scene_target(kind)) {
                s.target_lists.insert(reinterpret_cast<uintptr_t>(list));
                target_kind = kind;
            }
        }
    }
    auto found = s.lists.find(list);
    if (found == s.lists.end()) {
        if (target_kind == Kind::none)
            return;
        found = s.lists.try_emplace(list).first;
    }
    auto &l = found->second;
    if (target_kind != l.target)
        l.last = {};
    l.target = target_kind;
}
bool may_affect_lighting(const AddressMembershipFilter &resources, const D3D12_RESOURCE_BARRIER &barrier)
{
    if (barrier.Type == D3D12_RESOURCE_BARRIER_TYPE_TRANSITION)
        return resources.may_contain(reinterpret_cast<uintptr_t>(barrier.Transition.pResource));
    if (barrier.Type != D3D12_RESOURCE_BARRIER_TYPE_ALIASING)
        return false;
    const auto before = reinterpret_cast<uintptr_t>(barrier.Aliasing.pResourceBefore);
    const auto after = reinterpret_cast<uintptr_t>(barrier.Aliasing.pResourceAfter);
    return may_affect_alias(resources, before, after);
}
void on_barriers(ID3D12GraphicsCommandList *list, UINT count, const D3D12_RESOURCE_BARRIER *barriers)
{
    if (!enabled() || !count || !barriers)
        return;
    auto &s = state();
    if (std::none_of(barriers, barriers + count, [&](const auto &barrier) {
            return may_affect_lighting(s.lighting_resources, barrier);
        }))
        return;
    std::lock_guard guard(s.lock);
    for (UINT i = 0; i < count; ++i) {
        const auto &b = barriers[i];
        if (b.Type == D3D12_RESOURCE_BARRIER_TYPE_ALIASING) {
            if (!b.Aliasing.pResourceBefore && !b.Aliasing.pResourceAfter)
                s.lists[list].events.push_back(Event{EventKind::barrier, {}, {}, {}, false, {}});
            for (auto *resource : {b.Aliasing.pResourceBefore, b.Aliasing.pResourceAfter}) {
                if (kind_of(s, resource) >= Kind::volume)
                    s.lists[list].events.push_back(Event{EventKind::barrier, {}, hold(resource), {}, false, {}});
            }
            continue;
        }
        if (b.Type != D3D12_RESOURCE_BARRIER_TYPE_TRANSITION)
            continue;
        const auto &t = b.Transition;
        const auto kind = kind_of(s, t.pResource);
        if (kind < Kind::volume)
            continue;
        const auto desc = t.pResource->GetDesc();
        // The shadow consumer binds slice zero only. Other array resources
        // are read as arrays and require a whole-resource state transition.
        if (kind == Kind::shadow && t.Subresource != 0 && t.Subresource != D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES)
            continue;
        const bool whole =
            t.Subresource == D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES ||
            (t.Subresource == 0 && desc.MipLevels == 1 &&
             (desc.Dimension == D3D12_RESOURCE_DIMENSION_BUFFER || desc.Dimension == D3D12_RESOURCE_DIMENSION_TEXTURE3D ||
              desc.DepthOrArraySize == 1 || kind == Kind::shadow));
        const bool known = whole && b.Flags != D3D12_RESOURCE_BARRIER_FLAG_BEGIN_ONLY;
        Event event{EventKind::barrier, {}, hold(t.pResource), t.StateAfter, known, {}};
        s.lists[list].events.push_back(std::move(event));
    }
}
SIZE_T table_handle(List &cache, const ListState &list, Slot slot)
{
    if (slot.table >= list.tables || !(list.live_graphics_tables & (uint64_t{1} << slot.table)))
        return 0;
    const auto table = list.table[slot.table];
    for (UINT i = 0; i < list.heaps; ++i) {
        auto *heap = list.heap[i];
        if (cache.heap != heap) {
            const auto desc = heap->GetDesc();
            if (desc.Type != D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV)
                continue;
            ID3D12Device *device = nullptr;
            if (FAILED(heap->GetDevice(IID_PPV_ARGS(&device))))
                return 0;
            cache.stride = device->GetDescriptorHandleIncrementSize(desc.Type);
            device->Release();
            cache.heap = heap;
            cache.count = desc.NumDescriptors;
            cache.gpu_base = heap->GetGPUDescriptorHandleForHeapStart().ptr;
            cache.cpu_base = heap->GetCPUDescriptorHandleForHeapStart().ptr;
        }
        const auto stride = cache.stride;
        const auto begin = cache.gpu_base;
        if (!stride || table < begin || (table - begin) % stride)
            continue;
        const UINT64 offset = (table - begin) / stride + slot.offset;
        if (offset >= cache.count)
            continue;
        return cache.cpu_base + SIZE_T(offset) * stride;
    }
    return 0;
}
bool read_bytes(State &s, D3D12_GPU_VIRTUAL_ADDRESS address, void *out, SIZE_T size)
{
    for (const auto &[resource, mapping] : s.mappings) {
        if (address < mapping.base)
            continue;
        const auto offset = address - mapping.base;
        if (offset > mapping.bytes || size > mapping.bytes - offset)
            continue;
        SIZE_T got = 0;
        return ReadProcessMemory(GetCurrentProcess(), mapping.data + offset, out, size, &got) && got == size;
    }
    return false;
}
bool read_camera(State &s, const Descriptor &descriptor, Camera &camera)
{
    if (descriptor.bytes != 5888)
        return false;
    return read_bytes(s, descriptor.address + 512, camera.inverse_view.data(), sizeof camera.inverse_view) &&
           read_bytes(s, descriptor.address + 880, camera.position.data(), sizeof camera.position) && camera.valid();
}
bool valid_view(State &s, const Descriptor *d, unsigned index)
{
    return d && d->resource && kind_of(s, d->resource) == expected[index];
}
std::optional<Source> source_of(State &s, const Handles &h)
{
    Source value;
    const auto camera_descriptor = cbv_descriptor(s, h.camera);
    if (!camera_descriptor || !read_camera(s, *camera_descriptor, value.camera))
        return {};
    const auto grid = cbv_descriptor(s, h.grid);
    if (!grid || grid->bytes != 256 || !read_bytes(s, grid->address, value.data.world_to_grid, 80))
        return {};
    uint32_t ibl_info[8]{};
    if (read_bytes(s, grid->address + 96, ibl_info, sizeof ibl_info))
        value.data.probe_counts[1] = ibl_info[6];
    for (float f : value.data.world_to_grid)
        if (!std::isfinite(f))
            return {};
    for (unsigned k = 0; k < 3; ++k)
        if (!std::isfinite(value.data.grid_bounds[k]) || value.data.grid_bounds[k] < 0 || value.data.grid_bounds[k] > 32)
            return {};
    std::copy(value.camera.inverse_view.begin(), value.camera.inverse_view.end(), value.data.inverse_view);
    std::copy(value.camera.position.begin(), value.camera.position.end(), value.data.camera_position);
    uint32_t light_counts[8]{};
    if (read_bytes(s, camera_descriptor->address + 4816, light_counts, sizeof light_counts)) {
        value.data.light_counts[0] = light_counts[0];
        value.data.light_counts[1] = light_counts[2];
        value.data.light_counts[2] = light_counts[4];
        value.data.light_counts[3] = light_counts[5];
        value.data.probe_counts[0] = light_counts[6];
    } else {
        value.data.light_counts[0] = UINT32_MAX;
        value.data.probe_counts[0] = UINT32_MAX;
    }
    const bool shadow_context =
        read_bytes(s, camera_descriptor->address + 2560, value.data.sky_cascade, sizeof value.data.sky_cascade);
    for (unsigned i = 0; i < resource_count; ++i) {
        const auto *d = descriptor(s, h.views[i]);
        if (i == 7 && !shadow_context)
            continue;
        if (valid_view(s, d, i)) {
            value.resources[i] = *d;
            value.resources[i].owned = hold(d->resource);
        }
    }
    if (!value.resources[1].resource ||
        (!value.resources[0].resource && !(value.resources[5].resource && value.resources[6].resource)))
        return {};
    return value;
}
bool shader_readable(State &s, const Descriptor &descriptor)
{
    if (!descriptor.resource)
        return false;
    D3D12_HEAP_PROPERTIES heap{};
    D3D12_HEAP_FLAGS flags{};
    if (SUCCEEDED(descriptor.resource->GetHeapProperties(&heap, &flags)) && heap.Type == D3D12_HEAP_TYPE_UPLOAD)
        return true;
    auto it = s.states.find(descriptor.resource);
    return it != s.states.end() && (it->second & D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
}
}

struct Pending {
    ID3D12Device *device;
    Upload *upload;
    D3D12_CPU_DESCRIPTOR_HANDLE first;
    UINT stride;
    std::array<Descriptor, resource_count> held{};
    uint64_t frame_key = 0;
    bool submitted = false;
};

bool enabled() { return active.load(std::memory_order_relaxed); }
void setup()
{
    wchar_t trace[2]{};
    state().trace = GetEnvironmentVariableW(L"SWOFTY_SCENE_LIGHTING_TRACE", trace, 2) == 1 && trace[0] == L'1';
    active.store(true, std::memory_order_release);
    on_setname(on_name);
    on_create_rtv(on_rtv);
    on_render_targets(on_targets);
    on_barrier_observe(on_barriers);
}
void heap_destroy(SIZE_T begin, UINT stride, UINT count)
{
    if (!enabled() || !stride)
        return;
    auto &s = state();
    std::lock_guard guard(s.lock);
    auto it = s.descriptors.lower_bound(begin);
    while (it != s.descriptors.end() && it->first - begin < SIZE_T(stride) * count)
        it = s.descriptors.erase(it);
}
void cbv(SIZE_T at, const D3D12_CONSTANT_BUFFER_VIEW_DESC *desc, DescriptorSlot *slot)
{
    if (!enabled())
        return;
    const auto value = desc ? cbv_value(desc->BufferLocation, desc->SizeInBytes) : empty_slot;
    if (replace_direct(slot, value))
        return;
    auto &s = state();
    std::lock_guard guard(s.lock);
    std::optional<Descriptor> entry;
    if (value != empty_slot)
        entry = Descriptor{nullptr, {}, desc->BufferLocation, desc->SizeInBytes, {}};
    store_tracked_descriptor(s.descriptors, at, slot, entry);
}
void srv(SIZE_T at, ID3D12Resource *resource, const D3D12_SHADER_RESOURCE_VIEW_DESC *desc, DescriptorSlot *slot)
{
    if (!enabled())
        return;
    bool candidate = false;
    if (resource && desc) {
        if (desc->ViewDimension == D3D12_SRV_DIMENSION_TEXTURE3D && desc->Format == DXGI_FORMAT_R16G16B16A16_FLOAT) {
            auto r = resource->GetDesc();
            candidate = r.Width == 224 && r.Height == 32 && r.DepthOrArraySize == 32 && desc->Texture3D.MostDetailedMip == 0;
        } else if (desc->ViewDimension == D3D12_SRV_DIMENSION_TEXTURE2DARRAY && desc->Format == DXGI_FORMAT_R32_FLOAT) {
            candidate = desc->Texture2DArray.FirstArraySlice == 0 && desc->Texture2DArray.ArraySize >= 4 &&
                        desc->Texture2DArray.MostDetailedMip == 0;
        } else if (desc->ViewDimension == D3D12_SRV_DIMENSION_TEXTURECUBEARRAY &&
                   desc->Format == DXGI_FORMAT_R16G16B16A16_FLOAT) {
            const auto r = resource->GetDesc();
            candidate = r.Width == 16 && r.Height == 16 && desc->TextureCubeArray.MostDetailedMip == 0;
        } else if (desc->ViewDimension == D3D12_SRV_DIMENSION_BUFFER && desc->Format == DXGI_FORMAT_UNKNOWN &&
                   desc->Buffer.FirstElement == 0) {
            const auto n = desc->Buffer.NumElements;
            const auto stride = desc->Buffer.StructureByteStride;
            candidate = (n == 16 && stride == 4) || (n == 4 && stride == 80) || (n == 256 && (stride == 48 || stride == 128)) ||
                        (n == 128 && stride == 160);
        }
    }
    if (!candidate && replace_direct(slot, empty_slot))
        return;
    auto &s = state();
    std::lock_guard guard(s.lock);
    std::optional<Descriptor> entry;
    if (candidate)
        entry = Descriptor{resource, *desc, 0, 0, {}};
    store_tracked_descriptor(s.descriptors, at, slot, entry);
}
void clear_descriptor(SIZE_T at, DescriptorSlot *slot)
{
    if (!enabled() || replace_direct(slot, empty_slot))
        return;
    auto &s = state();
    std::lock_guard guard(s.lock);
    store_tracked_descriptor(s.descriptors, at, slot, std::optional<Descriptor>{});
}
void copy(SIZE_T dst, SIZE_T src, UINT count, UINT stride, DescriptorSlot *destination, const DescriptorSlot *source)
{
    if (!enabled() || !count || !stride || dst == src)
        return;
    auto &s = state();
    std::lock_guard guard(s.lock);
    copy_tracked_descriptors(s.descriptors, dst, src, count, stride, destination, source);
}
void root(ID3D12RootSignature *signature, const void *blob, SIZE_T size)
{
    if (!enabled())
        return;
    auto deserialize = reinterpret_cast<decltype(&D3D12CreateVersionedRootSignatureDeserializer)>(
        GetProcAddress(GetModuleHandleW(L"d3d12.dll"), "D3D12CreateVersionedRootSignatureDeserializer"));
    if (!deserialize)
        return;
    ID3D12VersionedRootSignatureDeserializer *reader = nullptr;
    if (FAILED(deserialize(blob, size, IID_PPV_ARGS(&reader))))
        return;
    const D3D12_VERSIONED_ROOT_SIGNATURE_DESC *desc = nullptr;
    std::vector<Range> ranges;
    if (SUCCEEDED(reader->GetRootSignatureDescAtVersion(D3D_ROOT_SIGNATURE_VERSION_1_1, &desc))) {
        const auto &signature_desc = desc->Desc_1_1;
        for (UINT a = 0; a < signature_desc.NumParameters; ++a) {
            const auto &param = signature_desc.pParameters[a];
            if (param.ParameterType != D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE ||
                (param.ShaderVisibility != D3D12_SHADER_VISIBILITY_ALL &&
                 param.ShaderVisibility != D3D12_SHADER_VISIBILITY_PIXEL))
                continue;
            UINT offset = 0;
            for (UINT i = 0; i < param.DescriptorTable.NumDescriptorRanges; ++i) {
                const auto &range = param.DescriptorTable.pDescriptorRanges[i];
                if (range.OffsetInDescriptorsFromTableStart != D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND)
                    offset = range.OffsetInDescriptorsFromTableStart;
                ranges.push_back(
                    {a, offset, range.BaseShaderRegister, range.NumDescriptors, unsigned(range.RangeType), range.RegisterSpace});
                if (range.NumDescriptors == UINT_MAX)
                    break;
                offset += range.NumDescriptors;
            }
        }
    }
    reader->Release();
    Root layout;
    layout.scene = resolve(ranges, D3D12_DESCRIPTOR_RANGE_TYPE_CBV, 4);
    layout.grid = resolve(ranges, D3D12_DESCRIPTOR_RANGE_TYPE_CBV, 9);
    for (unsigned i = 0; i < resource_count; ++i)
        layout.views[i] = resolve(ranges, D3D12_DESCRIPTOR_RANGE_TYPE_SRV, registers[i]);
    auto &s = state();
    std::lock_guard guard(s.lock);
    if (layout.scene && layout.views[1])
        s.roots[signature] = layout;
    else
        s.roots.erase(signature);
}
void mapped(ID3D12Resource *resource, const void *Bytes)
{
    if (!enabled() || !Bytes)
        return;
    const auto desc = resource->GetDesc();
    if (desc.Dimension != D3D12_RESOURCE_DIMENSION_BUFFER)
        return;
    auto &s = state();
    std::lock_guard guard(s.lock);
    s.mappings[resource] = {resource->GetGPUVirtualAddress(), desc.Width, static_cast<const std::byte *>(Bytes)};
}
void unmapped(ID3D12Resource *resource)
{
    if (!enabled())
        return;
    auto &s = state();
    std::lock_guard guard(s.lock);
    s.mappings.erase(resource);
}
bool wants_draw(ID3D12GraphicsCommandList *list)
{
    return enabled() && target_list == list && is_scene_target(target_kind);
}
void draw(ID3D12GraphicsCommandList *list, const ListState *bindings)
{
    if (!bindings || !bindings->known || !wants_draw(list))
        return;
    auto &s = state();
    std::lock_guard guard(s.lock);
    auto found = s.lists.find(list);
    if (found == s.lists.end())
        return;
    auto &l = found->second;
    if (l.target != Kind::primary && l.target != Kind::tonemap)
        return;
    auto root = s.roots.find(bindings->graphics_root);
    if (root == s.roots.end())
        return;
    const auto &layout = root->second;
    Handles h;
    h.camera = table_handle(l, *bindings, *layout.scene);
    h.views[1] = table_handle(l, *bindings, *layout.views[1]);
    const auto camera = cbv_descriptor(s, h.camera);
    if (!camera || camera->bytes != 5888 || !valid_view(s, descriptor(s, h.views[1]), 1))
        return;
    std::array<uintptr_t, resource_count + 2> identity{};
    identity[0] = camera->address;
    identity[3] = reinterpret_cast<uintptr_t>(descriptor(s, h.views[1])->resource);
    if (l.target == Kind::primary) {
        if (!layout.grid)
            return;
        h.grid = table_handle(l, *bindings, *layout.grid);
        const auto grid = cbv_descriptor(s, h.grid);
        if (!grid || grid->bytes != 256)
            return;
        identity[1] = grid->address;
        for (unsigned i = 0; i < resource_count; ++i) {
            if (layout.views[i])
                h.views[i] = table_handle(l, *bindings, *layout.views[i]);
            const auto *d = descriptor(s, h.views[i]);
            if (valid_view(s, d, i))
                identity[i + 2] = reinterpret_cast<uintptr_t>(d->resource);
        }
        if (!identity[2] && !(identity[7] && identity[8]))
            return;
    }
    if (l.last == identity)
        return;
    l.last = identity;
    l.events.push_back(Event{l.target == Kind::primary ? EventKind::forward : EventKind::tone, h, {}, {}, false, {}});
}
void reset(ID3D12GraphicsCommandList *list)
{
    if (!enabled())
        return;
    if (target_list == list) {
        target_list = nullptr;
        target_kind = Kind::none;
    }
    auto &s = state();
    std::lock_guard guard(s.lock);
    s.lists.erase(list);
}
bool has_events(UINT count, ID3D12CommandList *const *lists)
{
    if (!enabled())
        return false;
    auto &s = state();
    std::lock_guard guard(s.lock);
    for (UINT i = 0; i < count; ++i) {
        auto found = s.lists.find(lists[i]);
        if (found != s.lists.end() && !found->second.events.empty())
            return true;
    }
    return false;
}
PendingPtr read(ID3D12GraphicsCommandList *list, ID3D12Device *device, Upload *upload, D3D12_CPU_DESCRIPTOR_HANDLE first,
                UINT stride, uint64_t frame_key)
{
    if (!enabled())
        return {};
    auto pending = std::make_shared<Pending>(Pending{device, upload, first, stride, {}, frame_key, false});
    auto &s = state();
    std::lock_guard guard(s.lock);
    s.lists[list].events.push_back(Event{EventKind::read, {}, {}, {}, false, pending});
    return pending;
}
void abandon(PendingPtr &pending) { pending.reset(); }
void submit(ID3D12CommandQueue *queue, UINT count, ID3D12CommandList *const *lists)
{
    if (!enabled())
        return;
    auto &s = state();
    std::vector<std::shared_ptr<Pending>> updates;
    {
        std::lock_guard guard(s.lock);
        auto &owner = s.queues[queue];
        auto &timeline = owner.timeline;
        for (UINT i = 0; i < count; ++i) {
            auto found = s.lists.find(lists[i]);
            if (found == s.lists.end())
                continue;
            for (auto &event : found->second.events) {
                switch (event.kind) {
                case EventKind::forward: {
                    owner.sample.reset();
                    auto source = source_of(s, event.bindings);
                    if (source)
                        timeline.forward(std::move(*source));
                    else
                        timeline.unknown_forward();
                    break;
                }
                case EventKind::tone: {
                    owner.sample.reset();
                    Camera camera;
                    const auto camera_descriptor = cbv_descriptor(s, event.bindings.camera);
                    auto *d = descriptor(s, event.bindings.views[1]);
                    if (camera_descriptor && read_camera(s, *camera_descriptor, camera) && valid_view(s, d, 1))
                        timeline.tonemap(camera, reinterpret_cast<uintptr_t>(d->resource));
                    else
                        timeline.reset();
                    break;
                }
                case EventKind::barrier:
                    if (!event.resource)
                        s.states.clear();
                    else if (event.known)
                        s.states[event.resource.get()] = event.state;
                    else
                        s.states.erase(event.resource.get());
                    break;
                case EventKind::read: {
                    auto pending = event.pending.lock();
                    if (!pending || !pending->upload || pending->submitted)
                        break;
                    pending->submitted = true;
                    if (!owner.sample || owner.frame_key != pending->frame_key) {
                        owner.reason = timeline.reason();
                        owner.sample = timeline.take();
                        owner.frame_key = pending->frame_key;
                    }
                    auto source = owner.sample;
                    *pending->upload = {};
                    if (source && shader_readable(s, source->resources[1])) {
                        source->data.valid = 2;
                        if (shader_readable(s, source->resources[0]))
                            source->data.valid |= 1;
                        if (source->data.light_counts[0] <= 256 && source->data.light_counts[1] <= 256 &&
                            source->data.light_counts[2] + source->data.light_counts[3] <= 4 &&
                            shader_readable(s, source->resources[2]) && shader_readable(s, source->resources[3]) &&
                            shader_readable(s, source->resources[4]))
                            source->data.valid |= 4;
                        if (source->data.probe_counts[0] <= 128 && shader_readable(s, source->resources[5]) &&
                            shader_readable(s, source->resources[6]))
                            source->data.valid |= 8;
                        if (shader_readable(s, source->resources[7]))
                            source->data.valid |= 16;
                        *pending->upload = source->data;
                        pending->held = std::move(source->resources);
                        updates.push_back(pending);
                    }
                    if (s.trace || s.reports++ < 120)
                        swofty::log(
                            "[scene-lighting] sample valid=%u association=%s readable volume=%d exposure=%d probe=%d shadow=%d",
                            pending->upload->valid, owner.reason, source && shader_readable(s, source->resources[0]),
                            source && shader_readable(s, source->resources[1]),
                            source && shader_readable(s, source->resources[5]),
                            source && shader_readable(s, source->resources[7]));
                    break;
                }
                }
            }
        }
    }
    // Descriptor callbacks can re-enter the probe. Their resources are held
    // until the consuming postfx slot's fence has completed.
    for (const auto &pending : updates) {
        for (unsigned k = 0; k < resource_count; ++k) {
            const auto &view = pending->held[k];
            if (!view.resource || (k == 0 && !(pending->upload->valid & 1)) ||
                (k >= 2 && k <= 4 && !(pending->upload->valid & 4)) || (k >= 5 && k <= 6 && !(pending->upload->valid & 8)) ||
                (k == 7 && !(pending->upload->valid & 16)))
                continue;
            D3D12_CPU_DESCRIPTOR_HANDLE at{pending->first.ptr + SIZE_T(k) * pending->stride};
            auto desc = view.srv;
            if (k == 7)
                desc.Texture2DArray.ArraySize = 1;
            pending->device->CreateShaderResourceView(view.resource, &desc, at);
        }
    }
}
}
