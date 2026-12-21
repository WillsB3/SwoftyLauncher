#include "core/render/d3d12/scene_lighting_logic.hpp"
#include "core/render/d3d12/scene_lighting_address_filter.hpp"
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
