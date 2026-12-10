#include <swofty/fake_live.hpp>

#include <cstdio>
#include <cstddef>
#include <vector>

static int failures;
#define CHECK(c)                                                                                                                 \
    do {                                                                                                                         \
        if (!(c)) {                                                                                                              \
            std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c);                                                              \
            failures++;                                                                                                          \
        }                                                                                                                        \
    } while (0)

namespace live = swofty::live;

static int image_getter_calls;
static const SwoftyLiveImages test_images = {1, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr};
static const SwoftyLiveImages *image_getter()
{
    ++image_getter_calls;
    return &test_images;
}

static int weather_getter(SwoftyLiveWeather *out)
{
    *out = {SWOFTY_LIVE_WEATHER_HAVE_TRACK_WETNESS, 0, 0.56f};
    return SWOFTY_ASSET_OK;
}

static void weather_table_versions()
{
    SwoftyLive table{};
    table.weather = weather_getter;
    table.version = 7;
    live::detail::set_table(&table);
    CHECK(!live::weather());
    table.version = 8;
    auto weather = live::weather();
    CHECK(weather && weather->have == SWOFTY_LIVE_WEATHER_HAVE_TRACK_WETNESS && weather->track_wetness == 0.56f);
    table.weather = nullptr;
    CHECK(!live::weather());
    live::detail::set_table(nullptr);
}

static void image_table_versions()
{
    SwoftyLive table{};
    table.images = image_getter;
    for (uint32_t version : {1u, 2u, 3u}) {
        table.version = version;
        live::detail::set_table(&table);
        CHECK(!live::images() && image_getter_calls == 0);
    }
    table.version = 4;
    CHECK(live::images() == &test_images && image_getter_calls == 1);
    table.images = nullptr;
    CHECK(!live::images() && image_getter_calls == 1);
    live::detail::set_table(nullptr);
}

static void tyre_table_versions()
{
    swofty::fake::Live fake;
    auto &car = fake.add_car(0, 1);
    car.have |= SWOFTY_LIVE_HAVE_TYRE;
    fake.set_tyre_icon_texture(0, "#overrides.tyre_allocation.key_icons.Soft");
    fake.install();
    for (uint32_t version : {1u, 2u, 3u, 4u}) {
        fake.set_table_version(version);
        CHECK(!live::tyre_icon_texture(0));
    }
    fake.set_table_version(5);
    CHECK(live::tyre_icon_texture(0) == std::string("#overrides.tyre_allocation.key_icons.Soft"));
    CHECK(!live::tyre_icon_texture(1) && !live::tyre_icon_texture(40));
    car.have &= ~SWOFTY_LIVE_HAVE_TYRE;
    CHECK(!live::tyre_icon_texture(0));
    // A real v4 allocation ends at images: the wrapper must not read its tail.
    struct V4 {
        uint32_t version;
        unsigned char tail[offsetof(SwoftyLive, tyre_icon_texture) - sizeof(uint32_t)];
    } old{};
    old.version = 4;
    live::detail::set_table(reinterpret_cast<const SwoftyLive *>(&old));
    CHECK(!live::tyre_icon_texture(0));
    live::detail::set_table(nullptr);
}

static void car_detail_versions()
{
    swofty::fake::Live fake;
    auto &car = fake.add_car(3, 1);
    car.have |= SWOFTY_LIVE_HAVE_GRID | SWOFTY_LIVE_HAVE_LAP_TIMES | SWOFTY_LIVE_HAVE_TYRE_WEAR;
    auto &d = fake.detail(3);
    d.grid_position = 7;
    d.last_lap_ms = 91250;
    d.best_lap_ms = 90500;
    d.best_lap_number = 4;
    d.tyre_wear[2] = 12.5f;
    fake.install();
    for (uint32_t version : {1u, 2u, 3u, 4u, 5u}) {
        fake.set_table_version(version);
        CHECK(!live::car_detail(3));
    }
    fake.set_table_version(6);
    auto got = live::car_detail(3);
    CHECK(got && got->vehicle == 3 && got->version == SWOFTY_LIVE_VERSION && got->size == sizeof(SwoftyLiveCarDetail));
    CHECK(got && live::grid_position(*got) == 7 && live::best_lap_ms(*got) == 90500u && live::last_lap_ms(*got) == 91250u);
    CHECK(got && got->best_lap_number == 4 && got->tyre_wear[2] == 12.5f && live::has(*got, SWOFTY_LIVE_HAVE_TYRE_WEAR));
    CHECK(!live::car_detail(4) && !live::car_detail(40));
    car.have &= ~(SWOFTY_LIVE_HAVE_GRID | SWOFTY_LIVE_HAVE_LAP_TIMES);
    got = live::car_detail(3);
    CHECK(got && !live::grid_position(*got) && !live::best_lap_ms(*got) && !live::last_lap_ms(*got));
    car.have |= SWOFTY_LIVE_HAVE_LAP_TIMES;
    d.best_lap_ms = 0;
    got = live::car_detail(3);
    CHECK(got && !live::best_lap_ms(*got) && live::last_lap_ms(*got) == 91250u);
    // A real v5 allocation ends at tyre_icon_texture: the wrapper must not read its tail.
    struct V5 {
        uint32_t version;
        unsigned char tail[offsetof(SwoftyLive, car_detail) - sizeof(uint32_t)];
    } old{};
    old.version = 5;
    live::detail::set_table(reinterpret_cast<const SwoftyLive *>(&old));
    CHECK(!live::car_detail(3));
    live::detail::set_table(nullptr);
}

static SwoftyLiveTurn turn(int number, float apex)
{
    SwoftyLiveTurn t{};
    t.version = SWOFTY_LIVE_VERSION;
    t.size = sizeof t;
    t.number = number;
    t.apex_lap_m = apex;
    t.source = SWOFTY_LIVE_TURN_OFFICIAL;
    std::snprintf(t.label, sizeof t.label, "%d", number);
    return t;
}

static void portraits()
{
    static_assert(offsetof(SwoftyLive, driver_portrait) == offsetof(SwoftyLive, car_detail) + sizeof(void *));
    static_assert(offsetof(SwoftyLiveImages, start_portraits) == offsetof(SwoftyLiveImages, clear) + sizeof(void *));
    static_assert(offsetof(SwoftyLiveImages, image_full) == offsetof(SwoftyLiveImages, start_portraits) + sizeof(void *));
    CHECK(!live::start_portraits() && !live::driver_portrait(3) && !live::portrait_image("eaid://game_rtt_tex_0012"));
    swofty::fake::Live fake;
    fake.add_car(3, 1);
    fake.add_car(4, 2);
    fake.set_driver_portrait(3, "eaid://game_rtt_tex_0012");
    std::vector<uint8_t> pixels(600 * 800 * 4, 7);
    pixels[5] = 9;
    fake.set_image("eaid://game_rtt_tex_0012", 600, 800, pixels);
    fake.install();
    CHECK(live::start_portraits() && fake.portraits_started());
    CHECK(live::driver_portrait(3) == std::string("eaid://game_rtt_tex_0012"));
    CHECK(!live::driver_portrait(4) && !live::driver_portrait(5) && !live::driver_portrait(99));
    auto image = live::driver_portrait_image(3);
    CHECK(image && image->width == 600 && image->height == 800 && image->rgba == pixels && image->revision);
    CHECK(!live::driver_portrait_image(4) && !live::portrait_image("eaid://game_rtt_tex_0013"));
    uint8_t small[16384];
    uint32_t w = 0, h = 0;
    uint64_t r = 0;
    CHECK(live::images()->image_full("eaid://game_rtt_tex_0012", small, sizeof small, &w, &h, &r) == SWOFTY_ASSET_INVALID &&
          w == 600 && h == 800);
    fake.set_table_version(6);
    CHECK(!live::driver_portrait(3) && live::portrait_image("eaid://game_rtt_tex_0012"));
    fake.set_table_version(SWOFTY_LIVE_VERSION);
    fake.set_images_version(1);
    CHECK(!live::start_portraits() && !live::portrait_image("eaid://game_rtt_tex_0012") && live::driver_portrait(3));
}

int main()
{
    portraits();
    weather_table_versions();
    image_table_versions();
    tyre_table_versions();
    car_detail_versions();
    CHECK(!live::available() && !live::session() && !live::car(0) && !live::subject() && live::order().ids.empty());

    {
        swofty::fake::Live fake;
        fake.session().type = 15;
        auto &a = fake.add_car(0, 2);
        a.have |= SWOFTY_LIVE_HAVE_SPEED | SWOFTY_LIVE_HAVE_ERS_STORE | SWOFTY_LIVE_HAVE_PROGRESS | SWOFTY_LIVE_HAVE_GAP_AHEAD;
        a.speed = 80.f;
        a.ers_store = 1e6f;
        a.ers_capacity = 4e6f;
        a.lap_m = 400.f;
        a.gap_ahead_ms = 950;
        auto &b = fake.add_car(1, 1);
        fake.add_car(2, 3).pit_state = 4;
        fake.set_order({1, 0, 2});
        fake.set_player(0);
        fake.set_turns({turn(1, 500.f), turn(2, 1200.f)});
        fake.set_badge(1, "ferrari_2026");
        fake.set_driver_name(1, "Charles Leclerc");
        fake.install();
        (void)b;

        CHECK(live::available());
        auto s = live::session();
        CHECK(s && s->type == 15 && s->cars == 3 && s->player == 0 && s->subject == 0);
        auto c = live::car(0);
        CHECK(c && c->position == 2 && *live::speed_kmh(*c) == 80.f * 3.6f && *live::ers_fraction(*c) == 0.25f);
        CHECK(live::gap_ahead_ms(*c) == 950 && !live::gap_leader_ms(*c));
        CHECK(live::is_player(*c) && live::player() && live::player()->vehicle == 0 && !live::watched());
        CHECK(live::subject() && live::subject()->vehicle == 0);
        CHECK(!live::car(9) && !live::car(40));
        auto t = live::turn(*c);
        CHECK(t && t->number == 1 && t->distance_ahead_m == 100.f);
        CHECK(live::track_turns().size() == 2);
        CHECK(live::team_badge(1) == std::string("ferrari_2026") && !live::team_badge(0));
        CHECK(live::driver_name(1) == std::string("Charles Leclerc") && !live::driver_name(0));
        CHECK(live::team_badge_texture(1) == std::string("#overrides.osd.timing_tower.team_badges_hud.ferrari_2026"));
        fake.set_badge_texture(2, "eaid://ui_package/art/textures/render_badge_ePreLoaded 7");
        CHECK(live::team_badge_texture(2) == std::string("eaid://ui_package/art/textures/render_badge_ePreLoaded 7"));
        CHECK(!live::team_badge(2) && !live::team_badge_texture(0));
        fake.set_table_version(2);
        CHECK(!live::team_badge_texture(1) && live::driver_name(1) && live::team_badge(1));
        fake.set_table_version(1);
        CHECK(!live::driver_name(1) && !live::team_badge_texture(1) && live::team_badge(1));
        fake.set_table_version(SWOFTY_LIVE_VERSION);
        auto o = live::order();
        CHECK(o.ids.size() == 3 && o.player_rank == 1 && o.ahead(0) && o.ahead(0)->vehicle == 1);
        CHECK(o.ahead(1) && o.ahead(1)->vehicle == 0 && !o.behind(2) && o.behind(1)->vehicle == 0);
        CHECK(live::in_pit(*live::car(2)) == false);
        fake.car(2).have |= SWOFTY_LIVE_HAVE_PIT;
        CHECK(live::in_pit(*live::car(2)));
        CHECK(!live::pit_status(*live::car(2)) && !live::pit_stops(*live::car(2)));
        fake.car(2).have |= SWOFTY_LIVE_HAVE_PIT_LANE;
        fake.car(2).pit_status = 2;
        fake.car(2).pit_stops = 3;
        CHECK(live::pit_status(*live::car(2)) == 2 && live::pit_stops(*live::car(2)) == 3);
        auto f0 = live::frame();
        fake.advance();
        CHECK(f0 && live::frame() && *live::frame() == *f0 + 1);
        fake.set_watched(2);
        CHECK(live::watched() && live::watched()->vehicle == 2 && live::subject()->vehicle == 2);
        fake.set_available(false);
        CHECK(!live::session() && !live::car(0));
    }
    CHECK(!live::available());
    if (failures)
        return 1;
    std::printf("live sdk ok\n");
    return 0;
}
