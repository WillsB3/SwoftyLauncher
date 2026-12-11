#include "core/render/stock_lens.hpp"

#include "core/render/d3d12/hooking.hpp"
#include "core/render/d3d12_hooks.hpp"
#include "core/runtime/build.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstring>
#include <mutex>
#include <swofty/mixin.hpp>

namespace render::d3d12 {
namespace {

safetyhook::InlineHook create_graphics, create_stream, draw;
using MatchedPipelines = std::array<std::atomic<ID3D12PipelineState *>, 8>;
MatchedPipelines matched_water{}, matched_dry{};
std::once_flag arm_once;
std::mutex matched_lock;
bool armed;
std::atomic<bool> reported_water{false}, reported_dry{false};

// The DXIL program hashes of the verified F1 25 screen-waterdrop graphics pair.
constexpr uint8_t VS_HASH[] = {0xf8, 0x44, 0x2e, 0x43, 0xfe, 0x3f, 0x14, 0x59, 0x98, 0xee, 0x37, 0x53, 0x49, 0xfb, 0xf1, 0x26};
constexpr uint8_t PS_HASH[] = {0xbf, 0x58, 0x92, 0x5d, 0xc5, 0xaa, 0x32, 0xf8, 0xc5, 0x30, 0x77, 0x13, 0x75, 0x37, 0x07, 0x53};

// Verified on Steam 26566308 against indexed draws sampling both screen foliage atlas textures.
constexpr uint8_t DRY_VS_HASH[] = {0x15, 0x90, 0x96, 0xb4, 0x48, 0x61, 0x82, 0xd4,
                                   0x3e, 0xd1, 0x8e, 0x37, 0x57, 0xb8, 0xd9, 0x0d};
constexpr uint8_t DRY_PS_HASH[] = {0x7a, 0xe5, 0xf9, 0x13, 0x02, 0x32, 0x90, 0x72,
                                   0xf5, 0x3b, 0xa4, 0xb1, 0xe1, 0xad, 0x7c, 0x0f};

UINT number(const uint8_t *p)
{
    UINT n;
    memcpy(&n, p, sizeof n);
    return n;
}

bool matches(D3D12_SHADER_BYTECODE code, const uint8_t (&hash)[16])
{
    const auto *p = static_cast<const uint8_t *>(code.pShaderBytecode);
    const auto size = code.BytecodeLength;
    if (!p || size < 32 || memcmp(p, "DXBC", 4))
        return false;
    const UINT chunks = number(p + 28);
    if (chunks > (size - 32) / 4)
        return false;
    for (UINT i = 0; i < chunks; ++i) {
        const UINT offset = number(p + 32 + size_t(i) * 4);
        if (size >= 28 && offset <= size - 28 && !memcmp(p + offset, "HASH", 4) && number(p + offset + 4) == 20 &&
            !memcmp(p + offset + 12, hash, 16))
            return true;
    }
    return false;
}

MatchedPipelines *lens(const D3D12_GRAPHICS_PIPELINE_STATE_DESC &desc)
{
    if (desc.NumRenderTargets != 1 || desc.RTVFormats[0] != DXGI_FORMAT_R11G11B10_FLOAT ||
        desc.PrimitiveTopologyType != D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE || !desc.pRootSignature || desc.HS.BytecodeLength ||
        desc.DS.BytecodeLength || desc.GS.BytecodeLength || desc.StreamOutput.NumEntries)
        return nullptr;
    if (matches(desc.VS, VS_HASH) && matches(desc.PS, PS_HASH))
        return &matched_water;
    if (matches(desc.VS, DRY_VS_HASH) && matches(desc.PS, DRY_PS_HASH))
        return &matched_dry;
    return nullptr;
}

void remember(IUnknown *obj, MatchedPipelines &matched)
{
    ID3D12PipelineState *pso = nullptr;
    if (FAILED(obj->QueryInterface(IID_PPV_ARGS(&pso))))
        return;
    std::lock_guard lock(matched_lock);
    for (auto &entry : matched) {
        if (entry.load(std::memory_order_relaxed) == pso)
            break;
        if (!entry.load(std::memory_order_relaxed)) {
            entry.store(pso, std::memory_order_release);
            return;
        }
    }
    pso->Release();
}

template <class T> struct alignas(void *) Part {
    D3D12_PIPELINE_STATE_SUBOBJECT_TYPE type;
    T value;
};

template <class T> bool read(const uint8_t *&bytes, size_t &size, T &value)
{
    if (size < sizeof(Part<T>))
        return false;
    memcpy(&value, bytes + offsetof(Part<T>, value), sizeof value);
    bytes += sizeof(Part<T>);
    size -= sizeof(Part<T>);
    return true;
}

template <class T> bool skip(const uint8_t *&bytes, size_t &size)
{
    T value{};
    return read(bytes, size, value);
}

MatchedPipelines *lens(const D3D12_PIPELINE_STATE_STREAM_DESC &stream)
{
    const auto *bytes = static_cast<const uint8_t *>(stream.pPipelineStateSubobjectStream);
    auto size = stream.SizeInBytes;
    D3D12_GRAPHICS_PIPELINE_STATE_DESC desc{};
    while (bytes && size >= sizeof(D3D12_PIPELINE_STATE_SUBOBJECT_TYPE)) {
        D3D12_PIPELINE_STATE_SUBOBJECT_TYPE type;
        memcpy(&type, bytes, sizeof type);
        bool ok;
        switch (type) {
        case D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_ROOT_SIGNATURE:
            ok = read(bytes, size, desc.pRootSignature);
            break;
        case D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_VS:
            ok = read(bytes, size, desc.VS);
            break;
        case D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_PS:
            ok = read(bytes, size, desc.PS);
            break;
        case D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_DS:
            ok = read(bytes, size, desc.DS);
            break;
        case D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_HS:
            ok = read(bytes, size, desc.HS);
            break;
        case D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_GS:
            ok = read(bytes, size, desc.GS);
            break;
        case D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_STREAM_OUTPUT:
            ok = read(bytes, size, desc.StreamOutput);
            break;
        case D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_PRIMITIVE_TOPOLOGY:
            ok = read(bytes, size, desc.PrimitiveTopologyType);
            break;
        case D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_RENDER_TARGET_FORMATS: {
            D3D12_RT_FORMAT_ARRAY r{};
            ok = read(bytes, size, r);
            desc.NumRenderTargets = r.NumRenderTargets;
            desc.RTVFormats[0] = r.RTFormats[0];
            break;
        }
        case D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_BLEND:
            ok = skip<D3D12_BLEND_DESC>(bytes, size);
            break;
        case D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_SAMPLE_MASK:
            ok = skip<UINT>(bytes, size);
            break;
        case D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_RASTERIZER:
            ok = skip<D3D12_RASTERIZER_DESC>(bytes, size);
            break;
        case D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_DEPTH_STENCIL:
            ok = skip<D3D12_DEPTH_STENCIL_DESC>(bytes, size);
            break;
        case D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_DEPTH_STENCIL1:
            ok = skip<D3D12_DEPTH_STENCIL_DESC1>(bytes, size);
            break;
        case D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_INPUT_LAYOUT:
            ok = skip<D3D12_INPUT_LAYOUT_DESC>(bytes, size);
            break;
        case D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_IB_STRIP_CUT_VALUE:
            ok = skip<D3D12_INDEX_BUFFER_STRIP_CUT_VALUE>(bytes, size);
            break;
        case D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_DEPTH_STENCIL_FORMAT:
            ok = skip<DXGI_FORMAT>(bytes, size);
            break;
        case D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_SAMPLE_DESC:
            ok = skip<DXGI_SAMPLE_DESC>(bytes, size);
            break;
        case D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_NODE_MASK:
            ok = skip<UINT>(bytes, size);
            break;
        case D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_CACHED_PSO:
            ok = skip<D3D12_CACHED_PIPELINE_STATE>(bytes, size);
            break;
        case D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_FLAGS:
            ok = skip<D3D12_PIPELINE_STATE_FLAGS>(bytes, size);
            break;
        case D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_VIEW_INSTANCING: {
            D3D12_VIEW_INSTANCING_DESC v{};
            ok = read(bytes, size, v) && !v.ViewInstanceCount;
            break;
        }
        default:
            return nullptr;
        }
        if (!ok)
            return nullptr;
    }
    return size ? nullptr : lens(desc);
}

HRESULT STDMETHODCALLTYPE graphics_hook(ID3D12Device *device, const D3D12_GRAPHICS_PIPELINE_STATE_DESC *desc, REFIID iid,
                                        void **out)
{
    auto hr = create_graphics.call<HRESULT>(device, desc, iid, out);
    if (SUCCEEDED(hr) && desc && out && *out)
        if (auto *matched = lens(*desc))
            remember(static_cast<IUnknown *>(*out), *matched);
    return hr;
}

HRESULT STDMETHODCALLTYPE stream_hook(ID3D12Device2 *device, const D3D12_PIPELINE_STATE_STREAM_DESC *desc, REFIID iid, void **out)
{
    auto hr = create_stream.call<HRESULT>(device, desc, iid, out);
    if (SUCCEEDED(hr) && desc && out && *out)
        if (auto *matched = lens(*desc))
            remember(static_cast<IUnknown *>(*out), *matched);
    return hr;
}

bool matched_pipeline(const MatchedPipelines &matched, ID3D12PipelineState *pso)
{
    return pso && std::any_of(matched.begin(), matched.end(),
                              [pso](const auto &entry) { return entry.load(std::memory_order_acquire) == pso; });
}

void STDMETHODCALLTYPE draw_hook(ID3D12GraphicsCommandList *list, UINT count, UINT instances, UINT first, INT base, UINT start)
{
    if (instances == 1 && count && count % 6 == 0 &&
        (matched_water[0].load(std::memory_order_acquire) || matched_dry[0].load(std::memory_order_acquire))) {
        auto *pso = bound_pipeline(list);
        if (matched_pipeline(matched_water, pso) && list->GetType() == D3D12_COMMAND_LIST_TYPE_DIRECT &&
            postfx::suppress_stock_lens(StockEffect::lens_waterdrops)) {
            if (!reported_water.exchange(true, std::memory_order_relaxed))
                swofty::log("[stock-lens] suppressed its first matched indexed draw");
            return;
        }
        if (!first && !base && !start && matched_pipeline(matched_dry, pso) &&
            list->GetType() == D3D12_COMMAND_LIST_TYPE_DIRECT && postfx::suppress_stock_lens(StockEffect::dry_screen_splats)) {
            if (!reported_dry.exchange(true, std::memory_order_relaxed))
                swofty::log("[stock-dry-splats] suppressed its first matched indexed draw");
            return;
        }
    }
    draw.call<void>(list, count, instances, first, base, start);
}

}

bool arm_stock_lens()
{
    if (runtime::running_build() != runtime::build_proof::Build::steam_1_0_145)
        return false;
    std::call_once(arm_once, [] {
        auto *device = probe_device();
        ID3D12Device2 *v2 = nullptr;
        ID3D12CommandAllocator *alloc = nullptr;
        ID3D12GraphicsCommandList *list = nullptr;
        if (device && SUCCEEDED(device->QueryInterface(IID_PPV_ARGS(&v2))) &&
            SUCCEEDED(device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&alloc))) &&
            SUCCEEDED(device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, alloc, nullptr, IID_PPV_ARGS(&list)))) {
            auto slot = [](auto *object, unsigned i) { return (*reinterpret_cast<void ***>(object))[i]; };
            armed =
                arm_list_state() &&
                install(create_graphics, slot(device, 10), reinterpret_cast<void *>(&graphics_hook), "stock lens graphics PSO") &&
                install(create_stream, slot(v2, 47), reinterpret_cast<void *>(&stream_hook), "stock lens stream PSO") &&
                install(draw, slot(list, 13), reinterpret_cast<void *>(&draw_hook), "stock lens indexed draw");
            list->Close();
        }
        release(list);
        release(alloc);
        release(v2);
        release(device);
    });
    return armed;
}

}
