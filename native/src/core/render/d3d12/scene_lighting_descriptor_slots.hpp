#pragma once

#include <atomic>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

namespace render::d3d12::scene_lighting {
using DescriptorValue = uint64_t;
using DescriptorSlot = std::atomic<DescriptorValue>;
static_assert(DescriptorSlot::is_always_lock_free);
inline constexpr DescriptorValue empty_slot = 0, sparse_slot = 1;
inline constexpr DescriptorValue camera_slot = 2, grid_slot = 3, tag_mask = 3;

// Constant buffer GPU addresses are aligned by D3D12. Keep their complete
// address and size in the heap slot. Other tracked descriptors use the map.
inline DescriptorValue cbv_value(uint64_t address, unsigned bytes)
{
    if (bytes != 5888 && bytes != 256)
        return empty_slot;
    if (address & tag_mask)
        return sparse_slot;
    return address | (bytes == 5888 ? camera_slot : grid_slot);
}
inline bool is_cbv_value(DescriptorValue value) { return (value & camera_slot) != 0; }
inline uint64_t cbv_address(DescriptorValue value) { return value & ~tag_mask; }
inline unsigned cbv_size(DescriptorValue value) { return (value & tag_mask) == camera_slot ? 5888u : 256u; }

inline bool replace_direct(DescriptorSlot *slot, DescriptorValue value)
{
    if (!slot || value == sparse_slot)
        return false;
    const auto previous = slot->load(std::memory_order_acquire);
    if (previous == sparse_slot)
        return false;
    if (previous != value)
        slot->store(value, std::memory_order_release);
    return true;
}

// Most descriptor copies only move empty or constant-buffer slots. Unknown
// heaps and copies involving SRVs must still update the sparse map.
inline bool copy_direct(DescriptorSlot *destination, const DescriptorSlot *source, unsigned count, bool backwards)
{
    if (!destination || !source)
        return false;
    if (count == 1) {
        const auto value = source->load(std::memory_order_acquire);
        return replace_direct(destination, value);
    }
    for (unsigned i = 0; i < count; ++i)
        if (source[i].load(std::memory_order_acquire) == sparse_slot ||
            destination[i].load(std::memory_order_acquire) == sparse_slot)
            return false;
    for (unsigned i = 0; i < count; ++i) {
        const unsigned index = backwards ? count - 1 - i : i;
        destination[index].store(source[index].load(std::memory_order_acquire), std::memory_order_release);
    }
    return true;
}

// Called under the authoritative descriptor-map lock. Known heaps store
// constant buffers directly; untracked heaps retain their full descriptors.
template <class Map>
std::optional<typename Map::mapped_type> descriptor_at(const Map &descriptors, uintptr_t address,
                                                      const DescriptorSlot *slot)
{
    using Descriptor = typename Map::mapped_type;
    if (slot) {
        const auto value = slot->load(std::memory_order_acquire);
        if (value == empty_slot)
            return {};
        if (is_cbv_value(value))
            return Descriptor::from_value(value);
    }
    const auto it = descriptors.find(address);
    if (it == descriptors.end())
        return {};
    return it->second;
}

template <class Map>
void store_tracked_descriptor(Map &descriptors, uintptr_t address, DescriptorSlot *slot,
                              const std::optional<typename Map::mapped_type> &descriptor)
{
    const auto value = descriptor ? descriptor->slot_value() : empty_slot;
    if (descriptor && (!slot || value == sparse_slot))
        descriptors.insert_or_assign(address, *descriptor);
    else
        descriptors.erase(address);
    if (slot)
        slot->store(value, std::memory_order_release);
}

// Snapshot the entire source before replacing the destination, including
// mixed SRV/CBV ranges and overlapping copies.
template <class Map>
void copy_tracked_descriptors(Map &descriptors, uintptr_t dst, uintptr_t src, unsigned count, unsigned stride,
                              DescriptorSlot *destination, const DescriptorSlot *source)
{
    if (count == 1) {
        const auto descriptor = descriptor_at(descriptors, src, source);
        store_tracked_descriptor(descriptors, dst, destination, descriptor);
        return;
    }
    using Descriptor = typename Map::mapped_type;
    std::vector<std::pair<unsigned, Descriptor>> copied;
    const uintptr_t bytes = uintptr_t(count) * stride;
    if (source) {
        for (unsigned i = 0; i < count; ++i)
            if (auto descriptor = descriptor_at(descriptors, src + uintptr_t(i) * stride, source + i))
                copied.emplace_back(i, std::move(*descriptor));
    } else {
        for (auto it = descriptors.lower_bound(src); it != descriptors.end() && it->first - src < bytes; ++it)
            if ((it->first - src) % stride == 0)
                copied.emplace_back(unsigned((it->first - src) / stride), it->second);
    }
    for (auto it = descriptors.lower_bound(dst); it != descriptors.end() && it->first - dst < bytes;)
        if ((it->first - dst) % stride == 0)
            it = descriptors.erase(it);
        else
            ++it;
    for (auto &[index, descriptor] : copied)
        if (!destination || descriptor.slot_value() == sparse_slot)
            descriptors.emplace(dst + uintptr_t(index) * stride, descriptor);
    if (destination) {
        auto next = copied.begin();
        for (unsigned i = 0; i < count; ++i) {
            const bool present = next != copied.end() && next->first == i;
            destination[i].store(present ? next->second.slot_value() : empty_slot, std::memory_order_release);
            if (present)
                ++next;
        }
    }
}
}
