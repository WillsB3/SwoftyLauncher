#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <cstddef>

namespace render::d3d12::scene_lighting {

// A conservative membership filter for rejecting unrelated callbacks before
// taking the scene lock. Insertions precede publication in the authoritative
// maps. Bits are never removed: reused addresses or collisions can cause extra
// lookups, but cannot hide a relevant resource or command list.
class AddressMembershipFilter {
public:
    void insert(uintptr_t address)
    {
        if (!address)
            return;
        const auto bit = index(address);
        words_[bit / 64].fetch_or(uint64_t{1} << (bit % 64), std::memory_order_release);
    }
    bool may_contain(uintptr_t address) const
    {
        if (!address)
            return false;
        const auto bit = index(address);
        return (words_[bit / 64].load(std::memory_order_acquire) & (uint64_t{1} << (bit % 64))) != 0;
    }

private:
    static constexpr std::size_t word_count = 1024;
    static std::size_t index(uintptr_t address)
    {
        uint64_t hash = address;
        hash ^= hash >> 33;
        hash *= UINT64_C(0xff51afd7ed558ccd);
        hash ^= hash >> 33;
        return std::size_t(hash & (word_count * 64 - 1));
    }
    std::array<std::atomic<uint64_t>, word_count> words_{};
};

inline bool may_affect_alias(const AddressMembershipFilter &resources, uintptr_t before, uintptr_t after)
{
    // A null-to-null alias barrier invalidates every tracked state.
    return (!before && !after) || resources.may_contain(before) || resources.may_contain(after);
}
}

