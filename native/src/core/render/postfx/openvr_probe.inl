// Eye PostFX for the OpenVR interface used by F1 25.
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

struct EyeToHead {
    float m[3][4];
};

struct EyeGeometry {
    float projection[4];
    EyeToHead transform;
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
std::atomic<bool> eye_supported[2]{};
std::atomic<ULONGLONG> interface_checked{0};
bool enabled = false;
bool verbose = false;
bool eye_effect = false;
bool mirror_fix = false;
bool stereo_fit = false;
bool render_eye = false;
bool trace_depth = false;
bool render_scene = false;
std::unique_ptr<Pipeline> eye_pipeline;
std::unique_ptr<Pipeline> scene_pipeline;
struct EyeProvider {
    std::string pass;
    SwoftyPostfxEyeDataFn callback;
    HMODULE module;
};
std::mutex provider_lock;
std::unordered_map<std::string, EyeProvider> eye_providers;
std::vector<std::string> scene_pass_keys;
bool providers_listed = false;
std::atomic<bool> scene_active{false};
struct StagedEyeScene {
    ID3D12Resource *picture = nullptr;
    ID3D12Resource *eye_resource = nullptr;
    ID3D12CommandQueue *queue = nullptr;
    uint64_t serial = 0;
    uint64_t generation = 0;
    std::vector<int> passes;
    std::array<float, 3> camera_position{};
    bool copied_depth = false;
};
StagedEyeScene staged_scene[2];
uint64_t scene_pair_serial = UINT64_MAX;
bool scene_pair_valid = false;
struct FilmReadback {
    PassRecorder::Readback gpu;
    uint64_t serial = 0;
    UINT width = 0, height = 0;
};
std::wstring film_readback_dir;
FilmReadback film_readbacks[2][3];
unsigned film_capture_count = 0, film_capture_index = 0;
uint64_t film_capture_serial = 0, last_film_capture = 0;
ID3D12CommandQueue *eye_queue = nullptr;
EyeGeometry eye_geometry[2]{};
float reference_x = 0, reference_y = 0;
ULONGLONG geometry_checked = 0;
bool geometry_valid = false;
struct ReadyEye {
    ID3D12Resource *resource = nullptr;
    int eye = -1;
    D3D12_RESOURCE_STATES state = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
};
struct PendingEye {
    ReadyEye ready;
    ID3D12CommandQueue *queue = nullptr;
    uint64_t serial = 0;
};
PendingEye pending_eye;
std::atomic<unsigned> pending_eye_mask{0};
std::atomic<bool> pending_eye_invalidated{false};
std::mutex ready_lock;
std::unordered_map<ID3D12GraphicsCommandList *, std::array<ReadyEye, 2>> ready_lists;
std::unordered_map<ID3D12GraphicsCommandList *, unsigned> eye_touches;
struct DepthMark {
    ID3D12Resource *resource = nullptr;
    D3D12_RESOURCE_STATES state{};
    bool ambiguous = false;
};
std::unordered_map<ID3D12GraphicsCommandList *, DepthMark> depth_lists;
std::unordered_map<ID3D12GraphicsCommandList *, std::array<ReadyEye, 2>> eye_copy_lists;
unsigned eye_copy_samples[2]{};

bool cockpit()
{
    const auto view = frontend::view::current();
    return view.valid && view.kind == frontend::view::COCKPIT;
}

uint64_t describe(int eye, const Texture *texture, int array_index, const TextureBounds *bounds, uint32_t flags)
{
    const uint64_t n = ++submits;
    if (!texture || texture->type != 4 || !texture->handle) {
        if (verbose && (n <= 12 || cockpit()))
            swofty::log("[vr-submit] n=%llu eye=%d type=%d flags=%x", static_cast<unsigned long long>(n), eye,
                        texture ? texture->type : -1, flags);
        return n;
    }
    const auto &image = *static_cast<const DirectX12Texture *>(texture->handle);
    if (!image.resource || !image.queue || eye < 0 || eye > 1)
        return n;
    if (image.resource != eye_resources[eye].load(std::memory_order_relaxed) ||
        image.queue != eye_queues[eye].load(std::memory_order_relaxed))
        eye_supported[eye].store(false, std::memory_order_relaxed);
    eye_resources[eye].store(image.resource, std::memory_order_relaxed);
    eye_queues[eye].store(image.queue, std::memory_order_relaxed);
    if (verbose && (n <= 12 || cockpit())) {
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
    if (pass.vr == VrPass::none || pass.inst >= 0 || pass.output >= 0 || pass.spray_exposure ||
        (pass.vr == VrPass::screen && pass.depth_projection) ||
        (pass.vr == VrPass::scene && (!pass.depth_projection || !pass.requires_data)))
        return false;
    for (const int input : pass.inputs)
        if (input != IN_NONE &&
            (input < 0 || size_t(input) >= config.textures.size() || config.textures[size_t(input)].file.empty()))
            return false;
    return true;
}

bool prepare_eye_pipeline(Pipeline &target, bool scene_only = false)
{
    auto &config = target.config;
    if (!config.load_passes())
        return false;
    std::vector<RenderPass> passes;
    std::vector<PassTexture> textures;
    std::vector<int> remap(config.textures.size(), -1);
    for (auto &pass : config.passes) {
        if (!eye_pass(pass, config) || pass.vr != (scene_only ? VrPass::scene : VrPass::screen))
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
    return !scene_only || !config.passes.empty();
}

bool eligible_resource(ID3D12Resource *resource)
{
    if (!resource)
        return false;
    const auto d = resource->GetDesc();
    return d.Dimension == D3D12_RESOURCE_DIMENSION_TEXTURE2D && d.DepthOrArraySize == 1 && d.MipLevels == 1 &&
           d.SampleDesc.Count == 1 && d.SampleDesc.Quality == 0 && view_format(d.Format) == DXGI_FORMAT_R8G8B8A8_UNORM;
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
    return eligible_resource(image.resource);
}

bool query_eye_geometry()
{
    // The game requests IVRSystem_022. The newer runtime's _026 C function table adds
    // ComputeDistortionSet before GetEyeToHeadTransform. Both use C ABI matrix returns.
    int error = 0;
    auto *table = static_cast<void **>(get_interface("FnTable:IVRSystem_026", &error));
    int transform_slot = 5;
    if (!table || error) {
        table = static_cast<void **>(get_interface("FnTable:IVRSystem_022", &error));
        transform_slot = 4;
    }
    if (!table || error)
        return false;
    using GetProjectionRaw = void (*)(int, float *, float *, float *, float *);
    using GetEyeToHead = EyeToHead (*)(int);
    const auto projection = reinterpret_cast<GetProjectionRaw>(table[2]);
    const auto transform = reinterpret_cast<GetEyeToHead>(table[transform_slot]);
    float extent_x = 0, extent_y = 0;
    for (int eye = 0; eye < 2; ++eye) {
        auto &geometry = eye_geometry[eye];
        auto &raw = geometry.projection;
        projection(eye, &raw[0], &raw[1], &raw[2], &raw[3]);
        geometry.transform = transform(eye);
        const auto &m = geometry.transform.m;
        for (float value : raw)
            if (!std::isfinite(value))
                return false;
        if (!(raw[0] < raw[1] && raw[2] < raw[3]))
            return false;
        for (const auto &row : m)
            for (float value : row)
                if (!std::isfinite(value))
                    return false;
        // Use the union of the two head-space angular extents for a common visor coordinate system.
        for (int x = 0; x < 2; ++x)
            for (int y = 2; y < 4; ++y) {
                const float rx = raw[x], ry = -raw[y];
                const float z = m[2][0] * rx + m[2][1] * ry - m[2][2];
                if (!(z < -.05f))
                    return false;
                extent_x = std::max(extent_x, std::abs((m[0][0] * rx + m[0][1] * ry - m[0][2]) / z));
                extent_y = std::max(extent_y, std::abs((m[1][0] * rx + m[1][1] * ry - m[1][2]) / z));
            }
    }
    if (!(std::isfinite(extent_x) && std::isfinite(extent_y) && extent_x > .01f && extent_y > .01f))
        return false;
    reference_x = extent_x;
    reference_y = extent_y;
    return true;
}

void set_eye_options(RenderPass &pass, int eye)
{
    if (!stereo_fit || !geometry_valid)
        return;
    // Legacy passes only have 16 public options. The VR experiment supplies the remaining
    // 16 parameters to the matching shaders, leaving the normal desktop options untouched.
    auto *p = pass.options + 16;
    p[0] = float(eye + 1);
    const auto &g = eye_geometry[eye];
    std::copy_n(g.projection, 4, p + 1);
    std::copy_n(g.transform.m[0], 3, p + 5);
    std::copy_n(g.transform.m[1], 3, p + 8);
    for (int row = 0; row < 3; ++row)
        p[11 + row] = g.transform.m[row][3];
    p[14] = reference_x;
    p[15] = reference_y;
}

void refresh_geometry()
{
    if (!stereo_fit || (geometry_checked && GetTickCount64() - geometry_checked < 1000))
        return;
    const bool first = !geometry_checked;
    geometry_checked = GetTickCount64();
    const bool valid = query_eye_geometry();
    if (first || valid != geometry_valid)
        swofty::log("[vr-geometry] valid=%d reference=%.5f,%.5f eye_offsets=%.5f,%.5f", valid, reference_x, reference_y,
                    eye_geometry[0].transform.m[0][3], eye_geometry[1].transform.m[0][3]);
    geometry_valid = valid;
}

PassRecorder::Readback *prepare_film_readback(int eye, ID3D12Resource *resource, uint64_t serial)
{
    if (film_readback_dir.empty() || film_capture_serial != serial || !eye_pipeline->gpu.device)
        return nullptr;
    auto &shot = film_readbacks[eye][film_capture_index];
    if (shot.gpu.buffer || shot.serial)
        return nullptr;
    const auto desc = resource->GetDesc();
    UINT64 size = 0;
    eye_pipeline->gpu.device->GetCopyableFootprints(&desc, 0, 1, 0, &shot.gpu.layout, nullptr, nullptr, &size);
    shot.gpu.buffer = eye_pipeline->gpu.buffer(D3D12_HEAP_TYPE_READBACK, size, D3D12_RESOURCE_STATE_COPY_DEST);
    if (!shot.gpu.buffer)
        return nullptr;
    shot.serial = serial;
    shot.width = UINT(desc.Width);
    shot.height = desc.Height;
    return &shot.gpu;
}

void land_film_readbacks()
{
    if (film_readback_dir.empty() || scene_active.load(std::memory_order_acquire))
        return;
    for (int eye = 0; eye < 2; ++eye) {
        for (auto &shot : film_readbacks[eye]) {
            auto &gpu = shot.gpu;
            if (!gpu.buffer || !gpu.fence || gpu.fence->GetCompletedValue() < gpu.fence_value)
                continue;
            uint8_t *mapped = nullptr;
            if (SUCCEEDED(gpu.buffer->Map(0, nullptr, reinterpret_cast<void **>(&mapped)))) {
                std::string ppm = "P6\n" + std::to_string(shot.width) + " " + std::to_string(shot.height) + "\n255\n";
                const size_t header = ppm.size();
                ppm.resize(header + size_t(shot.width) * shot.height * 3);
                for (UINT y = 0; y < shot.height; ++y) {
                    const auto *row = mapped + gpu.layout.Offset + size_t(y) * gpu.layout.Footprint.RowPitch;
                    for (UINT x = 0; x < shot.width; ++x)
                        std::memcpy(ppm.data() + header + (size_t(y) * shot.width + x) * 3, row + x * 4, 3);
                }
                const D3D12_RANGE none{0, 0};
                gpu.buffer->Unmap(0, &none);
                const auto path = film_readback_dir + L"\\film-" + std::to_wstring(shot.serial) + L"-" +
                                  (eye == 0 ? L"left.ppm" : L"right.ppm");
                swofty::log("[vr-film-readback] n=%llu eye=%d saved=%d", static_cast<unsigned long long>(shot.serial), eye,
                            runtime::write_file(path, ppm));
            }
            release(gpu.buffer);
        }
    }
}

void draw_eye_resource(uint64_t n, int eye, ID3D12Resource *resource, ID3D12CommandQueue *queue, const char *route)
{
    if (!eye_effect || !cockpit() || !eligible_resource(resource) || !queue ||
        queue->GetDesc().Type != D3D12_COMMAND_LIST_TYPE_DIRECT)
        return;
    // The eye recorder owns separate GPU working textures and fences. It reads the primary pipeline's
    // eligibility, live options and native data. Depth-dependent passes need a per-eye depth association.
    std::lock_guard<std::recursive_mutex> hold(pipeline.lock);
    if (pipeline.config.shaders_off || pipeline.broken || pipeline.killed_now())
        return;
    if (!eye_pipeline) {
        eye_pipeline = std::make_unique<Pipeline>();
        if (!prepare_eye_pipeline(*eye_pipeline)) {
            eye_pipeline->broken = true;
            swofty::log("[vr-eye-postfx] could not prepare eye passes");
        }
    }
    if (eye_pipeline->broken)
        return;
    if (eye_queue && eye_queue != queue)
        return;
    eye_queue = queue;
    land_film_readbacks();
    if (!render_eye)
        refresh_geometry();
    unsigned data_bytes = 0;
    {
        // The addon's data producer can write independently of the main pipeline lock.
        std::lock_guard<std::mutex> data(pipeline.recorder.data_lock);
        for (auto &pass : eye_pipeline->config.passes) {
            auto p = std::find_if(pipeline.config.passes.begin(), pipeline.config.passes.end(),
                                  [&](const RenderPass &p) { return p.addon_id == pass.addon_id && p.name == pass.name; });
            pass.on = geometry_valid && p != pipeline.config.passes.end() && p->on && !p->off && !p->ruled_off &&
                      !pipeline.config.addon_off(p->addon_id);
            if (p != pipeline.config.passes.end())
                std::copy_n(p->options, SLOTS, pass.options);
            set_eye_options(pass, eye);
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
    if (scene_pair_serial != n) {
        scene_pair_serial = n;
        scene_pair_valid = staged_scene[0].serial == n && staged_scene[1].serial == n &&
                           staged_scene[0].generation != staged_scene[1].generation &&
                           staged_scene[0].passes == staged_scene[1].passes && !staged_scene[0].passes.empty() &&
                           staged_scene[0].queue == queue && staged_scene[1].queue == queue &&
                           staged_scene[0].eye_resource == eye_resources[0].load(std::memory_order_relaxed) &&
                           staged_scene[1].eye_resource == eye_resources[1].load(std::memory_order_relaxed);
        // For a recovered depth generation, also require the saved camera's
        // position to be separated from the other eye by the actual headset IPD.
        if (scene_pair_valid && staged_scene[0].copied_depth) {
            float actual2 = 0, expected2 = 0;
            for (int axis = 0; axis < 3; ++axis) {
                const float actual = staged_scene[1].camera_position[axis] - staged_scene[0].camera_position[axis];
                const float expected = eye_geometry[1].transform.m[axis][3] - eye_geometry[0].transform.m[axis][3];
                actual2 += actual * actual;
                expected2 += expected * expected;
            }
            scene_pair_valid = geometry_valid && std::abs(std::sqrt(actual2) - std::sqrt(expected2)) < .005f;
        }
        if (verbose && render_scene && (staged_scene[0].serial == n || staged_scene[1].serial == n))
            swofty::log("[vr-film-pair] n=%llu ready=%d", static_cast<unsigned long long>(n), scene_pair_valid);
        if (scene_pair_valid && !film_readback_dir.empty() && film_capture_count < 3 && n >= last_film_capture + 6) {
            film_capture_index = film_capture_count++;
            film_capture_serial = last_film_capture = n;
        }
    }
    auto *scene_picture = scene_pair_valid ? staged_scene[eye].picture : nullptr;
    auto *readback = scene_picture ? prepare_film_readback(eye, resource, n) : nullptr;
    const bool drawn = eye_pipeline->recorder.run_between(queue, resource, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, nullptr,
                                                          D3D12_RESOURCE_STATE_COMMON, route, scene_picture, nullptr, readback);
    if (!drawn && readback)
        release(readback->buffer);
    if (verbose)
        swofty::log("[vr-eye-postfx] n=%llu eye=%d drawn=%d resource=%p passes=%u data_bytes=%u queue=%p route=%s film=%d",
                    static_cast<unsigned long long>(n), eye, drawn, static_cast<void *>(resource), eye_pipeline->report.trace.ran,
                    data_bytes, static_cast<void *>(queue), route, scene_picture && drawn);
    if (verbose && render_eye)
        swofty::log("[vr-eye-depth-observed] n=%llu eye=%d depth=%p state=%x", static_cast<unsigned long long>(n), eye,
                    static_cast<void *>(pipeline.placement.depth_res), unsigned(pipeline.placement.depth_state));
}

void draw_ready_eye(uint64_t serial, const ReadyEye &ready, ID3D12CommandQueue *queue, bool join_allowed)
{
    std::lock_guard<std::recursive_mutex> hold(pipeline.lock);
    if (pending_eye.ready.resource) {
        const auto &pending = pending_eye;
        const bool pair = join_allowed && pending.serial == serial && pending.queue == queue && pending.ready.eye != ready.eye &&
                          !pending_eye_invalidated.load(std::memory_order_acquire) &&
                          pending.ready.resource == eye_resources[pending.ready.eye].load(std::memory_order_relaxed) &&
                          eye_supported[pending.ready.eye].load(std::memory_order_relaxed);
        pending_eye_mask.store(0, std::memory_order_release);
        if (pair) {
            if (verbose)
                swofty::log("[vr-film-join] n=%llu first=%d second=%d", static_cast<unsigned long long>(serial),
                            pending.ready.eye, ready.eye);
            draw_eye_resource(serial, pending.ready.eye, pending.ready.resource, queue, "render");
        } else {
            swofty::log("[vr-film-join] n=%llu skipped-pending=%d previous=%llu invalidated=%d",
                        static_cast<unsigned long long>(serial), pending.ready.eye,
                        static_cast<unsigned long long>(pending.serial), pending_eye_invalidated.load());
            scene_pair_serial = serial;
            scene_pair_valid = false;
        }
        postfx::hold(pending_eye.ready.resource, nullptr);
    } else if (render_scene && join_allowed && scene_pair_serial != serial &&
               (scene_active.load(std::memory_order_acquire) || staged_scene[0].serial == serial ||
                staged_scene[1].serial == serial)) {
        pending_eye.ready.eye = ready.eye;
        pending_eye.ready.state = ready.state;
        postfx::hold(pending_eye.ready.resource, ready.resource);
        pending_eye.queue = queue;
        pending_eye.serial = serial;
        pending_eye_invalidated.store(false, std::memory_order_relaxed);
        pending_eye_mask.store(1u << ready.eye, std::memory_order_release);
        return;
    }
    draw_eye_resource(serial, ready.eye, ready.resource, queue, "render");
}

void observe_eye_provider(HMODULE module, const std::string &key, const char *pass, uint32_t size)
{
    std::lock_guard<std::mutex> lock(provider_lock);
    if (providers_listed && std::find(scene_pass_keys.begin(), scene_pass_keys.end(), key) == scene_pass_keys.end())
        return;
    if (!size) {
        eye_providers.erase(key);
    } else if (auto callback = reinterpret_cast<SwoftyPostfxEyeDataFn>(GetProcAddress(module, "SwoftyPostfxEyeData"))) {
        eye_providers.insert_or_assign(key, EyeProvider{pass, callback, module});
    } else {
        eye_providers.erase(key);
    }
    const bool active = !eye_providers.empty();
    const bool was_active = scene_active.exchange(active, std::memory_order_acq_rel);
    if (active && !was_active && trace_depth)
        d3d12::depth_writer_trace_next(300);
}

void draw_eye_scene(uint64_t serial, const ReadyEye &ready, const DepthMark &depth, ID3D12CommandQueue *queue)
{
    if (!render_scene || !scene_active.load(std::memory_order_acquire) || !cockpit() || !depth.resource || depth.ambiguous ||
        (depth.state & (D3D12_RESOURCE_STATE_DEPTH_WRITE | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE)) == 0 ||
        !eye_supported[ready.eye].load(std::memory_order_relaxed) ||
        ready.resource != eye_resources[ready.eye].load(std::memory_order_relaxed) ||
        (ready.state != D3D12_RESOURCE_STATE_COPY_DEST && ready.state != D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE))
        return;
    const auto eye_desc = ready.resource->GetDesc();
    const auto depth_desc = depth.resource->GetDesc();
    if (eye_desc.Width != depth_desc.Width || eye_desc.Height != depth_desc.Height || depth_desc.SampleDesc.Count != 1 ||
        depth_view(depth_desc.Format) == DXGI_FORMAT_UNKNOWN || (depth_desc.Flags & D3D12_RESOURCE_FLAG_DENY_SHADER_RESOURCE))
        return;
    d3d12::DepthEyeCamera camera;
    ID3D12Resource *snapshot = nullptr;
    if (ready.eye == 0) {
        std::lock_guard<std::recursive_mutex> hold(pipeline.lock);
        snapshot = pipeline.depth_copy.fresh_for(depth.resource, pipeline.frame_count);
    }
    bool copied = false;
    if (!d3d12::depth_writer_eye_camera(queue, depth.resource, snapshot, camera, copied)) {
        if (verbose)
            swofty::log("[vr-film] n=%llu eye=%d skipped=unproven-camera", static_cast<unsigned long long>(serial), ready.eye);
        return;
    }
    SwoftyPostfxEyeCamera view{};
    view.size = sizeof(view);
    view.eye = ready.eye;
    view.submission = serial;
    std::copy(camera.projection.begin(), camera.projection.end(), view.projection);
    std::copy(camera.world_to_camera.begin(), camera.world_to_camera.end(), view.world_to_camera);
    std::copy(camera.camera_to_world.begin(), camera.camera_to_world.end(), view.camera_to_world);
    std::unordered_map<std::string, EyeProvider> providers;
    {
        std::lock_guard<std::mutex> lock(provider_lock);
        providers = eye_providers;
    }
    std::unordered_map<std::string, std::string> payloads;
    size_t total_bytes = 0;
    std::array<unsigned char, DATA_MAX> bytes;
    for (const auto &[key, provider] : providers) {
        HMODULE module = nullptr;
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR>(provider.callback), &module))
            continue;
        uint32_t size = 0;
        if (module == provider.module &&
            reinterpret_cast<SwoftyPostfxEyeDataFn>(GetProcAddress(module, "SwoftyPostfxEyeData")) == provider.callback)
            size = provider.callback(provider.pass.c_str(), &view, bytes.data(), uint32_t(bytes.size()));
        FreeLibrary(module);
        if (size && size <= bytes.size()) {
            payloads.emplace(key, std::string(reinterpret_cast<const char *>(bytes.data()), size));
            total_bytes += size;
        }
    }
    if (payloads.empty())
        return;
    std::lock_guard<std::recursive_mutex> hold(pipeline.lock);
    if (pipeline.config.shaders_off || pipeline.broken || pipeline.killed_now() || eye_queue != queue)
        return;
    if (!scene_pipeline) {
        scene_pipeline = std::make_unique<Pipeline>();
        scene_pipeline->broken = !prepare_eye_pipeline(*scene_pipeline, true);
    }
    if (scene_pipeline->broken)
        return;
    if (!scene_pipeline->gpu.device && !scene_pipeline->recorder.init(ready.resource)) {
        scene_pipeline->broken = true;
        return;
    }
    auto &stage = staged_scene[ready.eye];
    stage.serial = 0;
    if (stage.picture) {
        const auto desc = stage.picture->GetDesc();
        if (desc.Width != eye_desc.Width || desc.Height != eye_desc.Height || desc.Format != view_format(eye_desc.Format)) {
            scene_pipeline->retired.retire({stage.picture}, pipeline.frame_count);
            stage.picture = nullptr;
        }
    }
    if (!stage.picture)
        stage.picture = scene_pipeline->gpu.texture(UINT(eye_desc.Width), eye_desc.Height, view_format(eye_desc.Format), false);
    if (!stage.picture)
        return;
    for (auto &pass : scene_pipeline->config.passes) {
        const auto primary = std::find_if(pipeline.config.passes.begin(), pipeline.config.passes.end(), [&](const RenderPass &p) {
            return p.addon_id == pass.addon_id && p.name == pass.name;
        });
        const auto key = DataStore::key(pass.addon_id, pass.name);
        const auto payload = payloads.find(key);
        pass.on = primary != pipeline.config.passes.end() && primary->on && !primary->off && !primary->ruled_off &&
                  !pipeline.config.addon_off(pass.addon_id) && payload != payloads.end();
        if (primary != pipeline.config.passes.end())
            std::copy_n(primary->options, SLOTS, pass.options);
        set_eye_options(pass, ready.eye);
        scene_pipeline->recorder.pass_data.set(key, pass.on ? payload->second.data() : nullptr,
                                               pass.on ? payload->second.size() : 0);
    }
    scene_pipeline->recorder.any_data.store(!scene_pipeline->recorder.pass_data.empty());
    const auto live = scene_pipeline->config.live_passes(frontend::view::current());
    if (live.empty())
        return;
    scene_pipeline->frame_count = pipeline.frame_count;
    scene_pipeline->fg_on.store(false);
    scene_pipeline->report.trace = FrameReport::Trace{};
    postfx::hold(scene_pipeline->placement.depth_res, copied ? snapshot : depth.resource);
    scene_pipeline->placement.depth_state = copied ? D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE : depth.state;
    const bool drawn =
        scene_pipeline->recorder.run_between(queue, ready.resource, ready.state, nullptr, D3D12_RESOURCE_STATE_COMMON, "vr-film",
                                             nullptr, stage.picture, nullptr, copied) &&
        scene_pipeline->report.trace.ran == live.size();
    postfx::hold(scene_pipeline->placement.depth_res, nullptr);
    if (drawn) {
        stage.eye_resource = ready.resource;
        stage.queue = queue;
        stage.generation = camera.generation;
        stage.serial = serial;
        stage.passes = live;
        std::copy_n(camera.camera_to_world.begin() + 12, 3, stage.camera_position.begin());
        stage.copied_depth = copied;
    }
    if (verbose)
        swofty::log(
            "[vr-film] n=%llu eye=%d drawn=%d bytes=%zu passes=%zu generation=%llu state=%x camera=%.5f,%.5f,%.5f copied=%d",
            static_cast<unsigned long long>(serial), ready.eye, drawn, total_bytes, live.size(),
            static_cast<unsigned long long>(camera.generation), unsigned(ready.state), camera.camera_to_world[12],
            camera.camera_to_world[13], camera.camera_to_world[14], copied);
}

void note_mirror_submit(int result, const Texture *texture)
{
    if (!result && texture && texture->type == 4 && texture->handle) {
        if (mirror_fix)
            pipeline.vr_mirror_at.store(GetTickCount64(), std::memory_order_relaxed);
        if (render_scene)
            d3d12::depth_writer_capture_eye_camera();
        if (render_eye && stereo_fit) {
            std::lock_guard<std::recursive_mutex> hold(pipeline.lock);
            refresh_geometry();
        }
    }
}

int submit(void *self, int eye, const Texture *texture, const TextureBounds *bounds, uint32_t flags)
{
    const auto n = describe(eye, texture, -1, bounds, flags);
    const int result = submit_original.load()(self, eye, texture, bounds, flags);
    if (eye >= 0 && eye < 2)
        eye_supported[eye].store(!result && eligible_eye(eye, texture, -1, bounds, flags), std::memory_order_relaxed);
    note_mirror_submit(result, texture);
    if (verbose && (result || n <= 12 || cockpit()))
        swofty::log("[vr-submit] n=%llu result=%d", static_cast<unsigned long long>(n), result);
    return result;
}

int submit_array(void *self, int eye, const Texture *texture, uint32_t index, const TextureBounds *bounds, uint32_t flags)
{
    const auto n = describe(eye, texture, int(index), bounds, flags);
    const int result = submit_array_original.load()(self, eye, texture, index, bounds, flags);
    if (eye >= 0 && eye < 2)
        eye_supported[eye].store(!result && eligible_eye(eye, texture, int(index), bounds, flags), std::memory_order_relaxed);
    note_mirror_submit(result, texture);
    if (verbose && (result || n <= 12 || cockpit()))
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
        if ((trace_depth || render_scene) && (watched & W_DEPTH)) {
            std::lock_guard<std::mutex> lock(ready_lock);
            auto &mark = depth_lists[list];
            mark.ambiguous |= (mark.resource && mark.resource != b.Transition.pResource) ||
                              b.Flags != D3D12_RESOURCE_BARRIER_FLAG_NONE ||
                              b.Transition.Subresource != D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
            mark.resource = b.Transition.pResource;
            mark.state = b.Transition.StateAfter;
        }
        if (render_eye && eye) {
            const int index = b.Transition.pResource == eye_resources[0].load(std::memory_order_relaxed) ? 0 : 1;
            std::lock_guard<std::mutex> lock(ready_lock);
            eye_touches[list] |= 1u << index;
            if (auto copy = eye_copy_lists.find(list); copy != eye_copy_lists.end()) {
                auto &mark = copy->second[index];
                if (mark.resource) {
                    if (b.Flags != D3D12_RESOURCE_BARRIER_FLAG_NONE ||
                        b.Transition.Subresource != D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES ||
                        mark.state != b.Transition.StateBefore)
                        mark = {};
                    else
                        mark.state = b.Transition.StateAfter;
                }
            }
            // Only the game's COPY_DEST -> shader-read handoff completes a new eye image.
            // SteamVR's own later COPY_SOURCE transitions are deliberately excluded.
            if (eye_supported[index].load(std::memory_order_relaxed) &&
                b.Transition.StateBefore == D3D12_RESOURCE_STATE_COPY_DEST &&
                b.Transition.StateAfter == D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE &&
                b.Flags == D3D12_RESOURCE_BARRIER_FLAG_NONE &&
                b.Transition.Subresource == D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES) {
                ready_lists[list][index] = {b.Transition.pResource, index};
            } else {
                auto it = ready_lists.find(list);
                if (it != ready_lists.end())
                    it->second[index] = {};
            }
        }
        if (verbose && eye)
            swofty::log("[vr-barrier] n=%llu list=%p res=%p sub=%u before=%x after=%x flags=%x",
                        static_cast<unsigned long long>(submits.load(std::memory_order_relaxed)), static_cast<void *>(list),
                        static_cast<void *>(b.Transition.pResource), b.Transition.Subresource, unsigned(b.Transition.StateBefore),
                        unsigned(b.Transition.StateAfter), unsigned(b.Flags));
        if (verbose && (watched & W_BACK))
            swofty::log("[vr-back-barrier] n=%llu list=%p res=%p before=%x after=%x flags=%x",
                        static_cast<unsigned long long>(submits.load(std::memory_order_relaxed)), static_cast<void *>(list),
                        static_cast<void *>(b.Transition.pResource), unsigned(b.Transition.StateBefore),
                        unsigned(b.Transition.StateAfter), unsigned(b.Flags));
    }
}

void observe_reset(ID3D12GraphicsCommandList *list)
{
    if (!render_eye)
        return;
    std::lock_guard<std::mutex> lock(ready_lock);
    ready_lists.erase(list);
    eye_touches.erase(list);
    depth_lists.erase(list);
    eye_copy_lists.erase(list);
}

void observe_exec(ID3D12CommandQueue *queue, UINT n, ID3D12CommandList *const *lists, d3d12::ExecPlan &plan)
{
    if (!render_eye || !lists || !n)
        return;
    std::lock_guard<std::mutex> lock(ready_lock);
    DepthMark depth;
    struct ReadyAt {
        ReadyEye eye;
        DepthMark depth;
        UINT index;
    };
    std::vector<ReadyAt> images;
    std::array<int, 2> last_touch{-1, -1};
    for (UINT i = 0; i < n; ++i) {
        auto *list = reinterpret_cast<ID3D12GraphicsCommandList *>(lists[i]);
        if (auto found = eye_touches.find(list); found != eye_touches.end()) {
            if (found->second & pending_eye_mask.load(std::memory_order_acquire))
                pending_eye_invalidated.store(true, std::memory_order_release);
            for (int eye = 0; eye < 2; ++eye)
                if (found->second & (1u << eye))
                    last_touch[eye] = int(i);
            eye_touches.erase(found);
        }
        if (auto found = depth_lists.find(list); found != depth_lists.end()) {
            auto &mark = found->second;
            if (depth.resource && depth.resource != mark.resource)
                mark.ambiguous = true;
            mark.ambiguous |= depth.ambiguous;
            depth = mark;
            depth_lists.erase(found);
        }
        if (auto copy = eye_copy_lists.find(list); copy != eye_copy_lists.end()) {
            if (queue->GetDesc().Type == D3D12_COMMAND_LIST_TYPE_DIRECT) {
                for (const auto &ready : copy->second) {
                    if (!ready.resource)
                        continue;
                    const bool trace_copy = trace_depth && eye_copy_samples[ready.eye] < 5;
                    if (!trace_copy && (!render_scene || !scene_active.load(std::memory_order_acquire)))
                        continue;
                    if (trace_copy)
                        ++eye_copy_samples[ready.eye];
                    plan.after(i, [ready, depth, list, trace_copy](ID3D12CommandQueue *q) {
                        const auto serial = submits.load(std::memory_order_relaxed);
                        if (trace_copy) {
                            swofty::log("[vr-depth-copy] n=%llu eye=%d list=%p resource=%p state=%x ambiguous=%d",
                                        static_cast<unsigned long long>(serial), ready.eye, static_cast<void *>(list),
                                        static_cast<void *>(depth.resource), unsigned(depth.state), depth.ambiguous);
                            if (depth.resource && !depth.ambiguous)
                                d3d12::depth_writer_trace_eye(q, depth.resource, ready.eye, serial, true);
                        }
                        draw_eye_scene(serial, ready, depth, q);
                    });
                }
            }
            eye_copy_lists.erase(copy);
        }
        auto it = ready_lists.find(list);
        if (it == ready_lists.end())
            continue;
        if (queue->GetDesc().Type == D3D12_COMMAND_LIST_TYPE_DIRECT) {
            for (const auto &ready : it->second)
                if (ready.resource)
                    images.push_back({ready, depth, i});
        }
        ready_lists.erase(it);
    }
    // When the game submits both completed eyes in one batch, defer the first eye
    // during the film to the second ready list. Neither image can be touched by
    // later lists in this batch. This lets the pair decision use both staged films.
    const bool paired = render_scene && scene_active.load(std::memory_order_acquire) && images.size() == 2 &&
                        images[0].eye.eye != images[1].eye.eye && last_touch[images[0].eye.eye] == int(images[0].index) &&
                        last_touch[images[1].eye.eye] == int(images[1].index);
    if (verbose && render_scene && scene_active.load(std::memory_order_acquire) && !images.empty())
        swofty::log("[vr-film-ready-batch] n=%llu images=%zu paired=%d", static_cast<unsigned long long>(submits.load()),
                    images.size(), paired);
    for (const auto &image : images) {
        const auto at = paired ? images.back().index : image.index;
        const bool join_allowed = paired || (images.size() == 1 && last_touch[image.eye.eye] == int(image.index));
        plan.after(at, [image, join_allowed](ID3D12CommandQueue *q) {
            const auto &ready = image.eye;
            const auto &depth = image.depth;
            if (!eye_supported[ready.eye].load(std::memory_order_relaxed) ||
                ready.resource != eye_resources[ready.eye].load(std::memory_order_relaxed))
                return;
            const auto serial = submits.load(std::memory_order_relaxed);
            if (trace_depth) {
                swofty::log("[vr-depth-list] n=%llu eye=%d resource=%p state=%x ambiguous=%d",
                            static_cast<unsigned long long>(serial), ready.eye, static_cast<void *>(depth.resource),
                            unsigned(depth.state), depth.ambiguous);
                if (depth.resource && !depth.ambiguous)
                    d3d12::depth_writer_trace_eye(q, depth.resource, ready.eye, serial);
            }
            draw_ready_eye(serial, ready, q, join_allowed);
        });
    }
}

void observe_copy(ID3D12GraphicsCommandList *list, const D3D12_TEXTURE_COPY_LOCATION *dst, UINT x, UINT y, UINT z,
                  const D3D12_TEXTURE_COPY_LOCATION *src, const D3D12_BOX *box)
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
    const bool full_copy = !x && !y && !z && dst->Type == D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX &&
                           src->Type == D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX && !dst->SubresourceIndex &&
                           !src->SubresourceIndex &&
                           (!box || (!box->left && !box->top && !box->front && box->right == source.Width &&
                                     box->bottom == source.Height && box->back == 1)) &&
                           source.Width == dest.Width && source.Height == dest.Height;
    if ((trace_depth || render_scene) && full_copy) {
        for (int eye = 0; eye < 2; ++eye) {
            if (dst->pResource != eye_resources[eye].load(std::memory_order_relaxed))
                continue;
            std::lock_guard<std::mutex> lock(ready_lock);
            if ((trace_depth && eye_copy_samples[eye] < 5) || (render_scene && scene_active.load(std::memory_order_acquire)))
                eye_copy_lists[list][eye] = {dst->pResource, eye, D3D12_RESOURCE_STATE_COPY_DEST};
        }
    }
    if (verbose)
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
            void *compositor = get_interface("IVRCompositor_028", &error);
            if (!error)
                arm_compositor(compositor);
        }
    }
    if (!verbose || !enabled || !submits.load(std::memory_order_relaxed) || !cockpit())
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
    if (runtime::running_build() != runtime::build_proof::Build::steam_1_0_145 ||
        (GetEnvironmentVariableA("SWOFTY_VR", value, sizeof value) && value[0] == '0'))
        return;
    bool declared_eye = false;
    {
        std::lock_guard<std::mutex> lock(provider_lock);
        for (const auto &pass : pipeline.config.passes) {
            if (!eye_pass(pass, pipeline.config))
                continue;
            declared_eye = true;
            if (pass.vr == VrPass::scene)
                scene_pass_keys.push_back(DataStore::key(pass.addon_id, pass.name));
        }
        providers_listed = true;
        std::erase_if(eye_providers, [](const auto &entry) {
            return std::find(scene_pass_keys.begin(), scene_pass_keys.end(), entry.first) == scene_pass_keys.end();
        });
        scene_active.store(!eye_providers.empty(), std::memory_order_release);
    }
    const auto setting = [&](const char *name, bool fallback) {
        return GetEnvironmentVariableA(name, value, sizeof value) ? value[0] == '1' : fallback;
    };
    verbose = setting("SWOFTY_VR_SUBMIT_TRACE", false);
    pipeline.vr_trace = verbose;
    eye_effect = declared_eye && setting("SWOFTY_VR_EYE_POSTFX", true);
    mirror_fix = setting("SWOFTY_VR_FIX_MIRROR", true);
    stereo_fit = eye_effect;
    render_eye = eye_effect;
    trace_depth = GetEnvironmentVariableA("SWOFTY_VR_FILM_DEPTH_TRACE", value, sizeof value) && value[0] == '1';
    render_scene = render_eye && !scene_pass_keys.empty() && setting("SWOFTY_VR_FILM", true);
    wchar_t directory[1024];
    const DWORD directory_len = GetEnvironmentVariableW(L"SWOFTY_VR_FILM_READBACK", directory, DWORD(std::size(directory)));
    if (render_scene && directory_len && directory_len < std::size(directory)) {
        const DWORD attributes = GetFileAttributesW(directory);
        if (attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY))
            film_readback_dir = directory;
    }
    enabled = verbose || eye_effect || mirror_fix;
    if (!enabled)
        return;
    swofty::log("[vr-submit] observer enabled, eye PostFX=%d mirror fix=%d stereo fit=%d render queue=%d", eye_effect, mirror_fix,
                stereo_fit, render_eye);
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
