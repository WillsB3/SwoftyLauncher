#include "core/render/postfx/list_placement.hpp"

#include "core/diagnostics/perf.hpp"
#include "core/render/postfx/pipeline.hpp"
#include "core/runtime/runtime.hpp"

#include <swofty/mixin.hpp>

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>

namespace render::postfx {

ListPlacement::BackUse &ListPlacement::back_use(ID3D12Resource *b)
{
    BackUse *oldest = &back_uses[0];
    for (auto &u : back_uses) {
        if (u.back == b)
            return u;
        if (u.seen < oldest->seen)
            oldest = &u;
    }
    postfx::hold(oldest->depth, nullptr);
    *oldest = BackUse{};
    oldest->back = b;
    oldest->seen = ++back_seen;
    return *oldest;
}

void ListPlacement::retire_back(ID3D12Resource *back)
{
    for (auto &use : back_uses)
        if (use.back == back) {
            postfx::hold(use.depth, nullptr);
            use = {};
            return;
        }
}

std::string ListPlacement::name_of(ID3D12Resource *r)
{
    auto it = names.find(r);
    return it == names.end() ? std::string("?") : runtime::narrow(it->second);
}

void ListPlacement::log_diag(ID3D12GraphicsCommandList *list, const Mark &m)
{
    swofty::log("[postfx] the first tonemap list %p has %zu transitions; back buffer %p ends in state 0x%x; %s",
                static_cast<void *>(list), m.seen.size(), static_cast<void *>(m.target), unsigned(m.state),
                m.ui ? "it draws UI too" : "the UI comes in a later list");
    for (auto &b : m.seen) {
        D3D12_RESOURCE_DESC d = b.Transition.pResource->GetDesc();
        swofty::log("[postfx]   %s %llux%u fmt %d: 0x%x -> 0x%x", name_of(b.Transition.pResource).c_str(),
                    (unsigned long long)d.Width, d.Height, int(d.Format), unsigned(b.Transition.StateBefore),
                    unsigned(b.Transition.StateAfter));
    }
}

// While the game reads the finished picture for its HUD (paused, panels over the race), that read is the one
// place the passes run; without such reads they run at the HUD-less step or between the game's lists, and in
// the frame after a read with none in it, between the game's lists or at Present (postfx::HudRead).
bool ListPlacement::hud_reads() { return hud_read.holds(pipeline.frame_count); }

// A list's Mark, made when it has none; its side entry notes that it has one.
ListPlacement::Mark &ListPlacement::mark_of(ID3D12GraphicsCommandList *list)
{
    if (Side *s = side_marks.find(list, true))
        s->marked.store(true, std::memory_order_relaxed);
    return marks[list];
}

void ListPlacement::unmark(ID3D12GraphicsCommandList *list)
{
    marks.erase(list);
    if (Side *s = side_marks.find(list, false)) {
        s->depth.store(nullptr, std::memory_order_relaxed);
        s->bound.store(nullptr, std::memory_order_relaxed);
        s->back_current.store(false, std::memory_order_relaxed);
        s->back_lifetime.store(0, std::memory_order_relaxed);
        s->ui.store(false, std::memory_order_relaxed);
        s->marked.store(false, std::memory_order_relaxed);
    }
}

void ListPlacement::on_create_rtv(ID3D12Resource *res, D3D12_CPU_DESCRIPTOR_HANDLE at)
{
    back_views.created(res, at, pipeline.watched);
}

// The picture and the HUD draw into the back buffer as the first render target.
void ListPlacement::on_render_targets(ID3D12GraphicsCommandList *list, UINT n, const D3D12_CPU_DESCRIPTOR_HANDLE *rtvs, BOOL)
{
    const auto binding = n && rtvs ? back_views.binding(rtvs[0].ptr) : BackBufferViews::Binding{};
    auto *res = binding.res;
    if (Side *s = side_marks.find(list, res != nullptr)) {
        if (res)
            s->bound.store(res, std::memory_order_relaxed);
        s->back_current.store(res != nullptr, std::memory_order_relaxed);
        s->target_serial.fetch_add(1, std::memory_order_relaxed);
        s->back_lifetime.store(binding.lifetime, std::memory_order_relaxed);
    } else if (res || side_marks.full()) {
        // A command list still needs its backbuffer binding when the side table runs out of keys.
        std::lock_guard<std::recursive_mutex> g(pipeline.lock);
        if (res) {
            auto &mark = marks[list];
            mark.bound_back = res;
            mark.back_current = true;
            mark.back_lifetime = binding.lifetime;
            ++mark.back_target_serial;
        } else if (auto it = marks.find(list); it != marks.end()) {
            it->second.back_current = false;
            it->second.back_lifetime = 0;
            ++it->second.back_target_serial;
        }
    }
}

bool ListPlacement::has_current_backbuffer(ID3D12GraphicsCommandList *list)
{
    if (Side *s = side_marks.find(list, false))
        return s->back_current.load(std::memory_order_relaxed);
    if (!side_marks.full())
        return false;
    std::lock_guard<std::recursive_mutex> g(pipeline.lock);
    auto it = marks.find(list);
    return it != marks.end() && it->second.back_current;
}

ID3D12Resource *ListPlacement::bound_back(ID3D12GraphicsCommandList *list, const Mark *mark)
{
    if (Side *s = side_marks.find(list, false))
        if (ID3D12Resource *res = s->bound.load(std::memory_order_relaxed))
            return res;
    return mark ? mark->bound_back : nullptr;
}

unsigned ListPlacement::target_serial(ID3D12GraphicsCommandList *list, const Mark *mark)
{
    if (Side *s = side_marks.find(list, false))
        return s->target_serial.load(std::memory_order_relaxed);
    return mark ? mark->back_target_serial : 0;
}

bool ListPlacement::live_bound_back(ID3D12GraphicsCommandList *list, const Mark *mark, ID3D12Resource *back)
{
    if (!validate_rtvs || !back || !has_current_backbuffer(list))
        return false;
    if (Side *s = side_marks.find(list, false))
        return back_views.live(back, s->back_lifetime.load(std::memory_order_relaxed));
    return mark && back_views.live(back, mark->back_lifetime);
}

bool ListPlacement::back_in_rt(const Mark *mark, const ID3D12Resource *back)
{
    return back && mark && mark->target == back && mark->target_whole && !mark->multiple_back &&
           mark->state == D3D12_RESOURCE_STATE_RENDER_TARGET;
}

// Takes a list's side marks into its Mark m. A depth barrier makes the Mark when the list has none, as
// it does on the locked path.
ListPlacement::Mark *ListPlacement::absorb(ID3D12GraphicsCommandList *list, Mark *m)
{
    Side *s = side_marks.find(list, false);
    if (!s)
        return m;
    ID3D12Resource *d = s->depth.exchange(nullptr, std::memory_order_relaxed);
    bool ui = s->ui.exchange(false, std::memory_order_relaxed);
    if (!m) {
        if (!d)
            return nullptr;
        m = &mark_of(list);
    }
    if (d) {
        m->depth = d;
        m->depth_state = s->depth_state.load(std::memory_order_relaxed);
    }
    m->ui |= ui;
    return m;
}

// Marks a batch that moves only depth and UI images without the lock, the way the locked path marks
// it: a UI barrier counts once the list has a Mark or a depth barrier. False when the batch needs the
// lock: while the diagnostics record each barrier, and once the side table is full.
bool ListPlacement::mark_aside(ID3D12GraphicsCommandList *list, UINT n, const D3D12_RESOURCE_BARRIER *barriers, bool depth)
{
    if (!diag_done || order_left || side_marks.full())
        return false;
    Side *s = side_marks.find(list, depth);
    if (!s)
        return !depth;
    bool marked = s->marked.load(std::memory_order_relaxed) || s->depth.load(std::memory_order_relaxed);
    for (UINT i = 0; i < n; i++) {
        const D3D12_RESOURCE_BARRIER &b = barriers[i];
        if (b.Type != D3D12_RESOURCE_BARRIER_TYPE_TRANSITION)
            continue;
        uint8_t c = pipeline.watched.bits(b.Transition.pResource);
        postfx::note(*s, marked, (c & W_DEPTH) != 0, (c & W_UI) != 0, b.Transition.pResource, b.Transition.StateAfter);
    }
    return true;
}

// Marks what each game list does with the watched resources. At the HUD-less step (the HUD-less copy
// leaves UAV while this list has made the back buffer a render target) the passes are recorded into the
// list, before the game's barrier, with every state as it was before this batch.
bool ListPlacement::on_barrier(ID3D12GraphicsCommandList *list, UINT n, const D3D12_RESOURCE_BARRIER *barriers)
{
    static const uint32_t probe = perf::probe("core", "postfx ResourceBarrier");
    if (!barriers || !n || pipeline.broken)
        return false;
    perf::Scope p(probe);
    uint8_t seen = 0;
    bool alias = false;
    for (UINT i = 0; i < n; i++) {
        const auto &barrier = barriers[i];
        if (barrier.Type == D3D12_RESOURCE_BARRIER_TYPE_TRANSITION)
            seen |= pipeline.watched.bits(barrier.Transition.pResource);
        else if (barrier.Type == D3D12_RESOURCE_BARRIER_TYPE_ALIASING)
            alias |= !barrier.Aliasing.pResourceBefore || !barrier.Aliasing.pResourceAfter ||
                     ((pipeline.watched.bits(barrier.Aliasing.pResourceBefore) |
                       pipeline.watched.bits(barrier.Aliasing.pResourceAfter)) &
                      (W_BACK | W_HUDLESS));
    }
    if (alias)
        seen |= W_BACK | W_HUDLESS;
    if (!seen)
        return false;
    static const uint32_t marking = perf::probe("core", "postfx ResourceBarrier (watched)");
    perf::Scope m_scope(marking);
    if ((seen & W_DEPTH) && pipeline.gpu.device && pipeline.depth_copy.wanted(pipeline.frame_count))
        pipeline.depth_copy.record(list, n, barriers, pipeline.gpu, pipeline.watched, pipeline.lock, pipeline.retired,
                                   pipeline.frame_count);
    if (!(seen & (W_TONEMAP | W_BACK | W_HUDLESS)) && mark_aside(list, n, barriers, seen & W_DEPTH))
        return false;
    std::lock_guard<std::recursive_mutex> g(pipeline.lock);
    auto it = marks.find(list);
    Mark *m = absorb(list, it == marks.end() ? nullptr : &it->second);
    if (alias) {
        if (!m)
            m = &mark_of(list);
        m->target_whole = false;
        m->unsafe_hudless = true;
    }
    ID3D12Resource *hudless = nullptr, *leaving = nullptr;
    unsigned hudless_transitions = 0;
    bool whole_close = false;
    D3D12_RESOURCE_STATES hudless_now{};
    bool moves_back = false;
    for (UINT i = 0; i < n; i++) {
        const D3D12_RESOURCE_BARRIER &b = barriers[i];
        if (b.Type != D3D12_RESOURCE_BARRIER_TYPE_TRANSITION)
            continue;
        uint8_t c = pipeline.watched.bits(b.Transition.pResource);
        hudless_transitions += (c & W_HUDLESS) != 0;
        moves_back |= (c & W_BACK) != 0;
        if ((c & W_HUDLESS) && (b.Transition.StateBefore & D3D12_RESOURCE_STATE_UNORDERED_ACCESS) &&
            !(b.Transition.StateAfter & D3D12_RESOURCE_STATE_UNORDERED_ACCESS) && b.Flags == D3D12_RESOURCE_BARRIER_FLAG_NONE) {
            hudless = b.Transition.pResource;
            hudless_now = b.Transition.StateBefore;
            whole_close = hudless_now == D3D12_RESOURCE_STATE_UNORDERED_ACCESS && (b.Transition.StateAfter & READ_STATES) &&
                          b.Transition.Subresource == D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        }
        if ((c & W_BACK) && b.Transition.StateBefore == D3D12_RESOURCE_STATE_RENDER_TARGET &&
            (b.Transition.StateAfter & READ_STATES) && b.Flags == D3D12_RESOURCE_BARRIER_FLAG_NONE && !leaving)
            leaving = b.Transition.pResource;
    }
    if (pipeline.burst.active() && pipeline.gpu.device)
        pipeline.burst.record(list, n, barriers, pipeline.gpu, pipeline.watched, pipeline.frame_count);
    // If a list bound the back buffer for rendering before its first tracked back buffer transition,
    // it can already have drawn the HUD. Leave that read to the scene-ready placement paths instead.
    ID3D12Resource *bound = (hudless || leaving || (m && m->bound_scene)) ? bound_back(list, m) : nullptr;
    // The copy is inserted before the whole batch. A second transition can change the state
    // seen by the closing barrier, and a second HUD-less texture makes the output ambiguous.
    const bool safe_close = hudless && hudless_batch_closes(hudless_transitions, whole_close, alias);
    const bool consumed_scene = m && m->bound_scene && (hudless_transitions || moves_back || alias);
    if (consumed_scene) {
        auto *scene_back = std::exchange(m->bound_scene, nullptr);
        const bool still_bound =
            bound == scene_back && m->scene_target_serial == target_serial(list, m) && has_current_backbuffer(list);
        if (!still_bound || alias)
            m->rejected_scene = true;
        if (safe_close && !moves_back && still_bound && !m->rejected_scene &&
            (back_in_rt(m, scene_back) || (!m->target && live_bound_back(list, m, scene_back))) && !m->unsafe_hudless &&
            !m->multiple_hudless && (!m->hudless || m->hudless == hudless))
            record_scene(list, *m, scene_back, hudless);
    }
    const bool late_hud_read = leaving && (!m || !m->target) && bound == leaving;
    // A list that closes the scene step with the backbuffer bound may still be drawing the scene.
    // Remember this at recording time. Its last transition alone cannot identify a HUD-only list.
    if (hudless && !consumed_scene && !moves_back && bound &&
        (!m || (!m->rejected_scene && (!m->target || m->target == bound)))) {
        if (!m)
            m = &mark_of(list);
        m->scene_back = bound;
    }
    // The game records a frame's lists in parallel, so the core cannot tell at one place whether another
    // place of the same frame runs the passes too. On track the game reads the finished picture once
    // per frame for its HUD, as the first back buffer barrier of the HUD's list (or the first one that
    // leaves the render target in the list that drew it): the passes run there and nowhere else. In
    // menus there is no such read; the passes run at the HUD-less step of the list that made the back
    // buffer a render target, once per back buffer and frame. In the frame after a read the step is held
    // off, and the picture's submission leaves the passes waiting for this frame's read or the fallbacks.
    if (hudless && !consumed_scene && (!m || (!m->rejected_scene && m->slot < 0)) && state_armed &&
        list->GetType() == D3D12_COMMAND_LIST_TYPE_DIRECT && !pipeline.killed_now() && !pipeline.config.passes.empty()) {
        auto *back = m ? m->target : nullptr;
        PassRecorder::Where w{list,     true,        nullptr, D3D12_RESOURCE_STATE_RENDER_TARGET,
                              nullptr,  hudless_now, nullptr, D3D12_RESOURCE_STATE_COMMON,
                              "in-list"};
        if (!moves_back && back_in_rt(m, back) && back_use(back).place.fresh) {
            w.back = back;
            w.depth = m->depth;
            w.depth_state = m->depth_state;
            if (safe_close && !m->unsafe_hudless && !m->multiple_hudless && (!m->hudless || m->hudless == hudless) &&
                !pipeline.scene_backbuffer_is_direct(back))
                w.hudless = hudless;
        }
        if (!moves_back && !back && safe_close && live_bound_back(list, m, bound) &&
            (!m || (!m->unsafe_hudless && !m->multiple_hudless && (!m->hudless || m->hudless == hudless))) &&
            back_use(bound).place.split_step(pipeline.frame_count)) {
            const auto &use = back_use(bound);
            w.back = bound;
            w.depth = m && m->depth ? m->depth : use.depth;
            w.depth_state = m && m->depth ? m->depth_state : use.depth_state;
            if (!pipeline.scene_backbuffer_is_direct(bound))
                w.hudless = hudless;
            w.path = "in-list (split step)";
        }
        if (w.back) {
            if (!pipeline.gpu.device && !pipeline.recorder.init(w.back)) {
                pipeline.broken = true;
                return false;
            }
            int k = pipeline.recorder.pick_slot();
            if (k >= 0 && pipeline.recorder.record(w, k)) {
                back_use(w.back).place.place(pipeline.frame_count);
                if (!m)
                    m = &mark_of(list);
                m->slot = k;
                m->ran_back = w.back;
                pipeline.report.stats.in_list++;
                pipeline.report.stats.split_step += !back;
                if (order_left) {
                    char at[24];
                    snprintf(at, sizeof at, " [PASSES@%04x]", unsigned(uintptr_t(w.back) & 0xffff));
                    m->order += at;
                }
            }
        }
    }
    for (UINT i = 0; i < n; i++) {
        const D3D12_RESOURCE_BARRIER &b = barriers[i];
        if (b.Type != D3D12_RESOURCE_BARRIER_TYPE_TRANSITION)
            continue;
        ID3D12Resource *r = b.Transition.pResource;
        uint8_t c = pipeline.watched.bits(r);
        bool tonemap = c & W_TONEMAP, back = c & W_BACK, depth = c & W_DEPTH;
        if (!m) {
            if (!tonemap && !back && !depth && !(c & W_HUDLESS))
                continue;
            m = &mark_of(list);
        }
        if (depth) {
            m->depth = r;
            m->depth_state = b.Transition.StateAfter;
        }
        if (c & W_UI)
            m->ui = true;
        if (c & W_HUDLESS) {
            if (!m->first_hudless) {
                m->first_hudless = r;
                m->hudless_closes_first = safe_close;
            }
            m->multiple_hudless |= m->first_hudless != r;
            m->unsafe_hudless |= alias || (hudless && !safe_close);
            m->hudless_state_whole = b.Transition.Subresource == D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES &&
                                     b.Flags == D3D12_RESOURCE_BARRIER_FLAG_NONE;
            m->hudless = r;
            m->hudless_state = b.Transition.StateAfter;
            if ((b.Transition.StateBefore & D3D12_RESOURCE_STATE_UNORDERED_ACCESS) &&
                !(b.Transition.StateAfter & D3D12_RESOURCE_STATE_UNORDERED_ACCESS) && b.Flags == D3D12_RESOURCE_BARRIER_FLAG_NONE)
                m->closes = true;
            if ((b.Transition.StateAfter & D3D12_RESOURCE_STATE_UNORDERED_ACCESS) && m->target &&
                m->state == D3D12_RESOURCE_STATE_RENDER_TARGET) {
                BackUse &u = back_use(m->target);
                postfx::hold(u.depth, m->depth);
                u.depth_state = m->depth_state;
            }
        }
        if (!diag_done && m->seen.size() < 96)
            m->seen.push_back(b);
        if (order_left && m->order.size() < 3000) {
            if (late_hud_read && r == leaving && b.Transition.StateBefore == D3D12_RESOURCE_STATE_RENDER_TARGET &&
                (b.Transition.StateAfter & READ_STATES))
                m->order += " [back buffer bound before read]";
            char step[64];
            snprintf(step, sizeof step, " %s%s%s%s%s:%x>%x%s", tonemap ? "T" : "", back ? "B" : "", depth ? "D" : "",
                     (c & W_HUDLESS) ? "H" : "", (c & W_UI) ? "U" : "", unsigned(b.Transition.StateBefore),
                     unsigned(b.Transition.StateAfter), b.Flags ? "s" : "");
            if (back)
                snprintf(step + strlen(step), sizeof step - strlen(step), "@%04x", unsigned(uintptr_t(r) & 0xffff));
            m->order += step;
        }
        if (tonemap &&
            (b.Transition.StateBefore & (D3D12_RESOURCE_STATE_RENDER_TARGET | D3D12_RESOURCE_STATE_UNORDERED_ACCESS)) &&
            (b.Transition.StateAfter & READ_STATES))
            m->tonemap = true;
        if (back) {
            if (!m->target)
                m->first_back_in_rt = !alias && b.Transition.StateBefore == D3D12_RESOURCE_STATE_RENDER_TARGET &&
                                      b.Transition.Subresource == D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES &&
                                      b.Flags == D3D12_RESOURCE_BARRIER_FLAG_NONE;
            if (b.Transition.StateBefore == D3D12_RESOURCE_STATE_RENDER_TARGET && (b.Transition.StateAfter & READ_STATES))
                m->left_rt = true;
            m->multiple_back |= m->target && m->target != r;
            m->target = r;
            m->state = b.Transition.StateAfter;
            m->target_whole = !alias && b.Transition.Subresource == D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES &&
                              b.Flags == D3D12_RESOURCE_BARRIER_FLAG_NONE;
            if (m->target_whole && b.Transition.StateAfter == D3D12_RESOURCE_STATE_RENDER_TARGET &&
                !(b.Transition.StateBefore & (READ_STATES | D3D12_RESOURCE_STATE_RENDER_TARGET))) {
                BackUse &u = back_use(r);
                if (!u.desc.Width)
                    u.desc = r->GetDesc();
                u.place.drawn(pipeline.frame_count);
                m->drew = r;
            }
        }
    }
    return false;
}

void ListPlacement::on_scene_draw(ID3D12GraphicsCommandList *list)
{
    if (list->GetType() != D3D12_COMMAND_LIST_TYPE_DIRECT)
        return;
    std::lock_guard<std::recursive_mutex> g(pipeline.lock);
    if (pipeline.broken || pipeline.killed_now() || pipeline.config.passes.empty() || !has_current_backbuffer(list))
        return;
    auto it = marks.find(list);
    Mark *m = absorb(list, it == marks.end() ? nullptr : &it->second);
    auto *back = bound_back(list, m);
    // Use an actual backbuffer barrier when the list recorded one. A split list
    // instead proves its live output through the RTV bound by the matching draw.
    if ((m && m->slot >= 0) || (!back_in_rt(m, back) && ((m && m->target) || !live_bound_back(list, m, back))))
        return;
    auto &mark = m ? *m : mark_of(list);
    mark.bound_scene = back;
    mark.scene_target_serial = target_serial(list, &mark);
    mark.scene_back = back;
    if (pipeline.scene_backbuffer_is_direct(back))
        record_scene(list, mark, back, nullptr);
}

bool ListPlacement::record_scene(ID3D12GraphicsCommandList *list, Mark &mark, ID3D12Resource *back, ID3D12Resource *hudless)
{
    if (pipeline.broken || pipeline.killed_now() || pipeline.config.passes.empty() || mark.slot >= 0 || back == hudless)
        return false;
    auto &use = back_use(back);
    if (!use.place.split_step(pipeline.frame_count))
        return false;
    if (hudless) {
        const auto target = hudless->GetDesc(), colour = back->GetDesc();
        if (target.Dimension != D3D12_RESOURCE_DIMENSION_TEXTURE2D || target.MipLevels != 1 || target.DepthOrArraySize != 1 ||
            target.SampleDesc.Count != 1 || target.Width != colour.Width || target.Height != colour.Height ||
            target.Format != colour.Format)
            return false;
    }
    if (!pipeline.gpu.device && !pipeline.recorder.init(back)) {
        pipeline.broken = true;
        return false;
    }
    PassRecorder::Where where{list,
                              true,
                              back,
                              D3D12_RESOURCE_STATE_RENDER_TARGET,
                              hudless,
                              D3D12_RESOURCE_STATE_UNORDERED_ACCESS,
                              mark.depth ? mark.depth : use.depth,
                              mark.depth ? mark.depth_state : use.depth_state,
                              "native scene draw"};
    const int slot = pipeline.recorder.pick_slot();
    if (slot < 0 || !pipeline.recorder.record(where, slot))
        return false;
    use.place.place(pipeline.frame_count);
    mark.slot = slot;
    mark.ran_back = back;
    mark.scene_back = back;
    ++pipeline.report.stats.in_list;
    return true;
}

// Reset discards the unsubmitted passes, freeing their slot and leaving the picture pending.
void ListPlacement::on_reset(ID3D12GraphicsCommandList *list)
{
    std::lock_guard<std::recursive_mutex> g(pipeline.lock);
    auto it = marks.find(list);
    if (it != marks.end() && it->second.slot >= 0) {
        pipeline.recorder.slots[it->second.slot].pending = false;
        if (it->second.ran_back) {
            BackUse &u = back_use(it->second.ran_back);
            u.place.unplace();
        }
        pipeline.report.stats.dropped++;
    }
    unmark(list);
}

// The back buffer whose passes have waited longest for the list that closes its HUD-less step.
ListPlacement::BackUse *ListPlacement::waiting_back()
{
    BackUse *at = nullptr;
    for (auto &u : back_uses)
        if (u.back && u.place.waits(pipeline.frame_count) &&
            (!at || pipeline.frame_count - u.place.opened_at > pipeline.frame_count - at->place.opened_at))
            at = &u;
    return at;
}

// A later list may still draw the picture before closing its auxiliary output.
bool ListPlacement::later_closes_picture(const SubmittedPicture &picture, UINT count, ID3D12CommandList *const *lists) const
{
    for (UINT i = 0; i < count; ++i) {
        auto it = marks.find(reinterpret_cast<ID3D12GraphicsCommandList *>(lists[i]));
        if (it == marks.end())
            continue;
        const auto &m = it->second;
        if (m.multiple_back || m.multiple_hudless || m.unsafe_hudless || m.rejected_scene ||
            (m.target && m.target != picture.back) || (m.scene_back && m.scene_back != picture.back))
            return false;
        if (m.hudless_closes_first && m.first_hudless == picture.hudless)
            return true;
        if (m.target || m.first_hudless)
            return false;
    }
    return false;
}

// Submits the game's lists, the core's own list after a picture list that ended before the HUD or after the list
// that closed a HUD-less step the picture's list left open, and a fence signal after any list the passes were
// recorded into, so their slot is known done. A list that draws into the game's next back buffer closes the
// passes' frame while the game's own frames do (postfx::FrameClock).
void ListPlacement::on_exec(ID3D12CommandQueue *q, UINT n, ID3D12CommandList *const *lists, d3d12::ExecPlan &plan)
{
    static const uint32_t probe = perf::probe("core", "postfx ExecuteCommandLists");
    if (!lists || !n || pipeline.broken)
        return;
    perf::Scope p(probe);
    UINT split = n;
    bool after_close = false, before = false;
    ID3D12Resource *res = nullptr, *hudless = nullptr, *later_depth = nullptr;
    D3D12_RESOURCE_STATES state{}, hudless_state{}, later_depth_state{};
    int signal[FRAMES];
    UINT signals = 0;
    // Keep the association within this submission. The game's own lists keep
    // the resources live through our intervening copy on the same direct queue.
    SubmittedPicture picture;
    {
        std::lock_guard<std::recursive_mutex> g(pipeline.lock);
        for (UINT i = 0; i < n; i++) {
            auto *gl = reinterpret_cast<ID3D12GraphicsCommandList *>(lists[i]);
            auto it = marks.find(gl);
            Mark *mark = absorb(gl, it == marks.end() ? nullptr : &it->second);
            if (!mark)
                continue;
            Mark &m = *mark;
            if (m.drew) {
                const void *was = pipeline.frame_clock.drawn;
                ULONGLONG now = GetTickCount64();
                if (pipeline.frame_clock.submit(m.drew, now, pipeline.started))
                    pipeline.game_frame(was, now);
            }
            if (m.slot >= 0 && signals < FRAMES)
                signal[signals++] = m.slot;
            pipeline.report.trace.picture |= m.tonemap;
            if (m.tonemap && !diag_done) {
                log_diag(reinterpret_cast<ID3D12GraphicsCommandList *>(lists[i]), m);
                diag_done = true;
            }
            // A HUD-only list can use the pending picture before it leaves render-target state.
            // A list that was still drawing that picture can overwrite passes inserted before it.
            if (!m.rejected_scene && m.target && m.first_back_in_rt && m.target_whole && !m.multiple_back &&
                m.state != D3D12_RESOURCE_STATE_RENDER_TARGET && split == n && !pipeline.killed_now() &&
                !pipeline.config.passes.empty() &&
                back_use(m.target).place.target_left(pipeline.frame_count, gl->GetType() == D3D12_COMMAND_LIST_TYPE_DIRECT,
                                                     m.scene_back == m.target)) {
                split = i;
                before = true;
                res = m.target;
                state = D3D12_RESOURCE_STATE_RENDER_TARGET;
                if (m.hudless_closes_first && !m.multiple_hudless && !m.unsafe_hudless &&
                    picture.matches(m.target, m.first_hudless, pipeline.frame_count) &&
                    !pipeline.scene_backbuffer_is_direct(m.target)) {
                    hudless = m.first_hudless;
                    hudless_state = D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
                }
            }
            const SubmittedPicture previous = picture;
            picture.invalidate(m.target, m.first_hudless, m.hudless,
                               m.multiple_hudless || m.multiple_back || m.unsafe_hudless || m.rejected_scene);
            if (m.target && !m.tonemap)
                back_use(m.target).place.moved(back_in_rt(&m, m.target));
            if (m.tonemap && !m.rejected_scene && m.slot < 0 && split == n && !hud_read.read_in(pipeline.frame_count) &&
                !pipeline.killed_now() && !pipeline.config.passes.empty()) {
                if (m.ui) {
                    pipeline.report.stats.ui_together++;
                    pipeline.report.trace.tried = postfx::IDLE_UI_TOGETHER;
                    pipeline.report.trace.why = postfx::idle_text(pipeline.report.trace.tried);
                } else if (back_in_rt(&m, m.target)) {
                    // The picture is in the back buffer. A list that ends with the HUD-less step still open
                    // leaves the passes to the list that closes the step, which may draw the rest of the
                    // picture first; while the game's own frames close the passes' frames there is no Present
                    // to fall back on, and the passes run right after this list. In the frame after a HUD read
                    // with none in this one yet, they wait too: the HUD's list may still read the picture and
                    // run them there, and without that read they run at the fallbacks (postfx::HudRead).
                    bool open = m.hudless && (m.hudless_state & D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
                    SubmittedPicture candidate;
                    if (!m.multiple_hudless && !m.unsafe_hudless && m.hudless_state_whole &&
                        m.hudless_state == D3D12_RESOURCE_STATE_UNORDERED_ACCESS)
                        candidate = {m.target, m.hudless, pipeline.frame_count};
                    const bool by_submission = pipeline.frame_clock.game_frames(GetTickCount64(), pipeline.started);
                    const bool closing_ahead =
                        by_submission && candidate.hudless && later_closes_picture(candidate, n - i - 1, lists + i + 1);
                    const auto wait =
                        postfx::picture_wait(open, hud_read.latch(pipeline.frame_count), by_submission, closing_ahead);
                    const auto end = back_use(m.target).place.picture_submitted(pipeline.frame_count, wait.open, wait.may_defer);
                    if (end == postfx::END_DEFER && candidate.hudless)
                        picture = candidate;
                    pipeline.report.stats.deferred += end == postfx::END_DEFER;
                    if (end == postfx::END_BETWEEN) {
                        split = i;
                        res = m.target;
                        state = m.state;
                        if (m.hudless && !m.multiple_hudless && !m.unsafe_hudless && m.hudless_state_whole &&
                            !pipeline.scene_backbuffer_is_direct(res))
                            hudless = m.hudless;
                        hudless_state = m.hudless_state;
                    }
                }
            } else if (!m.rejected_scene && m.hudless_closes_first && !m.multiple_hudless && !m.unsafe_hudless &&
                       !m.multiple_back && m.hudless_state_whole && (m.hudless_state & READ_STATES) && !m.ui &&
                       (!m.target || back_in_rt(&m, m.target)) && split == n && !pipeline.killed_now() &&
                       !pipeline.config.passes.empty()) {
                // The list that closed a HUD-less step the picture's list left open, without running the passes
                // in it: they run right after it while the back buffer is still a render target.
                for (auto &u : back_uses) {
                    if (!previous.matches(u.back, m.hudless, pipeline.frame_count) || (m.target && m.target != u.back) ||
                        (m.scene_back && m.scene_back != u.back) ||
                        !u.place.step_closed(pipeline.frame_count, gl->GetType() == D3D12_COMMAND_LIST_TYPE_DIRECT))
                        continue;
                    split = i;
                    after_close = true;
                    res = u.back;
                    state = D3D12_RESOURCE_STATE_RENDER_TARGET;
                    if (!pipeline.scene_backbuffer_is_direct(res))
                        hudless = m.hudless;
                    hudless_state = m.hudless_state;
                    break;
                }
            }
            if (m.depth) {
                if (split == n || i < split || (i == split && !before)) {
                    postfx::hold(depth_res, m.depth);
                    depth_state = m.depth_state;
                } else {
                    later_depth = m.depth;
                    later_depth_state = m.depth_state;
                }
            }
            if (order_left && m.target && !m.order.empty()) {
                order_left--;
                swofty::log("[postfx] order: list %p of %u in this submission%s:%s%s", static_cast<void *>(lists[i]), n,
                            m.tonemap ? " (picture)" : "", m.order.c_str(),
                            split != i ? ""
                            : before   ? " [BETWEEN before this list]"
                                       : " [BETWEEN after this list]");
            }
            unmark(gl);
        }
    }
    if (split == n && !signals) {
        if (later_depth) {
            std::lock_guard<std::recursive_mutex> g(pipeline.lock);
            postfx::hold(depth_res, later_depth);
            depth_state = later_depth_state;
        }
        return;
    }
    auto take_later_depth = [this, later_depth, later_depth_state](ID3D12CommandQueue *) {
        if (!later_depth)
            return;
        std::lock_guard<std::recursive_mutex> g(pipeline.lock);
        postfx::hold(depth_res, later_depth);
        depth_state = later_depth_state;
    };
    if (split < n) {
        auto between = [this, res, state, hudless, hudless_state, after_close, before](ID3D12CommandQueue *queue) {
            std::lock_guard<std::recursive_mutex> g(pipeline.lock);
            if (pipeline.recorder.run_between(queue, res, state, hudless, hudless_state,
                                              before        ? "between (before the list that takes the back buffer to the HUD)"
                                              : after_close ? "between (after the list that closed the step)"
                                                            : "between")) {
                pipeline.report.stats.between++;
                pipeline.report.stats.after_close += after_close;
                pipeline.report.stats.before_hud += before;
            }
        };
        if (!before)
            plan.after(split, between);
        else if (split)
            plan.after(split - 1, between);
        else
            between(q);
        plan.after(split, take_later_depth);
    } else {
        plan.at_end(take_later_depth);
    }
    if (signals) {
        std::array<int, FRAMES> done{};
        std::copy(signal, signal + signals, done.begin());
        plan.at_end([this, done, signals](ID3D12CommandQueue *queue) {
            std::lock_guard<std::recursive_mutex> g(pipeline.lock);
            pipeline.recorder.read_frequency(queue);
            for (UINT i = 0; i < signals; i++) {
                Slot &s = pipeline.recorder.slots[done[i]];
                queue->Signal(s.fence, ++s.fence_value);
                s.pending = false;
                pipeline.capture.signalled(done[i], s.fence_value);
            }
        });
    }
}

}
