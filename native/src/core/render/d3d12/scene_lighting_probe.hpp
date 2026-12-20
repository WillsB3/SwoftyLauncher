#pragma once
#include "core/render/d3d12/scene_lighting_presence.hpp"

#include <windows.h>
#include <d3d12.h>
#include <array>
#include <memory>

namespace render::d3d12 {
struct ListState;
}
namespace render::d3d12::scene_lighting {

// The valid bits are written at submission. Game resources stay alive in the
// pending object until the postfx slot's fence completes.
struct Upload {
    uint32_t valid = 0;
    uint32_t reserved[3]{};
    float world_to_grid[16]{};
    float grid_bounds[4]{};
    float inverse_view[16]{};
    float camera_position[4]{};
    uint32_t light_counts[4]{};
    uint32_t probe_counts[4]{};
    float sky_cascade[52]{};
};
static_assert(sizeof(Upload) == 416);
inline constexpr unsigned resource_count =
    8; // volume, exposure, sky, point, spot, diffuse cube array, probe records, near sky shadow
struct Pending;
using PendingPtr = std::shared_ptr<Pending>;

bool enabled();
void setup();
void heap_destroy(SIZE_T begin, UINT stride, UINT count);
void cbv(SIZE_T at, const D3D12_CONSTANT_BUFFER_VIEW_DESC *desc, Presence *presence);
void srv(SIZE_T at, ID3D12Resource *resource, const D3D12_SHADER_RESOURCE_VIEW_DESC *desc, Presence *presence);
void clear_descriptor(SIZE_T at, Presence *presence);
void copy(SIZE_T dst, SIZE_T src, UINT count, UINT stride, Presence *destination, const Presence *source);
void root(ID3D12RootSignature *signature, const void *blob, SIZE_T size);
void mapped(ID3D12Resource *resource, const void *bytes);
void unmapped(ID3D12Resource *resource);
void draw(ID3D12GraphicsCommandList *list, const ListState *state);
void reset(ID3D12GraphicsCommandList *list);
bool has_events(UINT count, ID3D12CommandList *const *lists);
void submit(ID3D12CommandQueue *queue, UINT count, ID3D12CommandList *const *lists);
PendingPtr read(ID3D12GraphicsCommandList *list, ID3D12Device *device, Upload *upload, D3D12_CPU_DESCRIPTOR_HANDLE first,
                UINT stride, uint64_t frame_key);
void abandon(PendingPtr &pending);
}
