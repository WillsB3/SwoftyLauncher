#include "core/render/postfx/stock_lens_logic.hpp"

#include <cassert>
#include <cstdio>

using namespace render::postfx;

int main()
{
    StockLensRequests requests;
    constexpr When cockpit{1u << COCKPIT, 0};
    constexpr When mounted{(1u << TCAM) | (1u << NOSE), PHOTO};
    auto eligible = [&](unsigned frame, uint32_t serial, When when, uint32_t view, uint32_t flags = 0, bool valid = true) {
        return requests.eligible("first", "lens", frame, serial, when, view, flags, valid);
    };

    requests.set("first", "lens", true);
    requests.set("second", "lens", true);
    requests.set("first", "other", false);
    assert(!eligible(10, 5, cockpit, COCKPIT));

    requests.recorded("first", "lens", 10, 5);
    assert(eligible(10, 5, cockpit, COCKPIT));
    assert(eligible(11, 5, cockpit, COCKPIT, REPLAY | PAUSED));
    assert(!eligible(12, 5, cockpit, COCKPIT));
    assert(!eligible(11, 6, cockpit, COCKPIT));
    assert(!eligible(11, 5, cockpit, COCKPIT, 0, false));
    assert(!eligible(11, 5, cockpit, COCKPIT, MENU));
    assert(!eligible(11, 5, cockpit, COCKPIT, CUTSCENE));
    assert(!eligible(11, 5, cockpit, COCKPIT, SPECTATING));
    assert(!eligible(11, 5, cockpit, COCKPIT, PHOTO));
    assert(!eligible(11, 5, When{}, COCKPIT));
    assert(!eligible(11, 5, mounted, COCKPIT));
    assert(eligible(11, 5, mounted, TCAM));
    assert(eligible(11, 5, mounted, NOSE));
    assert(!eligible(11, 5, When{1u << TRACKSIDE, 0}, TRACKSIDE));
    assert(!eligible(11, 5, When{1u << REVERSE_POD, 0}, REVERSE_POD));
    assert(!eligible(11, 5, When{1u << CHASE_NEAR, 0}, CHASE_NEAR));
    assert(!eligible(11, 5, mounted, 32));

    // A fresh request for a second owner does not inherit the first owner's readiness.
    auto other = [&](unsigned frame, uint32_t serial, When when, uint32_t view) {
        return requests.eligible("second", "lens", frame, serial, when, view, 0, true);
    };
    assert(!other(11, 5, cockpit, COCKPIT));
    requests.recorded("second", "lens", 11, 5);
    requests.set("first", "other", true);
    requests.recorded("first", "other", 11, 5);
    assert(eligible(11, 5, cockpit, COCKPIT) && other(11, 5, cockpit, COCKPIT));
    assert(!eligible(12, 5, cockpit, COCKPIT) && other(12, 5, cockpit, COCKPIT));
    assert(!other(12, 5, mounted, COCKPIT));
    assert(!other(12, 6, cockpit, COCKPIT));

    // Releases are scoped by both owner and pass, and duplicate opt-ins preserve readiness.
    requests.set("first", "lens", false);
    requests.set("first", "lens", false);
    requests.set("second", "lens", true);
    assert(!eligible(11, 5, cockpit, COCKPIT) && other(11, 5, cockpit, COCKPIT));
    assert(requests.eligible("first", "other", 11, 5, cockpit, COCKPIT, 0, true));
    requests.set("second", "lens", false);
    assert(!other(11, 5, cockpit, COCKPIT));
    requests.set("second", "lens", true);
    assert(!other(11, 5, cockpit, COCKPIT));
    assert(requests.eligible("first", "other", 11, 5, cockpit, COCKPIT, 0, true));
    const auto dry = render::StockEffect::dry_screen_splats;
    constexpr When offset{1u << TCAM_OFFSET, 0};
    requests.set("first", "lens", true, dry);
    assert(!requests.eligible("first", "lens", 12, 7, offset, TCAM_OFFSET, 0, true, dry));
    requests.recorded("first", "lens", 12, 7);
    assert(requests.eligible("first", "lens", 12, 7, offset, TCAM_OFFSET, 0, true, dry));
    assert(!requests.eligible("first", "lens", 12, 7, offset, COCKPIT, 0, true, dry));
    assert(!requests.eligible("first", "lens", 13, 8, offset, TCAM_OFFSET, 0, true, dry));
    assert(!eligible(12, 7, cockpit, COCKPIT));
    requests.set("first", "lens", true);
    requests.recorded("first", "lens", 13, 9);
    requests.set("first", "lens", false, dry);
    assert(eligible(13, 9, cockpit, COCKPIT));
    assert(!requests.eligible("first", "lens", 13, 9, offset, TCAM_OFFSET, 0, true, dry));
    puts("Stock lens suppression policy passed.");
}
