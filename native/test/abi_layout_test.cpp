// Host unit test of the live car ABI: SwoftyLiveCar's size, alignment and every field's offset, as addons built
// against an earlier swofty_api.h read them. A field added in the reserved space must leave all of these unchanged;
// the new fields' offsets are listed after the frozen ones. Also the pit lane reads over those fields
// (swofty/systems/pitlane.hpp).
#include <swofty_api.h>
#include <swofty/systems/pitlane.hpp>

#include <cstddef>
#include <cstdio>
#include <string>

static int fails;

static void expect(bool ok, const std::string &what)
{
    printf("%s: %s\n", ok ? "ok  " : "FAIL", what.c_str());
    fails += !ok;
}

#define FROZEN                                                                                                                   \
    X(version, 0)                                                                                                                \
    X(size, 4)                                                                                                                   \
    X(have, 8)                                                                                                                   \
    X(vehicle, 16)                                                                                                               \
    X(participant, 20)                                                                                                           \
    X(flags, 24)                                                                                                                 \
    X(ers_class, 25)                                                                                                             \
    X(pad, 26)                                                                                                                   \
    X(speed, 28)                                                                                                                 \
    X(rpm, 32)                                                                                                                   \
    X(rpm_limit, 36)                                                                                                             \
    X(gear, 40)                                                                                                                  \
    X(throttle, 44)                                                                                                              \
    X(brake, 48)                                                                                                                 \
    X(clutch, 52)                                                                                                                \
    X(steer, 56)                                                                                                                 \
    X(g_lat, 60)                                                                                                                 \
    X(g_long, 64)                                                                                                                \
    X(world_pos, 68)                                                                                                             \
    X(world_vel, 80)                                                                                                             \
    X(ers_store, 92)                                                                                                             \
    X(ers_capacity, 96)                                                                                                          \
    X(ers_deploy, 100)                                                                                                           \
    X(ers_harvest_k, 104)                                                                                                        \
    X(ers_harvest_h, 108)                                                                                                        \
    X(ers_max_deploy, 112)                                                                                                       \
    X(ers_harvested_lap, 116)                                                                                                    \
    X(ers_deployed_lap, 120)                                                                                                     \
    X(ers_harvest_limit_lap, 124)                                                                                                \
    X(ers_mode, 128)                                                                                                             \
    X(lap, 132)                                                                                                                  \
    X(lap_m, 136)                                                                                                                \
    X(total_m, 140)                                                                                                              \
    X(position, 144)                                                                                                             \
    X(result_status, 148)                                                                                                        \
    X(pit_state, 149)                                                                                                            \
    X(tyre_visual, 150)                                                                                                          \
    X(tyre_actual, 151)                                                                                                          \
    X(time_penalty_s, 152)                                                                                                       \
    X(gap_leader_ms, 156)                                                                                                        \
    X(gap_ahead_ms, 160)                                                                                                         \
    X(drive_through, 164)                                                                                                        \
    X(stop_go, 165)                                                                                                              \
    X(warnings, 166)                                                                                                             \
    X(track_limit_warnings, 167)                                                                                                 \
    X(tyre_letter, 168)                                                                                                          \
    X(sector, 169)                                                                                                               \
    X(drs, 170)                                                                                                                  \
    X(pad2, 171)                                                                                                                 \
    X(pit_status, 172)                                                                                                           \
    X(pit_stops, 173)                                                                                                            \
    X(pad3, 174)

#define ADDED                                                                                                                    \
    X(garage, 176)                                                                                                               \
    X(pit_box, 177)                                                                                                              \
    X(pad4, 178)                                                                                                                 \
    X(tyre_damage, 180)                                                                                                          \
    X(tyre_deflation, 184)                                                                                                       \
    X(surface, 200)

static_assert(sizeof(SwoftyLiveCar) == 208 && alignof(SwoftyLiveCar) == 8);
#define X(f, at) static_assert(offsetof(SwoftyLiveCar, f) == (at), #f);
FROZEN
ADDED
#undef X

// SwoftyLiveSession keeps its size; version 6 takes the first two reserved words.
static_assert(sizeof(SwoftyLiveSession) == 440 && offsetof(SwoftyLiveSession, on_track) == 404);
static_assert(offsetof(SwoftyLiveSession, time_left_s) == 408 && offsetof(SwoftyLiveSession, total_laps) == 412);
// The broadcast fields take the next four.
static_assert(offsetof(SwoftyLiveSession, duration_s) == 416 && offsetof(SwoftyLiveSession, fastest_lap_ms) == 420 &&
              offsetof(SwoftyLiveSession, fastest_lap_vehicle) == 424 && offsetof(SwoftyLiveSession, safety_car_phase) == 425 &&
              offsetof(SwoftyLiveSession, drs_enabled) == 426 && offsetof(SwoftyLiveSession, drs_reason) == 427 &&
              offsetof(SwoftyLiveSession, pit_window_ideal_lap) == 428 &&
              offsetof(SwoftyLiveSession, pit_window_latest_lap) == 429 &&
              offsetof(SwoftyLiveSession, pit_rejoin_position) == 430 && offsetof(SwoftyLiveSession, start_lights) == 431 &&
              offsetof(SwoftyLiveSession, hud_visible) == 432 && offsetof(SwoftyLiveSession, hud_hidden_by) == 433 &&
              offsetof(SwoftyLiveSession, mfd_panel) == 434 && offsetof(SwoftyLiveSession, camera) == 435 &&
              offsetof(SwoftyLiveSession, suggested_gear) == 436 && offsetof(SwoftyLiveSession, pad3) == 437);

// SwoftyLiveCarDetail (table version 6).
#define DETAIL                                                                                                                   \
    X(version, 0)                                                                                                                \
    X(size, 4)                                                                                                                   \
    X(have, 8)                                                                                                                   \
    X(vehicle, 16)                                                                                                               \
    X(grid_position, 20)                                                                                                         \
    X(tyre_age_laps, 21)                                                                                                         \
    X(tyre_stint_laps, 22)                                                                                                       \
    X(lap_flags, 23)                                                                                                             \
    X(tyre_wear, 24)                                                                                                             \
    X(laps_completed, 40)                                                                                                        \
    X(current_lap_ms, 44)                                                                                                        \
    X(current_sector_ms, 48)                                                                                                     \
    X(last_lap_ms, 56)                                                                                                           \
    X(last_sector_ms, 60)                                                                                                        \
    X(best_lap_ms, 72)                                                                                                           \
    X(best_lap_number, 76)                                                                                                       \
    X(best_sector_ms, 80)                                                                                                        \
    X(drs_allowed, 92)                                                                                                           \
    X(pit_limiter, 93)                                                                                                           \
    X(fia_flag, 94)                                                                                                              \
    X(driver_status, 95)                                                                                                         \
    X(drs_distance_m, 96)                                                                                                        \
    X(pit_lane_timer_active, 100)                                                                                                \
    X(race_number, 101)                                                                                                          \
    X(team_id, 102)                                                                                                              \
    X(pit_lane_ms, 104)                                                                                                          \
    X(pit_stop_ms, 108)                                                                                                          \
    X(team_colour, 112)                                                                                                          \
    X(driver_id, 116)                                                                                                            \
    X(personal_best_sector_ms, 120)                                                                                              \
    X(safety_car_delta_s, 132)                                                                                                   \
    X(reserved, 136)
static_assert(sizeof(SwoftyLiveCarDetail) == 160 && alignof(SwoftyLiveCarDetail) == 8);
#define X(f, at) static_assert(offsetof(SwoftyLiveCarDetail, f) == (at), #f);
DETAIL
#undef X

// The table only grows: car_detail follows tyre_icon_texture.
static_assert(offsetof(SwoftyLive, car_detail) == offsetof(SwoftyLive, tyre_icon_texture) + sizeof(void *));
static_assert(offsetof(SwoftyLive, weather) == offsetof(SwoftyLive, driver_portrait) + sizeof(void *));
static_assert(sizeof(SwoftyLiveWeather) == 12 && offsetof(SwoftyLiveWeather, rainfall) == 4 &&
              offsetof(SwoftyLiveWeather, track_wetness) == 8);

// SwoftyStandingsSeason and SwoftyStandingsRow (SwoftyCoreStandings, table version 1; 2 adds points_system).
#define STANDINGS_SEASON                                                                                                         \
    X(seq, 0)                                                                                                                    \
    X(mode, 8)                                                                                                                   \
    X(year, 12)                                                                                                                  \
    X(season_index, 16)                                                                                                          \
    X(round, 20)                                                                                                                 \
    X(rounds, 24)                                                                                                                \
    X(scored, 28)                                                                                                                \
    X(raced, 32)                                                                                                                 \
    X(flags, 36)                                                                                                                 \
    X(drivers, 40)                                                                                                               \
    X(constructors, 44)                                                                                                          \
    X(reserved, 48)
static_assert(sizeof(SwoftyStandingsSeason) == 64 && alignof(SwoftyStandingsSeason) == 8);
#define X(f, at) static_assert(offsetof(SwoftyStandingsSeason, f) == (at), #f);
STANDINGS_SEASON
#undef X
#define STANDINGS_ROW                                                                                                            \
    X(driver, 0)                                                                                                                 \
    X(team, 4)                                                                                                                   \
    X(position, 8)                                                                                                               \
    X(points, 12)                                                                                                                \
    X(wins, 16)                                                                                                                  \
    X(podiums, 20)                                                                                                               \
    X(race_number, 24)                                                                                                           \
    X(flags, 25)                                                                                                                 \
    X(round_points, 28)                                                                                                          \
    X(reserved, 156)
static_assert(sizeof(SwoftyStandingsRow) == 160 && alignof(SwoftyStandingsRow) == 4 && SWOFTY_STANDINGS_MAX_ROUNDS == 32);
#define X(f, at) static_assert(offsetof(SwoftyStandingsRow, f) == (at), #f);
STANDINGS_ROW
#undef X
static_assert(offsetof(SwoftyStandings, constructors) == 4 * sizeof(void *) && SWOFTY_STANDINGS_VERSION == 2);
static_assert(offsetof(SwoftyStandings, points_system) == 5 * sizeof(void *));

// SwoftyPointsSystem (SwoftyStandings::points_system, table version 2).
#define POINTS_SYSTEM                                                                                                            \
    X(source, 0)                                                                                                                 \
    X(preset, 4)                                                                                                                 \
    X(race_count, 8)                                                                                                             \
    X(sprint_count, 12)                                                                                                          \
    X(fastest_lap_bonus, 16)                                                                                                     \
    X(fastest_lap_limit, 20)                                                                                                     \
    X(reserved, 24)                                                                                                              \
    X(race, 32)                                                                                                                  \
    X(sprint, 160)                                                                                                               \
    X(box, 288)
static_assert(sizeof(SwoftyPointsSystem) == 352 && alignof(SwoftyPointsSystem) == 4 && SWOFTY_POINTS_MAX_PLACES == 32 &&
              SWOFTY_POINTS_BOX_MAX == 64);
#define X(f, at) static_assert(offsetof(SwoftyPointsSystem, f) == (at), #f);
POINTS_SYSTEM
#undef X

// SwoftyMyTeamInfo and SwoftyMyTeam (SwoftyCoreMyTeam, table version 2).
#define MY_TEAM_INFO                                                                                                             \
    X(size, 0)                                                                                                                   \
    X(team_stat, 4)                                                                                                              \
    X(team_kind, 8)                                                                                                              \
    X(vehicle_stat, 12)                                                                                                          \
    X(vehicle_kind, 16)                                                                                                          \
    X(flags, 20)                                                                                                                 \
    X(data_group, 24)                                                                                                            \
    X(team_label, 88)                                                                                                            \
    X(team_name, 152)
static_assert(sizeof(SwoftyMyTeamInfo) == 216 && alignof(SwoftyMyTeamInfo) == 4);
#define X(f, at) static_assert(offsetof(SwoftyMyTeamInfo, f) == (at), #f);
MY_TEAM_INFO
#undef X
#define MY_TEAM_TABLE                                                                                                            \
    X(version, 0)                                                                                                                \
    X(available, 8)                                                                                                              \
    X(team, 16)                                                                                                                  \
    X(grid_teams, 24)                                                                                                            \
    X(adopt, 32)                                                                                                                 \
    X(adoption, 40)                                                                                                              \
    X(clear_adoption, 48)                                                                                                        \
    X(pick_team, 56)                                                                                                             \
    X(hide_setup_tile, 64)                                                                                                       \
    X(cash, 72)                                                                                                                  \
    X(add_cash, 80)                                                                                                              \
    X(resource_points, 88)                                                                                                       \
    X(add_resource_points, 96)                                                                                                   \
    X(facilities, 104)                                                                                                           \
    X(set_facility, 112)                                                                                                         \
    X(renown, 120)                                                                                                               \
    X(add_renown, 128)                                                                                                           \
    X(add_sponsor_loyalty, 136)                                                                                                  \
    X(snapshot, 144)                                                                                                             \
    X(skip_setup_question, 152)                                                                                                  \
    X(setup_text, 160)                                                                                                           \
    X(switch_team, 168)                                                                                                          \
    X(offers, 176)
static_assert(sizeof(SwoftyMyTeam) == 184 && alignof(SwoftyMyTeam) == 8 && SWOFTY_MY_TEAM_VERSION == 2 &&
              SWOFTY_MY_TEAM_EXISTING == 1 && SWOFTY_MY_TEAM_RELEASE_OLD == 1);
#define X(f, at) static_assert(offsetof(SwoftyMyTeam, f) == (at), #f);
MY_TEAM_TABLE
#undef X

// SwoftyWizardChoice and SwoftyCareerWizardChoices (SwoftyCoreCareerWizardChoices, table version 1).
#define WIZARD_CHOICE                                                                                                            \
    X(size, 0)                                                                                                                   \
    X(step, 4)                                                                                                                   \
    X(option, 8)                                                                                                                 \
    X(next_step, 12)                                                                                                             \
    X(group, 16)                                                                                                                 \
    X(id, 24)                                                                                                                    \
    X(title, 32)                                                                                                                 \
    X(description, 40)                                                                                                           \
    X(chosen, 48)                                                                                                                \
    X(route, 56)                                                                                                                 \
    X(needs_option, 64)
static_assert(sizeof(SwoftyWizardChoice) == 72 && alignof(SwoftyWizardChoice) == 8);
#define X(f, at) static_assert(offsetof(SwoftyWizardChoice, f) == (at), #f);
WIZARD_CHOICE
#undef X
#define WIZARD_CHOICES_TABLE                                                                                                     \
    X(version, 0)                                                                                                                \
    X(available, 8)                                                                                                              \
    X(add, 16)                                                                                                                   \
    X(remove, 24)                                                                                                                \
    X(picked, 32)                                                                                                                \
    X(chosen_text, 40)                                                                                                           \
    X(step_route, 48)
static_assert(sizeof(SwoftyCareerWizardChoices) == 56 && alignof(SwoftyCareerWizardChoices) == 8 &&
              SWOFTY_CAREER_WIZARD_CHOICES_VERSION == 1);
#define X(f, at) static_assert(offsetof(SwoftyCareerWizardChoices, f) == (at), #f);
WIZARD_CHOICES_TABLE
// SwoftyMyTeamGroups (SwoftyCoreMyTeamGroups, table version 1).
static_assert(sizeof(SwoftyMyTeamGroups) == 16 && alignof(SwoftyMyTeamGroups) == 8 && SWOFTY_MY_TEAM_GROUPS_VERSION == 1 &&
              offsetof(SwoftyMyTeamGroups, size) == 0 && offsetof(SwoftyMyTeamGroups, version) == 4 &&
              offsetof(SwoftyMyTeamGroups, groups) == 8);
// SwoftyCareerRnd (SwoftyCoreCareerRnd, table version 1).
#define CAREER_RND_TABLE                                                                                                         \
    X(size, 0)                                                                                                                   \
    X(version, 4)                                                                                                                \
    X(teams, 8)                                                                                                                  \
    X(upgrades, 16)                                                                                                              \
    X(research, 24)                                                                                                              \
    X(develop, 32)                                                                                                               \
    X(fit, 40)                                                                                                                   \
    X(unfit, 48)                                                                                                                 \
    X(cancel, 56)                                                                                                                \
    X(reset, 64)                                                                                                                 \
    X(last, 72)
static_assert(sizeof(SwoftyCareerRnd) == 80 && alignof(SwoftyCareerRnd) == 8 && SWOFTY_CAREER_RND_VERSION == 1);
#define X(f, at) static_assert(offsetof(SwoftyCareerRnd, f) == (at), #f);
CAREER_RND_TABLE
#undef X

int main()
{
    expect(sizeof(SwoftyLiveCar) == 208, "SwoftyLiveCar is 208 bytes, as in every earlier release");
    bool all = true;
#define X(f, at) all = all && offsetof(SwoftyLiveCar, f) == (at);
    FROZEN
#undef X
    expect(all, "every field up to pad3 keeps its offset");
    expect(offsetof(SwoftyLiveCar, garage) == 176 && offsetof(SwoftyLiveCar, pit_box) == 177,
           "garage and pit_box take the first word of the old reserved[7]");
    expect(offsetof(SwoftyLiveCar, tyre_damage) == 180 && offsetof(SwoftyLiveCar, tyre_deflation) == 184,
           "tyre_damage and tyre_deflation take the next five words of the old reserved[7]");
    expect(offsetof(SwoftyLiveCar, surface) == 200 && sizeof(((SwoftyLiveCar *)nullptr)->surface) == 4,
           "surface[4] takes the final reserved word and ends at 204");
    expect(SWOFTY_LIVE_HAVE_SURFACE == (1ull << 39) && !(SWOFTY_LIVE_HAVE_SURFACE & SWOFTY_LIVE_HAVE_SC_DELTA),
           "the wheel surface have bit is a new bit");
    expect(SWOFTY_LIVE_HAVE_TYRE_DAMAGE == (1ull << 28) && !(SWOFTY_LIVE_HAVE_TYRE_DAMAGE & SWOFTY_LIVE_HAVE_GARAGE),
           "the tyre damage have bit is a new bit");
    expect(SWOFTY_LIVE_HAVE_GRID == (1ull << 29) && SWOFTY_LIVE_HAVE_LAP_TIMES == (1ull << 30) &&
               SWOFTY_LIVE_HAVE_TYRE_AGE == (1ull << 31) && SWOFTY_LIVE_HAVE_TYRE_WEAR == (1ull << 17),
           "version 6 adds the grid, lap times and tyre age bits and fills the tyre wear bit");
    expect(sizeof(SwoftyLiveSession) == 440 && sizeof(SwoftyLiveCarDetail) == 160 && SWOFTY_LIVE_VERSION >= 6,
           "the session keeps its size and the car detail is 160 bytes");
    expect(SWOFTY_LIVE_HAVE_GARAGE == (1ull << 27) &&
               !(SWOFTY_LIVE_HAVE_GARAGE & (SWOFTY_LIVE_HAVE_PIT_LANE | SWOFTY_LIVE_HAVE_GAP_AHEAD)),
           "the garage have bit is a new bit");
    SwoftyLiveCar c{};
    expect(!swofty::pitlane::garage(c) && !swofty::pitlane::pit_box(c) && !swofty::pitlane::safety_car(c),
           "without the walk (have bit clear, fields 0) the pit lane reads give nothing");
    c.have = SWOFTY_LIVE_HAVE_GARAGE;
    c.garage = 21;
    c.pit_box = 10;
    expect(swofty::pitlane::garage(c) == 21 && swofty::pitlane::pit_box(c) == 10 && swofty::pitlane::side(c) == 1 &&
               !swofty::pitlane::safety_car(c),
           "garage 21: pit box 10, the slot's second side");
    c.garage = SWOFTY_LIVE_GARAGE_SAFETY_CAR;
    c.pit_box = swofty::pitlane::safety_car_box;
    expect(swofty::pitlane::safety_car(c) && !swofty::pitlane::side(c) && swofty::pitlane::pit_box(c) == 12,
           "the safety car: garage 99, box 12, no side");
    printf("%s\n", fails ? "FAILED" : "all passed");
    return fails ? 1 : 0;
}
