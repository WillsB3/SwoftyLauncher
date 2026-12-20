#pragma once

#include <atomic>
#include <cstdint>
#include <utility>
#include <vector>

namespace render::d3d12::scene_lighting {
using Presence = std::atomic<bool>;

// A heap known to the tracker has one flag per descriptor. Unknown heaps
// must still use the authoritative sparse map.
inline bool may_contain_lighting(const Presence *slots, unsigned count = 1)
{
    if (!slots)
        return true;
    for (unsigned i = 0; i < count; ++i)
        if (slots[i].load(std::memory_order_acquire))
            return true;
    return false;
}

inline void publish_presence(Presence *slot, bool present)
{
    if (slot)
        slot->store(present, std::memory_order_release);
}

// Called under the authoritative descriptor-map lock. Capture the source
// before erasing the destination so overlapping copies retain their values.
template <class Map>
void copy_tracked_descriptors(Map &descriptors, uintptr_t dst, uintptr_t src, unsigned count, unsigned stride,
                              Presence *destination)
{
    if (count == 1) {
        const auto it = descriptors.find(src);
        const bool present = it != descriptors.end();
        if (present)
            descriptors[dst] = it->second;
        else
            descriptors.erase(dst);
        publish_presence(destination, present);
        return;
    }
    const uintptr_t bytes = uintptr_t(count) * stride;
    std::vector<std::pair<uintptr_t, typename Map::mapped_type>> copied;
    for (auto it = descriptors.lower_bound(src); it != descriptors.end() && it->first - src < bytes; ++it)
        if ((it->first - src) % stride == 0)
            copied.emplace_back(it->first - src, it->second);
    for (auto it = descriptors.lower_bound(dst); it != descriptors.end() && it->first - dst < bytes;)
        if ((it->first - dst) % stride == 0)
            it = descriptors.erase(it);
        else
            ++it;
    for (auto &[offset, descriptor] : copied)
        descriptors.emplace(dst + offset, std::move(descriptor));
    if (destination) {
        auto next = copied.begin();
        for (unsigned i = 0; i < count; ++i) {
            const bool present = next != copied.end() && next->first == uintptr_t(i) * stride;
            publish_presence(destination + i, present);
            if (present)
                ++next;
        }
    }
}
}
