#pragma once
#include <windows.h>

#include <d3d12.h>
#include <dxgi1_6.h>

#include "core/diagnostics/crash/dred_logic.hpp"
#include "core/render/exec_plan.hpp"

#include <string>
#include <vector>

// The core's one set of D3D12 / DXGI hooks. Features subscribe instead of hooking the same entry points
// themselves. Subscribe before arming; callbacks run on the game's thread inside the hooked call.
namespace render::d3d12 {

struct Swapchain {
    void *sc = nullptr;
    ID3D12CommandQueue *queue = nullptr;
    std::string how, by, fg;
    bool streamline = false;
    // Its queue was learned from ExecuteCommandLists after the device hooks armed on demand for it.
    bool armed_late = false;
    UINT color_space = 0;
    bool color_space_set = false;
};

using PresentFn = void (*)(IDXGISwapChain3 *sc, const Swapchain *known, void *caller);
using PresentedFn = void (*)(IDXGISwapChain3 *sc, HRESULT hr);
using ResizeFn = void (*)(IDXGISwapChain3 *sc);
using ExecPlan = BasicExecPlan<ID3D12CommandQueue>;
// Appends the steps it wants run around the game's lists of one ExecuteCommandLists call to the plan.
using ExecFn = void (*)(ID3D12CommandQueue *q, UINT n, ID3D12CommandList *const *lists, ExecPlan &plan);
using BarrierFn = bool (*)(ID3D12GraphicsCommandList *list, UINT n, const D3D12_RESOURCE_BARRIER *barriers);
// Observers run before a replacing subscriber can consume the original batch.
using BarrierObserverFn = void (*)(ID3D12GraphicsCommandList *list, UINT n, const D3D12_RESOURCE_BARRIER *barriers);
using SetNameFn = void (*)(ID3D12Object *object, LPCWSTR name);
// Runs after the game's copy is recorded. CopyResource supplies mip-zero
// locations; subscribers must validate the resource dimensions themselves.
using TextureCopyFn = void (*)(ID3D12GraphicsCommandList *, const D3D12_TEXTURE_COPY_LOCATION *, UINT, UINT, UINT,
                               const D3D12_TEXTURE_COPY_LOCATION *, const D3D12_BOX *);
using ResetFn = void (*)(ID3D12GraphicsCommandList *list);
using RenderTargetsFn = void (*)(ID3D12GraphicsCommandList *list, UINT n, const D3D12_CPU_DESCRIPTOR_HANDLE *rtvs,
                                 BOOL single_range);
using RtvFn = void (*)(ID3D12Resource *res, D3D12_CPU_DESCRIPTOR_HANDLE at);
// Asked once, the first time a swapchain whose present queue cannot be read reaches Present while
// ExecuteCommandLists is not hooked; true when it armed the device hooks, so the queue is learned from them.
using UnreadQueueFn = bool (*)(IDXGISwapChain3 *sc, void *caller);
// Called at the end of swapchain creation (before CreateSwapChain* returns to the game and before it names its
// back buffers), with no swapchain lock held.
using SwapchainCreatedFn = void (*)(const Swapchain &c);

void on_present(PresentFn fn);
void on_presented(PresentedFn fn);
void on_resize(ResizeFn fn);
void on_exec(ExecFn fn);
void on_barrier(BarrierFn fn);
void on_barrier_observe(BarrierObserverFn fn);
void on_setname(SetNameFn fn);
void on_texture_copy(TextureCopyFn fn);
void on_reset(ResetFn fn);
void on_render_targets(RenderTargetsFn fn);
void on_create_rtv(RtvFn fn);
void on_unread_queue(UnreadQueueFn fn);
void on_swapchain_created(SwapchainCreatedFn fn);
void list_observer_setup();

// Whether a swapchain whose present queue cannot be read waits for a direct queue to execute command lists.
bool learning(void *sc);

bool arm_swapchain();
bool arm_device();
bool arm_srv_clamp();
bool arm_rtas_guard();

// The newest ray tracing builds, for a crash report, led by the build each unfinished command list stopped on;
// empty before the game builds any.
std::string rtas_recent_text(const std::vector<runtime::dred::BuildStop> &stops);

// While one is alive, every probe that reads vtables (arm_device, arm_swapchain, arm_list_state, arm_srv_clamp,
// arm_rtas_guard) shares one throwaway device: creating a D3D12 device takes about half a second on the main
// thread. The runtime holds one around the ready subsystems from the hud (the overlay's present hook) to the rtas
// guard.
struct ProbeScope {
    ProbeScope();
    ~ProbeScope();
    ProbeScope(const ProbeScope &) = delete;
    ProbeScope &operator=(const ProbeScope &) = delete;
};

// Starts block, the ready subsystems the probe scope covers, on a worker and returns true once D3D12CreateDevice
// and the CreateDXGIFactory exports are hooked so that the game's calls to them wait for it
// (render/arm_gate_logic.hpp). Returns false having run nothing, so the caller runs block in the stage as before,
// when SWOFTY_ARM_SYNC=1 is set, an overlay that patches D3D12 entry points is in the process or running, early is
// false (the core did not load at the early stage, or the window stage has come), the stage holds the loader lock,
// or an export did not hook; logged once.
bool arm_on_worker(void (*block)(), bool early);

// Called from the ExitProcess hook: while the arm still runs on its worker, waits for it (at most the gate's cap)
// through the factory hooks it takes out after the gate opens, so the process does not end with the worker inside
// D3D12 device creation or a hook removal and its locks held.
void wait_arm_before_exit();

// The caller of the creation export this thread is inside, when the arm's gate hook is in front of the hook asking;
// ret otherwise. A hook on D3D12CreateDevice that tells the core's calls from the game's by return address asks this.
void *creation_caller(void *ret);

void exec_original(ID3D12CommandQueue *q, UINT n, ID3D12CommandList *const *lists);
void barrier_original(ID3D12GraphicsCommandList *list, UINT n, const D3D12_RESOURCE_BARRIER *barriers);

// What the core's compute work in a game's command list changes: the pipeline, the descriptor heaps
// and the compute root signature with its arguments, and the graphics descriptor tables, which are
// set again after the heaps come back. Once arm_list_state has run, every list's are
// followed from its Reset; a feature saves them before recording into the game's list and puts them
// back afterwards, so the game's next draw or dispatch finds its own bindings.
struct RootArg {
    uint8_t kind = 0;
    UINT count = 0;
    UINT64 value = 0;
    uint32_t c[64] = {};
};

struct DepthWriterList;

struct ListState {
    bool known = false;
    ID3D12PipelineState *pso = nullptr;
    ID3D12StateObject *state_object = nullptr;
    UINT heaps = 0;
    ID3D12DescriptorHeap *heap[2] = {};
    ID3D12RootSignature *compute_root = nullptr;
    UINT args = 0;
    RootArg arg[64];
    ID3D12RootSignature *graphics_root = nullptr;
    UINT tables = 0;
    UINT64 table[64] = {};
    uint64_t live_graphics_tables = 0;
    DepthWriterList *depth_writer = nullptr;
};

// The game records a command list on one thread at a time. These are used only
// on that recording thread, before the list's state can change.
const ListState *recorded_depth_bindings(ID3D12GraphicsCommandList *list);
const ListState *recorded_graphics_bindings(ID3D12GraphicsCommandList *list);
void note_depth_target(ID3D12GraphicsCommandList *list, DepthWriterList *writer);
bool arm_list_state();
ID3D12PipelineState *bound_pipeline(ID3D12GraphicsCommandList *list);
bool list_state(ID3D12GraphicsCommandList *list, ListState &out);
void restore_list_state(ID3D12GraphicsCommandList *list, const ListState &s);

std::string module_of(const void *addr, HMODULE *mod = nullptr);

}
