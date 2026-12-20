#pragma once

#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <utility>

namespace render::d3d12::scene_lighting {

// The engine's primary forward and tone-map draws may use different CBV
// allocations. Match the actual camera values, not those allocation identities.
struct Camera {
    std::array<float, 16> inverse_view{};
    std::array<float, 3> position{};
    bool valid() const
    {
        for (float value : inverse_view)
            if (!std::isfinite(value))
                return false;
        for (float value : position)
            if (!std::isfinite(value))
                return false;
        for (unsigned col = 0; col < 3; ++col) {
            float norm = 0;
            for (unsigned row = 0; row < 3; ++row)
                norm += inverse_view[row * 4 + col] * inverse_view[row * 4 + col];
            if (std::abs(norm - 1.0f) > .03f)
                return false;
        }
        return true;
    }
    bool same_view(const Camera &other) const
    {
        if (!valid() || !other.valid())
            return false;
        for (unsigned i = 0; i < 3; ++i)
            if (std::abs(position[i] - other.position[i]) > .01f)
                return false;
        for (unsigned row = 0; row < 3; ++row)
            for (unsigned col = 0; col < 3; ++col)
                if (std::abs(inverse_view[row * 4 + col] - other.inverse_view[row * 4 + col]) > .001f)
                    return false;
        return true;
    }
};

// One primary picture owns its lighting sample. A later forward draw after a
// tone map opens the next picture. Missing/mixed views never inherit a sample.
template <class Source> class Timeline {
public:
    void forward(Source value)
    {
        if (tone_seen_)
            reset();
        if (!source_)
            source_ = std::move(value);
        else if (source_->same_scene(value))
            source_->merge(std::move(value));
        else
            mixed_ = true;
    }
    void unknown_forward()
    {
        if (tone_seen_)
            reset();
        mixed_ = true;
    }
    void tonemap(const Camera &camera, uintptr_t exposure)
    {
        if (tone_seen_) {
            reset();
            tone_seen_ = true;
            reason_ = "duplicate tone map";
            return;
        }
        tone_seen_ = true;
        if (!source_)
            reason_ = "no qualified forward draw";
        else if (mixed_)
            reason_ = "mixed forward bindings";
        else if (!source_->camera.same_view(camera))
            reason_ = "camera mismatch";
        else if (source_->exposure_identity() != exposure)
            reason_ = "exposure resource mismatch";
        else {
            ready_ = true;
            reason_ = "matched";
        }
    }
    const char *reason() const { return reason_; }
    std::optional<Source> take()
    {
        auto result = ready_ ? std::move(source_) : std::nullopt;
        reset();
        return result;
    }
    void reset()
    {
        source_.reset();
        mixed_ = ready_ = tone_seen_ = false;
        reason_ = "no tone map";
    }

private:
    std::optional<Source> source_;
    bool mixed_ = false, ready_ = false, tone_seen_ = false;
    const char *reason_ = "no tone map";
};

// D3D12 ranges can use explicit offsets, APPEND, different register spaces,
// and different root tables. Return the exact slot and reject ambiguity.
struct Range {
    unsigned table, offset, first, count, type, space;
};
struct Slot {
    unsigned table, offset;
};
template <class Ranges> inline std::optional<Slot> resolve(const Ranges &ranges, unsigned type, unsigned reg, unsigned space = 0)
{
    std::optional<Slot> result;
    for (const auto &range : ranges) {
        if (range.type != type || range.space != space || reg < range.first || reg - range.first >= range.count)
            continue;
        if (result)
            return {};
        result = Slot{range.table, range.offset + reg - range.first};
    }
    return result;
}

}
