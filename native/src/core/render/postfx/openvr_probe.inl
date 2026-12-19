// Temporary observer and opt-in eye PostFX experiment for the OpenVR interface used by F1 25.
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
std::atomic<Submit> submit_original{nullptr};
std::atomic<SubmitArray> submit_array_original{nullptr};
std::mutex interface_lock;
std::atomic<uint64_t> submits{0};
std::atomic<ID3D12Resource *> eye_resources[2]{};
std::atomic<ID3D12CommandQueue *> eye_queues[2]{};
std::atomic<ULONGLONG> interface_checked{0};
bool enabled = false;
bool eye_effect = false;
bool mirror_fix = false;
std::unique_ptr<Pipeline> eye_pipeline;
ID3D12CommandQueue *eye_queue = nullptr;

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
    eye_queues[eye].store(image.queue, std::memory_order_relaxed);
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

bool eye_pass(const RenderPass &pass, const ShaderConfig &config)
{
    if (pass.addon_id != "wills.helmet-overlay" || pass.inst >= 0 || pass.output >= 0 || pass.depth_projection ||
        (pass.name != "helmet-surround" && pass.name != "visor-dirt"))
        return false;
    for (const int input : pass.inputs)
        if (input != IN_NONE &&
            (input < 0 || size_t(input) >= config.textures.size() || config.textures[size_t(input)].file.empty()))
            return false;
    return true;
}

bool prepare_eye_pipeline()
{
    eye_pipeline = std::make_unique<Pipeline>();
    auto &config = eye_pipeline->config;
    if (!config.load_passes())
        return false;
    std::vector<RenderPass> passes;
    std::vector<PassTexture> textures;
    std::vector<int> remap(config.textures.size(), -1);
    for (auto &pass : config.passes) {
        if (!eye_pass(pass, config))
            continue;
        for (int &input : pass.inputs) {
            if (input == IN_NONE)
                continue;
            int &index = remap[size_t(input)];
            if (index < 0) {
                index = int(textures.size());
                textures.push_back(config.textures[size_t(input)]);
            }
            input = index;
        }
        swofty::log("[vr-eye-postfx] prepared pass=%s", pass.name.c_str());
        passes.push_back(std::move(pass));
    }
    config.passes = std::move(passes);
    config.textures = std::move(textures);
    config.legacy_passes = config.passes.size();
    config.legacy_textures = config.textures.size();
    config.uses_previous = config.legacy_previous = false;
    config.toggles.clear(); // The primary pipeline owns the toggle and live setting state.
    return !config.passes.empty();
}

bool eligible_eye(int eye, const Texture *texture, int index, const TextureBounds *bounds, uint32_t flags)
{
    if (!texture || texture->type != 4 || !texture->handle || texture->colour_space == 2 || eye < 0 || eye > 1 || (flags & 1) ||
        index > 0 || (bounds && (bounds->u_min != 0 || bounds->v_min != 0 || bounds->u_max != 1 || bounds->v_max != 1)))
        return false;
    const auto &image = *static_cast<const DirectX12Texture *>(texture->handle);
    auto *other = eye_resources[1 - eye].load(std::memory_order_relaxed);
    if (!image.resource || !image.queue || !other || other == image.resource ||
        image.queue != eye_queues[1 - eye].load(std::memory_order_relaxed) ||
        image.queue->GetDesc().Type != D3D12_COMMAND_LIST_TYPE_DIRECT)
        return false;
    const auto d = image.resource->GetDesc();
    return d.Dimension == D3D12_RESOURCE_DIMENSION_TEXTURE2D && d.DepthOrArraySize == 1 && d.MipLevels == 1 &&
           d.SampleDesc.Count == 1 && d.SampleDesc.Quality == 0 && view_format(d.Format) == DXGI_FORMAT_R8G8B8A8_UNORM;
}

void draw_eye(uint64_t n, int eye, const Texture *texture, int index, const TextureBounds *bounds, uint32_t flags)
{
    if (!eye_effect || !cockpit() || !eligible_eye(eye, texture, index, bounds, flags))
        return;
    // The eye recorder owns separate GPU working textures and fences. It reads the primary pipeline's
    // eligibility, live options and native data. Depth-dependent passes need a per-eye depth association.
    std::lock_guard<std::recursive_mutex> hold(pipeline.lock);
    if (pipeline.config.shaders_off || pipeline.broken || pipeline.killed_now())
        return;
    if (!eye_pipeline && !prepare_eye_pipeline()) {
        eye_pipeline->broken = true;
        swofty::log("[vr-eye-postfx] could not prepare eye passes");
    }
    if (eye_pipeline->broken)
        return;
    const auto &image = *static_cast<const DirectX12Texture *>(texture->handle);
    if (eye_queue && eye_queue != image.queue)
        return;
    eye_queue = image.queue;
    unsigned data_bytes = 0;
    {
        // The addon's data producer can write independently of the main pipeline lock.
        std::lock_guard<std::mutex> data(pipeline.recorder.data_lock);
        for (auto &pass : eye_pipeline->config.passes) {
            auto p = std::find_if(pipeline.config.passes.begin(), pipeline.config.passes.end(),
                                  [&](const RenderPass &p) { return p.addon_id == pass.addon_id && p.name == pass.name; });
            pass.on =
                p != pipeline.config.passes.end() && p->on && !p->off && !p->ruled_off && !pipeline.config.addon_off(p->addon_id);
            if (p != pipeline.config.passes.end())
                std::copy_n(p->options, SLOTS, pass.options);
            const auto key = DataStore::key(pass.addon_id, pass.name);
            const auto *bytes = pipeline.recorder.pass_data.find(key);
            eye_pipeline->recorder.pass_data.set(key, bytes ? bytes->data() : nullptr, bytes ? bytes->size() : 0);
            if (bytes)
                data_bytes += unsigned(bytes->size());
        }
        eye_pipeline->recorder.any_data.store(!eye_pipeline->recorder.pass_data.empty());
    }
    eye_pipeline->frame_count = pipeline.frame_count;
    eye_pipeline->fg_on.store(false);
    eye_pipeline->report.trace = FrameReport::Trace{};
    const bool drawn = eye_pipeline->recorder.run_between(image.queue, image.resource, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
                                                          nullptr, D3D12_RESOURCE_STATE_COMMON, "before OpenVR Submit");
    swofty::log("[vr-eye-postfx] n=%llu eye=%d drawn=%d resource=%p passes=%u data_bytes=%u", static_cast<unsigned long long>(n),
                eye, drawn, static_cast<void *>(image.resource), eye_pipeline->report.trace.ran, data_bytes);
}

void note_mirror_submit(int result, const Texture *texture)
{
    if (mirror_fix && !result && texture && texture->type == 4 && texture->handle)
        pipeline.vr_mirror_at.store(GetTickCount64(), std::memory_order_relaxed);
}

int submit(void *self, int eye, const Texture *texture, const TextureBounds *bounds, uint32_t flags)
{
    const auto n = describe(eye, texture, -1, bounds, flags);
    draw_eye(n, eye, texture, -1, bounds, flags);
    const int result = submit_original.load()(self, eye, texture, bounds, flags);
    note_mirror_submit(result, texture);
    if (result || n <= 12 || cockpit())
        swofty::log("[vr-submit] n=%llu result=%d", static_cast<unsigned long long>(n), result);
    return result;
}

int submit_array(void *self, int eye, const Texture *texture, uint32_t index, const TextureBounds *bounds, uint32_t flags)
{
    const auto n = describe(eye, texture, int(index), bounds, flags);
    draw_eye(n, eye, texture, int(index), bounds, flags);
    const int result = submit_array_original.load()(self, eye, texture, index, bounds, flags);
    note_mirror_submit(result, texture);
    if (result || n <= 12 || cockpit())
        swofty::log("[vr-submit] n=%llu result=%d", static_cast<unsigned long long>(n), result);
    return result;
}

void arm_compositor(void *result)
{
    if (!result)
        return;
    std::lock_guard<std::mutex> guard(interface_lock);
    auto *table = *static_cast<ULONG_PTR **>(result);
    // IVRCompositor_028: five methods through GetLastPoseForTrackedDeviceIndex,
    // followed by Submit and SubmitWithArrayIndex. The latter moved in _029.
    if (!submit_original.load()) {
        submit_original = reinterpret_cast<Submit>(table[5]);
        submit_array_original = reinterpret_cast<SubmitArray>(table[6]);
        const bool ordinary = runtime::write_slot(table + 5, reinterpret_cast<void *>(submit));
        const bool array = runtime::write_slot(table + 6, reinterpret_cast<void *>(submit_array));
        swofty::log("[vr-submit] IVRCompositor_028 ordinary=%d array=%d", ordinary, array);
    }
}

void *get_interface_hook(const char *version, int *error)
{
    void *result = get_interface(version, error);
    if (version && std::strcmp(version, "IVRCompositor_028") == 0)
        arm_compositor(result);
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
        const bool eye = b.Transition.pResource == eye_resources[0].load(std::memory_order_relaxed) ||
                         b.Transition.pResource == eye_resources[1].load(std::memory_order_relaxed);
        const uint8_t watched = pipeline.watched.bits(b.Transition.pResource);
        if (eye)
            swofty::log("[vr-barrier] n=%llu list=%p res=%p sub=%u before=%x after=%x flags=%x",
                        static_cast<unsigned long long>(submits.load(std::memory_order_relaxed)), static_cast<void *>(list),
                        static_cast<void *>(b.Transition.pResource), b.Transition.Subresource, unsigned(b.Transition.StateBefore),
                        unsigned(b.Transition.StateAfter), unsigned(b.Flags));
        if (watched & W_BACK)
            swofty::log("[vr-back-barrier] n=%llu list=%p res=%p before=%x after=%x flags=%x",
                        static_cast<unsigned long long>(submits.load(std::memory_order_relaxed)), static_cast<void *>(list),
                        static_cast<void *>(b.Transition.pResource), unsigned(b.Transition.StateBefore),
                        unsigned(b.Transition.StateAfter), unsigned(b.Flags));
    }
}

void observe_copy(ID3D12GraphicsCommandList *list, const D3D12_TEXTURE_COPY_LOCATION *dst, UINT, UINT, UINT,
                  const D3D12_TEXTURE_COPY_LOCATION *src, const D3D12_BOX *)
{
    if (!enabled || !submits.load(std::memory_order_relaxed) || !cockpit() || !dst || !src || !dst->pResource || !src->pResource)
        return;
    const auto relevant = [](ID3D12Resource *resource) {
        return resource == eye_resources[0].load(std::memory_order_relaxed) ||
               resource == eye_resources[1].load(std::memory_order_relaxed) || (pipeline.watched.bits(resource) & W_BACK);
    };
    if (!relevant(src->pResource) && !relevant(dst->pResource))
        return;
    const auto source = src->pResource->GetDesc();
    const auto dest = dst->pResource->GetDesc();
    swofty::log("[vr-copy] n=%llu list=%p src=%p dst=%p source=%llux%u/%d dest=%llux%u/%d source_watch=%x dest_watch=%x",
                static_cast<unsigned long long>(submits.load(std::memory_order_relaxed)), static_cast<void *>(list),
                static_cast<void *>(src->pResource), static_cast<void *>(dst->pResource),
                static_cast<unsigned long long>(source.Width), source.Height, int(source.Format),
                static_cast<unsigned long long>(dest.Width), dest.Height, int(dest.Format),
                unsigned(pipeline.watched.bits(src->pResource)), unsigned(pipeline.watched.bits(dst->pResource)));
}

void observe_present(IDXGISwapChain3 *chain)
{
    // Some boots initialize OpenVR before the PostFX feature. Retrieve the already-initialized interface
    // without creating a new OpenVR session, and avoid retrying the lookup on every desktop Present.
    if (enabled && get_interface && !submit_original.load()) {
        const auto now = GetTickCount64();
        const auto last = interface_checked.load();
        if (now - last >= 1000 && interface_checked.exchange(now) == last) {
            int error = 0;
            arm_compositor(get_interface("IVRCompositor_028", &error));
        }
    }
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
    eye_effect = GetEnvironmentVariableA("SWOFTY_VR_EYE_POSTFX", value, sizeof value) && value[0] == '1';
    mirror_fix = GetEnvironmentVariableA("SWOFTY_VR_FIX_MIRROR", value, sizeof value) && value[0] == '1';
    enabled |= eye_effect || mirror_fix;
    if (!enabled)
        return;
    swofty::log("[vr-submit] observer enabled, eye PostFX=%d mirror fix=%d", eye_effect, mirror_fix);
    d3d12::on_texture_copy(observe_copy);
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
