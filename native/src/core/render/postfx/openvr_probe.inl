// Temporary observer for the exact OpenVR interface used by F1 25. No rendering changes.
namespace openvr_probe {

struct Texture {
    void *handle;
    int type;
    int colour_space;
};

struct TextureBounds {
    float u_min, v_min, u_max, v_max;
};

struct DirectX12Texture {
    ID3D12Resource *resource;
    ID3D12CommandQueue *queue;
    uint32_t node_mask;
};

using GetInterface = void *(*)(const char *, int *);
using Submit = int (*)(void *, int, const Texture *, const TextureBounds *, uint32_t);
using SubmitArray = int (*)(void *, int, const Texture *, uint32_t, const TextureBounds *, uint32_t);

GetInterface get_interface = nullptr;
Submit submit_original = nullptr;
SubmitArray submit_array_original = nullptr;
std::mutex interface_lock;
std::atomic<uint64_t> submits{0};
std::atomic<ID3D12Resource *> eye_resources[2]{};
bool enabled = false;

bool cockpit()
{
    const auto view = frontend::view::current();
    return view.valid && view.kind == frontend::view::COCKPIT;
}

uint64_t describe(int eye, const Texture *texture, int array_index, const TextureBounds *bounds, uint32_t flags)
{
    const uint64_t n = ++submits;
    if (!texture || texture->type != 4 || !texture->handle) {
        if (n <= 12 || cockpit())
            swofty::log("[vr-submit] n=%llu eye=%d type=%d flags=%x", static_cast<unsigned long long>(n), eye,
                        texture ? texture->type : -1, flags);
        return n;
    }
    const auto &image = *static_cast<const DirectX12Texture *>(texture->handle);
    if (!image.resource || !image.queue || eye < 0 || eye > 1)
        return n;
    eye_resources[eye].store(image.resource, std::memory_order_relaxed);
    if (n <= 12 || cockpit()) {
        const auto desc = image.resource->GetDesc();
        const TextureBounds area = bounds ? *bounds : TextureBounds{0, 0, 1, 1};
        swofty::log("[vr-submit] n=%llu eye=%d res=%p queue=%p queue_type=%d node=%x extent=%llux%u "
                    "format=%d array=%u index=%d mips=%u samples=%u resource_flags=%x colour=%d "
                    "bounds=%.5f,%.5f,%.5f,%.5f flags=%x",
                    static_cast<unsigned long long>(n), eye, static_cast<void *>(image.resource),
                    static_cast<void *>(image.queue), int(image.queue->GetDesc().Type), image.node_mask,
                    static_cast<unsigned long long>(desc.Width), desc.Height, int(desc.Format), desc.DepthOrArraySize,
                    array_index, desc.MipLevels, desc.SampleDesc.Count, unsigned(desc.Flags), texture->colour_space, area.u_min,
                    area.v_min, area.u_max, area.v_max, flags);
    }
    return n;
}

int submit(void *self, int eye, const Texture *texture, const TextureBounds *bounds, uint32_t flags)
{
    const auto n = describe(eye, texture, -1, bounds, flags);
    const int result = submit_original(self, eye, texture, bounds, flags);
    if (result || n <= 12 || cockpit())
        swofty::log("[vr-submit] n=%llu result=%d", static_cast<unsigned long long>(n), result);
    return result;
}

int submit_array(void *self, int eye, const Texture *texture, uint32_t index, const TextureBounds *bounds, uint32_t flags)
{
    const auto n = describe(eye, texture, int(index), bounds, flags);
    const int result = submit_array_original(self, eye, texture, index, bounds, flags);
    if (result || n <= 12 || cockpit())
        swofty::log("[vr-submit] n=%llu result=%d", static_cast<unsigned long long>(n), result);
    return result;
}

void *get_interface_hook(const char *version, int *error)
{
    void *result = get_interface(version, error);
    if (!result || !version || std::strcmp(version, "IVRCompositor_028") != 0)
        return result;
    std::lock_guard<std::mutex> guard(interface_lock);
    auto *table = *static_cast<ULONG_PTR **>(result);
    // IVRCompositor_028: five methods through GetLastPoseForTrackedDeviceIndex,
    // followed by Submit and SubmitWithArrayIndex. The latter moved in _029.
    if (!submit_original) {
        submit_original = reinterpret_cast<Submit>(table[5]);
        submit_array_original = reinterpret_cast<SubmitArray>(table[6]);
        const bool ordinary = runtime::write_slot(table + 5, reinterpret_cast<void *>(submit));
        const bool array = runtime::write_slot(table + 6, reinterpret_cast<void *>(submit_array));
        swofty::log("[vr-submit] %s ordinary=%d array=%d", version, ordinary, array);
    }
    return result;
}

void observe_barriers(ID3D12GraphicsCommandList *list, UINT n, const D3D12_RESOURCE_BARRIER *barriers)
{
    if (!enabled || !submits.load(std::memory_order_relaxed) || !cockpit())
        return;
    for (UINT i = 0; i < n; ++i) {
        const auto &b = barriers[i];
        if (b.Type != D3D12_RESOURCE_BARRIER_TYPE_TRANSITION || !b.Transition.pResource)
            continue;
        if (b.Transition.pResource == eye_resources[0].load(std::memory_order_relaxed) ||
            b.Transition.pResource == eye_resources[1].load(std::memory_order_relaxed))
            swofty::log("[vr-barrier] n=%llu list=%p res=%p sub=%u before=%x after=%x flags=%x",
                        static_cast<unsigned long long>(submits.load(std::memory_order_relaxed)), static_cast<void *>(list),
                        static_cast<void *>(b.Transition.pResource), b.Transition.Subresource, unsigned(b.Transition.StateBefore),
                        unsigned(b.Transition.StateAfter), unsigned(b.Flags));
    }
}

void observe_present(IDXGISwapChain3 *chain)
{
    if (!enabled || !submits.load(std::memory_order_relaxed) || !cockpit())
        return;
    ID3D12Resource *back = nullptr;
    if (SUCCEEDED(chain->GetBuffer(chain->GetCurrentBackBufferIndex(), IID_PPV_ARGS(&back))) && back) {
        swofty::log("[vr-mirror] n=%llu chain=%p back=%p",
                    static_cast<unsigned long long>(submits.load(std::memory_order_relaxed)), static_cast<void *>(chain),
                    static_cast<void *>(back));
        back->Release();
    }
}

void setup()
{
    char value[8]{};
    enabled = GetEnvironmentVariableA("SWOFTY_VR_SUBMIT_TRACE", value, sizeof value) && value[0] == '1';
    if (!enabled)
        return;
    HMODULE module = GetModuleHandleW(L"openvr_api.dll");
    if (!module)
        return;
    auto target = reinterpret_cast<GetInterface>(GetProcAddress(module, "VR_GetGenericInterface"));
    if (!target)
        return;
    get_interface = target;
    runtime::each_import(module, "openvr_api.dll", [&](const runtime::ImportSlot &slot) {
        if (slot.fn == reinterpret_cast<void *>(target) && *slot.slot == reinterpret_cast<ULONG_PTR>(target))
            swofty::log("[vr-submit] import hook=%d",
                        runtime::write_slot(slot.slot, reinterpret_cast<void *>(get_interface_hook)));
    });
}

}
