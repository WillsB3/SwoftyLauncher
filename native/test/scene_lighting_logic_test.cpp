#include "core/render/d3d12/scene_lighting_logic.hpp"
#include "core/render/d3d12/scene_lighting_descriptor_slots.hpp"
#include "core/render/d3d12/scene_lighting_address_filter.hpp"
#include <map>
#include <random>
#include <cassert>
#include <iostream>
#include <vector>

using namespace render::d3d12::scene_lighting;
struct Source {
    Camera camera;
    uintptr_t exposure;
    uintptr_t volume;
    uintptr_t probes;
    uintptr_t exposure_identity() const { return exposure; }
    bool same_scene(const Source &other) const
    {
        return camera.same_view(other.camera) && exposure == other.exposure &&
               (!volume || !other.volume || volume == other.volume) && (!probes || !other.probes || probes == other.probes);
    }
    void merge(Source other)
    {
        if (!volume)
            volume = other.volume;
        if (!probes)
            probes = other.probes;
    }
};
struct TestDescriptor {
    DescriptorValue value;
    int payload;
    bool operator==(const TestDescriptor &) const = default;
    DescriptorValue slot_value() const { return value; }
    static TestDescriptor from_value(DescriptorValue value) { return {value, 0}; }
};

void test_descriptor_presence()
{
    std::array<DescriptorSlot, 8> slots{};
    const auto camera = cbv_value(4096, 5888);
    const auto grid = cbv_value(8192, 256);
    assert(cbv_address(camera) == 4096 && cbv_size(camera) == 5888);
    assert(cbv_address(grid) == 8192 && cbv_size(grid) == 256);
    assert(cbv_value(4096, 64) == empty_slot && cbv_value(4097, 256) == sparse_slot);
    assert(replace_direct(&slots[0], camera) && replace_direct(&slots[1], grid));
    assert(copy_direct(&slots[1], &slots[0], 2, true));
    assert(slots[1] == camera && slots[2] == grid);
    assert(!copy_direct(nullptr, &slots[0], 1, false));
    std::map<uintptr_t, TestDescriptor> descriptors;
    slots[2].store(sparse_slot);
    descriptors.emplace(116, TestDescriptor{sparse_slot, 9});
    assert(!copy_direct(&slots[1], &slots[0], 3, true));
    copy_tracked_descriptors(descriptors, 108, 100, 3, 8, &slots[1], &slots[0]);
    assert(slots[1] == camera && slots[2] == camera && slots[3] == sparse_slot);
    assert(!descriptors.contains(116) && descriptors.at(124).payload == 9);
    assert(!replace_direct(&slots[3], empty_slot));
    copy_tracked_descriptors(descriptors, 124, 132, 1, 8, &slots[3], &slots[4]);
    assert(slots[3] == empty_slot && !descriptors.contains(124));
    // Transfer in both directions across an unknown heap, preserving a sparse
    // texture view and the full constant-buffer address and size.
    copy_tracked_descriptors(descriptors, 200, 108, 1, 8, nullptr, &slots[1]);
    assert(descriptors.at(200).value == camera);
    copy_tracked_descriptors(descriptors, 116, 200, 1, 8, &slots[2], nullptr);
    assert(slots[2] == camera && !descriptors.contains(116));
    descriptors.emplace(208, TestDescriptor{sparse_slot, 11});
    copy_tracked_descriptors(descriptors, 116, 200, 2, 8, &slots[2], nullptr);
    assert(slots[2] == camera && slots[3] == sparse_slot && descriptors.at(124).payload == 11);
    copy_tracked_descriptors(descriptors, 300, 116, 2, 8, nullptr, &slots[2]);
    assert(descriptors.at(300).value == camera && descriptors.at(308).payload == 11);
}

void test_descriptor_slot_sequences()
{
    constexpr unsigned size = 16;
    constexpr uintptr_t stride = 8;
    std::array<DescriptorSlot, size> known{};
    std::array<std::optional<TestDescriptor>, size * 2> expected{};
    std::map<uintptr_t, TestDescriptor> descriptors;
    std::mt19937 random(20261220);
    const auto address = [](unsigned index) { return 1000 + uintptr_t(index) * stride; };
    const auto slot = [&](unsigned index) -> DescriptorSlot * { return index < size ? &known[index] : nullptr; };
    for (unsigned step = 0; step < 2000; ++step) {
        const unsigned dst = random() % expected.size();
        if (random() % 2 == 0) {
            const unsigned kind = random() % 4;
            std::optional<TestDescriptor> descriptor;
            if (kind == 1 || kind == 2)
                descriptor = TestDescriptor{cbv_value((uint64_t(step) + 1) * 256, kind == 1 ? 5888 : 256), 0};
            else if (kind == 3)
                descriptor = TestDescriptor{sparse_slot, int(step)};
            expected[dst] = descriptor;
            if (!replace_direct(slot(dst), descriptor ? descriptor->slot_value() : empty_slot))
                store_tracked_descriptor(descriptors, address(dst), slot(dst), descriptor);
        } else {
            const unsigned src = random() % expected.size();
            const unsigned length = 1 + random() % std::min(size - dst % size, size - src % size);
            const std::vector<std::optional<TestDescriptor>> snapshot(expected.begin() + src, expected.begin() + src + length);
            std::copy(snapshot.begin(), snapshot.end(), expected.begin() + dst);
            if (!copy_direct(slot(dst), slot(src), length, dst > src))
                copy_tracked_descriptors(descriptors, address(dst), address(src), length, stride, slot(dst), slot(src));
        }
        for (unsigned i = 0; i < expected.size(); ++i) {
            assert(descriptor_at(descriptors, address(i), slot(i)) == expected[i]);
            assert(descriptors.contains(address(i)) == (expected[i] && (!slot(i) || expected[i]->value == sparse_slot)));
        }
    }
}

void test_address_filter()
{
    AddressMembershipFilter views, resources, lists;
    assert(!views.may_contain(4096) && !views.may_contain(0));
    assert(may_affect_alias(resources, 0, 0));
    assert(!may_affect_alias(resources, 4096, 8192));
    resources.insert(8192);
    assert(may_affect_alias(resources, 8192, 0));
    assert(may_affect_alias(resources, 0, 8192));
    lists.insert(4096);
    views.insert(16384);
    assert(lists.may_contain(4096) && !resources.may_contain(4096));
    // Collisions and address reuse must never remove a previously observed key.
    for (uintptr_t i = 1; i <= 10000; ++i)
        resources.insert(i * 256);
    for (uintptr_t i = 1; i <= 10000; ++i)
        assert(resources.may_contain(i * 256));
    assert(resources.may_contain(8192) && views.may_contain(16384));
}

int main()
{
    test_address_filter();
    test_descriptor_presence();
    test_descriptor_slot_sequences();
    // Captured root signatures 17498 and 21331, reconstituted from PIX C++.
    // Primary material CBV4 is parameter 2 offset 0; CBV9 is offset 5;
    // t39 is parameter 2 offset 29, t48 offset 38, t26 offset 16, t81 offset 71.
    const std::vector<Range> forward{
        {1, 0, 1, 2, 2, 0}, {1, 2, 0, 20, 0, 0}, {2, 0, 4, 10, 2, 0}, {2, 10, 20, 70, 0, 0}, {4, 0, 100, 2, 0, 0}};
    const std::vector<Range> tone{{0, 0, 0, 6, 2, 0}, {0, 6, 0, 20, 0, 0}, {2, 0, 37, 3, 0, 0}, {2, 3, 61, 25, 0, 0}};
    auto cb4 = resolve(forward, 2, 4);
    assert(cb4 && cb4->table == 2 && cb4->offset == 0);
    auto cb9 = resolve(forward, 2, 9);
    assert(cb9 && cb9->table == 2 && cb9->offset == 5);
    auto exposure = resolve(forward, 0, 39);
    assert(exposure && exposure->offset == 29);
    auto volume = resolve(forward, 0, 48);
    assert(volume && volume->offset == 38);
    auto cube = resolve(forward, 0, 26);
    assert(cube && cube->offset == 16);
    auto probe = resolve(forward, 0, 81);
    assert(probe && probe->offset == 71);
    auto tone_exposure = resolve(tone, 0, 39);
    assert(tone_exposure && tone_exposure->table == 2 && tone_exposure->offset == 2);
    assert(!resolve(forward, 0, 39, 1));
    auto ambiguous = forward;
    ambiguous.push_back({0, 0, 39, 1, 0, 0});
    assert(!resolve(ambiguous, 0, 39));
    Camera camera{{.98513216f, -.00000965f, .17179815f, 0, .01040222f, .99816859f, -.05959283f, 0, -.17148295f, .06049390f,
                   .98332804f, 0, -509.629547f, 5.043258f, -637.333313f, 1},
                  {-509.629547f, 5.0432558f, -637.333374f}};
    assert(camera.valid());
    Source main{camera, 5621, 5805, 9803}; // exact captured source IDs, not runtime selectors
    Timeline<Source> timeline;
    assert(!timeline.take());
    timeline.forward(main);
    timeline.tonemap(camera, 5621);
    assert(timeline.take()->same_scene(main));
    assert(!timeline.take());
    timeline.forward(main);
    timeline.tonemap(camera, 5614);
    assert(!timeline.take());
    auto other = camera;
    other.position[0] += 1;
    timeline.forward(main);
    timeline.tonemap(other, 5621);
    assert(!timeline.take());
    timeline.forward(main);
    timeline.unknown_forward();
    timeline.tonemap(camera, 5621);
    assert(!timeline.take());
    auto invalid = camera;
    invalid.position[0] = NAN;
    timeline.forward(main);
    timeline.tonemap(invalid, 5621);
    assert(!timeline.take());
    timeline.forward(main);
    timeline.tonemap(camera, 5621);
    timeline.forward(main);
    assert(!timeline.take());
    timeline.forward(main);
    timeline.tonemap(camera, 5621);
    timeline.tonemap(camera, 5621);
    assert(!timeline.take());
    timeline.forward(main);
    auto changed = main;
    changed.volume = 1;
    timeline.forward(changed);
    timeline.tonemap(camera, 5621);
    assert(!timeline.take());
    // PIX primary draws 2500 and 2503 bind complementary diffuse inputs.
    timeline.forward(Source{camera, 5621, 0, 9803});
    timeline.forward(Source{camera, 5621, 5805, 0});
    timeline.tonemap(camera, 5621);
    const auto merged = timeline.take();
    assert(merged && merged->volume == 5805 && merged->probes == 9803);
    timeline.forward(Source{camera, 5621, 0, 9803});
    timeline.forward(Source{other, 5621, 5805, 0});
    timeline.tonemap(camera, 5621);
    assert(!timeline.take());
    std::cout << "Captured root tables and scene ownership cases passed\n";
}
