// Windows test. Link with src/core/render/postfx/back_buffer_views.cpp.
#include "core/render/postfx/back_buffer_views.hpp"

#include <array>
#include <cstdio>
#include <cstdlib>

using namespace render::postfx;

static void check(bool condition, const char *message)
{
    if (!condition) {
        std::fprintf(stderr, "%s\n", message);
        std::exit(1);
    }
}

int main()
{
    BackBufferViews views;
    ResourceWatch watched;
    std::array<std::uintptr_t, 80> resources{};
    auto back = [&](size_t i) { return reinterpret_cast<ID3D12Resource *>(&resources[i]); };

    // Descriptors can be assigned before naming, then overwritten before a resource is named.
    views.created(back(0), {100}, watched);
    views.created(back(1), {100}, watched);
    views.named(back(0));
    check(!views.bound(100), "naming a displaced resource pinned a stale view");
    views.named(back(1));
    check(views.bound(100) == back(1), "naming the current resource did not pin its view");

    // Overwriting a pinned descriptor clears its entry. A full set also accepts the most recently
    // registered view when a retired heap's descriptors were never explicitly overwritten.
    for (size_t i = 2; i < resources.size(); ++i) {
        watched.watch(back(i), W_BACK);
        views.created(back(i), {200 + i}, watched);
        check(views.bound(200 + i) == back(i), "a new backbuffer view was lost after descriptor churn");
    }
    views.created(nullptr, {200 + resources.size() - 1}, watched);
    check(!views.bound(200 + resources.size() - 1), "an overwritten descriptor kept its old target");
    check(views.bound(200 + resources.size() - 2) == back(resources.size() - 2),
          "clearing one view disturbed a different backbuffer");
    views.created(back(2), {1000}, watched);
    views.created(back(3), {1024}, watched);
    views.created(back(4), {1048}, watched);
    views.invalidate(1000, 24, 2);
    views.named(back(2));
    check(!views.bound(1000) && !views.bound(1024), "an RTV copy left stale views in the destination range");
    check(views.bound(1048) == back(4), "an RTV copy cleared a view outside the destination range");
    check(!views.live(back(4), views.binding(1048).lifetime), "a cached identity alone proved resource lifetime");
    std::puts("postfx backbuffer views: ok");
}
