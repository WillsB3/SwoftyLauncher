// Synthetic memory layouts exercise the diagnostic reader independently of F1.
#include <windows.h>
#include <d3d12.h>
#include <array>
#include <cassert>
#include <cstdint>
#include <cstring>
#include <cstdio>

#include "core/render/d3d12/scene_lighting_context.hpp"

namespace swofty_core::hooks::guard {
bool copy_memory(void *out, const void *from, size_t size)
{
    SIZE_T got = 0;
    return ReadProcessMemory(GetCurrentProcess(), from, out, size, &got) && got == size;
}
}
namespace engine_origin = render::d3d12::scene_lighting::engine_context;

template <size_t N, class T> void store(std::array<unsigned char, N> &buffer, size_t offset, T value)
{
    assert(offset + sizeof value <= buffer.size());
    std::memcpy(buffer.data() + offset, &value, sizeof value);
}

template <size_t N> uintptr_t addr(std::array<unsigned char, N> &buffer) { return reinterpret_cast<uintptr_t>(buffer.data()); }

int main()
{
    std::array<unsigned char, 0x1800> context{};
    std::array<unsigned char, 0x300> buffer{}, view{}, object{}, storage{};
    std::array<unsigned char, 0x180> device{}, wrapper{};
    const DWORD slot = TlsAlloc();
    assert(slot != TLS_OUT_OF_INDEXES);
    const uintptr_t device_address = addr(device);
    const engine_origin::Bindings bindings{reinterpret_cast<uintptr_t>(&slot), reinterpret_cast<uintptr_t>(&device_address)};
    auto *list = reinterpret_cast<ID3D12GraphicsCommandList *>(uintptr_t(0x1000));
    store(context, 0x58, static_cast<unsigned char>(1));
    store(context, 0x60, addr(wrapper));
    store(context, 0x16f0, 2u);
    store(wrapper, 0x78, reinterpret_cast<uintptr_t>(list));
    store(device, 0x148, 0u);
    assert(TlsSetValue(slot, reinterpret_cast<void *>(addr(context) + 0x1700)));
    engine_origin::Context live{};
    assert(engine_origin::current(bindings, list, live));
    assert(live.address == addr(context) && live.index == 2 && live.gpu == 0);
    assert(!engine_origin::current({}, list, live));
    assert(!engine_origin::current(bindings, nullptr, live));
    assert(TlsSetValue(slot, nullptr));
    assert(!engine_origin::current(bindings, list, live));
    assert(TlsFree(slot));
    constexpr uintptr_t gpu_address = 0x12345000;
    constexpr uintptr_t native_resource = 0x87654000;
    const engine_origin::Context ctx{addr(context), 0, 2};
    store(context, 0x150 + 4 * 8, addr(buffer));
    store(buffer, 0x28, 256u);
    store(buffer, 0x30, 23u);
    store(buffer, 0x90, uintptr_t(1));
    store(buffer, 0xe0, gpu_address);
    uintptr_t address = 0;
    unsigned bytes = 0;
    assert(engine_origin::constant(ctx, 4, address, bytes) && address == gpu_address && bytes == 5888);
    store(buffer, 0x90, uintptr_t(0));
    store(buffer, 0xd0, addr(storage));
    store(storage, 2 * 0x30, gpu_address);
    assert(engine_origin::constant(ctx, 4, address, bytes) && address == gpu_address && bytes == 5888);
    assert(!engine_origin::constant(ctx, 9, address, bytes));

    D3D12_SHADER_RESOURCE_VIEW_DESC expected{};
    expected.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
    expected.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE3D;
    expected.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    expected.Texture3D.MipLevels = 1;
    store(context, 0x1c0 + 48 * 8, addr(view));
    store(view, 0x44, 4u);
    store(view, 0x48, addr(object));
    store(view, 0x60, expected);
    store(view, 0xc0, uintptr_t(1));
    store(object, 0x1c0, native_resource);
    D3D12_SHADER_RESOURCE_VIEW_DESC observed{};
    assert(engine_origin::resource(ctx, 48, address, observed) && address == native_resource);
    assert(std::memcmp(&expected, &observed, sizeof expected) == 0);
    store(view, 0xc0, uintptr_t(0));
    store(object, 0x200, addr(storage));
    store(storage, 2 * 0x30 + 0x18, native_resource);
    assert(engine_origin::resource(ctx, 48, address, observed) && address == native_resource);
    assert(!engine_origin::resource(ctx, 39, address, observed));
    std::puts("Native lighting context static and dynamic resource reads passed");
}
