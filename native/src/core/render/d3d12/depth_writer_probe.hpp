#pragma once

#include <windows.h>
#include <d3d12.h>
#include <array>
#include <cstdint>
#include <memory>

namespace render::d3d12 {

// Opt-in observer that associates a sampled depth texture with the graphics
// bindings used by the submitted draws that wrote it.
using DepthResourceFilter = bool (*)(ID3D12Resource *);
// Reports the engine draw after it has been recorded. The consumer verifies its outputs.
struct SceneDrawProbe {
    uintptr_t return_site = 0;
    bool (*candidate)(ID3D12GraphicsCommandList *) = nullptr;
    void (*recorded)(ID3D12GraphicsCommandList *) = nullptr;
    void (*invalidate_rtvs)(SIZE_T, UINT, UINT) = nullptr;
};

bool arm_graphics_draw_probes(DepthResourceFilter depth, SceneDrawProbe scene);
void depth_writer_target(ID3D12GraphicsCommandList *list, const D3D12_CPU_DESCRIPTOR_HANDLE *dsv);
void depth_writer_invalidate_copy(ID3D12Resource *copy);
void depth_writer_copy(ID3D12GraphicsCommandList *list, ID3D12Resource *source, ID3D12Resource *copy);
void depth_writer_texture_write(ID3D12GraphicsCommandList *list, ID3D12Resource *target);
bool depth_writer_has_events(UINT count, ID3D12CommandList *const *lists);
void depth_writer_submit(ID3D12CommandQueue *queue, UINT count, ID3D12CommandList *const *lists);
// The pass upload is filled in submission order, before the list is sent to the GPU.
struct DepthProjectionUpload {
    uint32_t valid = 0;
    std::array<float, 4> coefficients{};
};
struct PendingDepthProjection;
using PendingDepthProjectionPtr = std::shared_ptr<PendingDepthProjection>;
bool depth_writer_active();
PendingDepthProjectionPtr depth_writer_read(ID3D12GraphicsCommandList *list, ID3D12Resource *depth, bool copied,
                                            DepthProjectionUpload *upload);
void depth_writer_abandon(PendingDepthProjectionPtr &pending);
void depth_writer_trace_next(unsigned limit);
void depth_writer_reset(ID3D12GraphicsCommandList *list);

}
