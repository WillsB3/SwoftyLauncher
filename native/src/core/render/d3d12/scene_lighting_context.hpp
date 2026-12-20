#pragma once

#include "core/hooks/guard.hpp"
#include <windows.h>
#include <d3d12.h>
#include <cstdint>
#include <cstring>

namespace render::d3d12::scene_lighting::engine_context {

// The engine publishes context+0x1700 in a TLS slot while recording.
// The caller supplies resolved globals and restricts this layout to the verified build.
struct Bindings {
    uintptr_t tls_index = 0;
    uintptr_t renderer = 0;
    explicit operator bool() const { return tls_index && renderer; }
};

template <class T> bool load(uintptr_t address, T &out)
{
    return address && swofty_core::hooks::guard::copy_memory(&out, reinterpret_cast<const void *>(address), sizeof out);
}

struct Context {
    uintptr_t address = 0;
    unsigned gpu = 0, index = 0;
};

inline bool current(const Bindings &bindings, ID3D12GraphicsCommandList *list, Context &result)
{
    DWORD slot = TLS_OUT_OF_INDEXES;
    if (!bindings || !load(bindings.tls_index, slot) || slot == TLS_OUT_OF_INDEXES)
        return false;
    const DWORD error = GetLastError();
    const auto value = reinterpret_cast<uintptr_t>(TlsGetValue(slot));
    SetLastError(error);
    if (value < 0x1700)
        return false;
    result.address = value - 0x1700;
    unsigned char recording = 0;
    uintptr_t wrapper = 0, native_list = 0, device = 0;
    return load(result.address + 0x58, recording) && recording == 1 && load(result.address + 0x60, wrapper) && wrapper &&
           load(wrapper + 0x78, native_list) && native_list == reinterpret_cast<uintptr_t>(list) &&
           load(result.address + 0x16f0, result.index) && result.index < 64 && load(bindings.renderer, device) && device &&
           load(device + 0x148, result.gpu) && result.gpu < 2;
}

inline bool constant(const Context &ctx, unsigned reg, uintptr_t &address, unsigned &bytes)
{
    uintptr_t buffer = 0, type = 0;
    unsigned count = 0, stride = 0;
    if (!load(ctx.address + 0x150 + reg * 8, buffer) || !buffer || !load(buffer + 0x20, type) || type == 4 ||
        !load(buffer + 0x30, count) || !load(buffer + 0x28, stride))
        return false;
    const uint64_t length = uint64_t(count) * stride;
    if (!length || length > 65536)
        return false;
    bytes = unsigned((length + 255) & ~uint64_t(255));
    unsigned char shared = 0;
    uintptr_t direct = 0;
    if (!load(buffer + 0x140, shared) || !load(buffer + 0x90 + ctx.gpu * 0x20, direct))
        return false;
    if (shared || direct)
        return load(buffer + 0xe0 + ctx.gpu * 8, address) && address;
    uintptr_t storage = 0;
    return load(buffer + 0xd0, storage) && storage && load(storage + ctx.index * 0x30 + ctx.gpu * 8, address) && address;
}

inline bool resource(const Context &ctx, unsigned reg, uintptr_t &native, D3D12_SHADER_RESOURCE_VIEW_DESC &desc)
{
    uintptr_t view = 0, object = 0, handle = 0;
    unsigned kind = 0;
    if (!load(ctx.address + 0x1c0 + reg * 8, view) || !view || !load(view + 0x44, kind) || kind < 1 || kind > 9 ||
        !load(view + 0x48, object) || !object || !load(view + 0xc0 + ctx.gpu * 0x50, handle) ||
        !load(view + 0x60 + ctx.gpu * 0x28, desc))
        return false;
    const bool buffer = kind <= 2;
    if (handle) {
        unsigned char shared = 0;
        if (buffer && load(object + 0x140, shared) && shared) {
            uintptr_t allocation = 0;
            return load(object + 0x128, allocation) && allocation && load(allocation + 0xc8, native) && native;
        }
        return load(object + (buffer ? 0x90 : 0x1c0) + ctx.gpu * 0x20, native) && native;
    }
    uintptr_t storage = 0;
    return load(object + (buffer ? 0xd0 : 0x200), storage) && storage &&
           load(storage + ctx.index * 0x30 + 0x18 + ctx.gpu * 8, native) && native;
}

}
