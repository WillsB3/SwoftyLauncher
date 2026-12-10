/* SPDX-License-Identifier: MIT */
#pragma once
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SWOFTY_API_VERSION 9

enum {
    SWOFTY_MIXIN_WRAP = 1,
    SWOFTY_MIXIN_SITE = 2,
    SWOFTY_MIXIN_VTABLE = 3,
    SWOFTY_MIXIN_REDIRECT = 4,
    SWOFTY_MIXIN_PATCH = 5,
    SWOFTY_MIXIN_ON_LOAD = 6,
};
#define SWOFTY_MIXIN_OVERWRITE 0x100u
#define SWOFTY_MIXIN_KIND(k) ((k) & 0xffu)
#define SWOFTY_MIXIN_ARG(k) ((k) >> 16)
#define SWOFTY_MIXIN_WITH_ARG(k, arg) ((uint32_t)(k) | (uint32_t)(arg) << 16)

typedef struct SwoftyMixin {
    const char *target;
    uint32_t kind;
    int32_t priority;
    void *handler;
    void **orig;
} SwoftyMixin;

typedef union SwoftyXmm {
    uint8_t u8[16];
    uint32_t u32[4];
    uint64_t u64[2];
    float f32[4];
    double f64[2];
} SwoftyXmm;

typedef struct SwoftyContext {
    SwoftyXmm xmm0, xmm1, xmm2, xmm3, xmm4, xmm5, xmm6, xmm7, xmm8, xmm9, xmm10, xmm11, xmm12, xmm13, xmm14, xmm15;
    uintptr_t rflags, r15, r14, r13, r12, r11, r10, r9, r8, rdi, rsi, rdx, rcx, rbx, rax, rbp, rsp, trampoline_rsp, rip;
} SwoftyContext;

enum {
    SWOFTY_SETTING_TOGGLE = 1,
    SWOFTY_SETTING_SLIDER = 2,
    SWOFTY_SETTING_CHOICE = 3,
};

typedef struct SwoftySettingValue {
    uint32_t type;
    int32_t toggle;
    double slider;
    const char *choice;
} SwoftySettingValue;

typedef void (*SwoftySettingFn)(const char *id, const SwoftySettingValue *value, void *user);

enum {
    SWOFTY_ASSET_OK = 0,
    SWOFTY_ASSET_LATE = 1,
    SWOFTY_ASSET_UNAVAILABLE = 2,
    SWOFTY_ASSET_INVALID = 3,
};

typedef struct SwoftyFragment {
    const char *file;
    const char *fourcc;
    uint32_t flags;
} SwoftyFragment;

typedef struct SwoftyAssets {
    int (*available)(const char *feature);
    int (*register_group)(const char *group, const char *const *erps, size_t erp_count, const char *const *deps,
                          size_t dep_count, const char *templ);
    int (*put_resource)(const char *uri, const SwoftyFragment *fragments, size_t fragment_count, const char *const *erps,
                        size_t erp_count);
    int (*db_set)(const char *key, const char *type, const char *value);
    int (*db_set_raw)(uint64_t hash, uint8_t tag, const void *value, size_t size);
    int (*lang_set)(const char *language, const char *key, const char *text);
    int (*lang_table)(const char *language, const char *file);
    int (*overlay_file)(const char *game_path, const char *file);
} SwoftyAssets;

/* The standard-library tables below use the SWOFTY_ASSET_* result codes: ok, late,
   unavailable (older core, or the feature is off), invalid (bad argument). Each table's
   available() returns non-zero only when its feature is on and the core implements it. */

#define SWOFTY_EVENT_SESSION_START "session.start"
#define SWOFTY_EVENT_GARAGE_PARKED_CAR "garage.parked_car.evaluated"
#define SWOFTY_EVENT_SESSION_END "session.end"
#define SWOFTY_EVENT_SESSION_UNLOAD "session.unload"
#define SWOFTY_EVENT_RACE_START "race.start"
#define SWOFTY_EVENT_LAP "lap"
#define SWOFTY_EVENT_FLAG "flag"
#define SWOFTY_EVENT_STATE "state"
#define SWOFTY_EVENT_SCREEN "screen"
#define SWOFTY_EVENT_PAUSE "pause"
#define SWOFTY_EVENT_RESUME "resume"
#define SWOFTY_EVENT_RESULTS "results"
#define SWOFTY_EVENT_FLOW_STATE "flow.state"
#define SWOFTY_EVENT_CAREER_LOADED "career.loaded"
#define SWOFTY_EVENT_CAREER_UNLOADED "career.unloaded"
#define SWOFTY_EVENT_CAREER_HUB "career.hub"
#define SWOFTY_EVENT_CAREER_STARTING "career.starting"
#define SWOFTY_EVENT_TELEMETRY_OVERTAKE "telemetry.overtake"
#define SWOFTY_EVENT_TELEMETRY_COLLISION "telemetry.collision"
#define SWOFTY_EVENT_TELEMETRY_RETIREMENT "telemetry.retirement"

typedef struct SwoftyEvent {
    const char *name;
    uint64_t frame;
    double time;
    int64_t a, b;
    const void *data;
} SwoftyEvent;

typedef void (*SwoftyEventFn)(const SwoftyEvent *ev, void *user);
typedef void (*SwoftyFrameFn)(double dt, void *user);

typedef struct SwoftyEvents {
    int (*available)(void);
    int (*subscribe)(const char *event, SwoftyEventFn fn, void *user, uint32_t *token);
    int (*on_frame)(SwoftyFrameFn fn, void *user, uint32_t *token);
    int (*unsubscribe)(uint32_t token);
} SwoftyEvents;

typedef struct SwoftyPaint SwoftyPaint;
typedef void (*SwoftyPaintFn)(SwoftyPaint *paint, void *user);

/* Overlay v2: the SwoftyOverlay entries after image() exist when the running swofty_core.dll exports
   SwoftyCoreOverlayVersion and it returns 2 or more (swofty/overlay.hpp checks); the v3 entries after
   ui_scale() exist when it returns 3 or more. A text style and an input snapshot are read and written
   up to their size field, so later fields can be added. The v4 entry after focus() exists when it returns 4 or
   more, and the v5 entries after load_image_rgba() and SwoftyTextStyle.font_id when it returns 5 or more. From 6 the
   core fills SwoftyInput's joy_* fields and gives mouse buttons to every addon while nobody holds focus. */
#define SWOFTY_OVERLAY_VERSION 6

enum {
    SWOFTY_TEXT_LEFT = 0x00,
    SWOFTY_TEXT_CENTER = 0x01,
    SWOFTY_TEXT_RIGHT = 0x02,
    SWOFTY_TEXT_TOP = 0x00,
    SWOFTY_TEXT_MIDDLE = 0x10,
    SWOFTY_TEXT_BASELINE = 0x20,
    SWOFTY_TEXT_BOTTOM = 0x30,
};

enum {
    SWOFTY_GRADIENT_VERTICAL = 0,
    SWOFTY_GRADIENT_HORIZONTAL = 1,
};

enum {
    SWOFTY_POLYLINE_CLOSED = 1,
};

enum {
    SWOFTY_MOUSE_LEFT = 1,
    SWOFTY_MOUSE_RIGHT = 2,
    SWOFTY_MOUSE_MIDDLE = 4,
};

/* Gamepad buttons in SwoftyInput.pad_buttons / pad_pressed: the XInput XINPUT_GAMEPAD_* bits. */
enum {
    SWOFTY_PAD_UP = 0x0001,
    SWOFTY_PAD_DOWN = 0x0002,
    SWOFTY_PAD_LEFT = 0x0004,
    SWOFTY_PAD_RIGHT = 0x0008,
    SWOFTY_PAD_START = 0x0010,
    SWOFTY_PAD_BACK = 0x0020,
    SWOFTY_PAD_LTHUMB = 0x0040,
    SWOFTY_PAD_RTHUMB = 0x0080,
    SWOFTY_PAD_LB = 0x0100,
    SWOFTY_PAD_RB = 0x0200,
    SWOFTY_PAD_A = 0x1000,
    SWOFTY_PAD_B = 0x2000,
    SWOFTY_PAD_X = 0x4000,
    SWOFTY_PAD_Y = 0x8000,
};

typedef struct SwoftyInput {
    uint32_t size;
    uint32_t focused;
    float x, y;
    float wheel;
    uint32_t buttons;
    uint32_t pressed;
    uint32_t released;
    uint32_t char_count;
    uint32_t chars[16];
    uint8_t keys_down[32];
    uint8_t keys_pressed[32];
    uint8_t keys_typed[32];
    uint32_t pad_connected;
    uint32_t pad_buttons;
    uint32_t pad_pressed;
    float pad_lx, pad_ly, pad_rx, pad_ry;
    float pad_lt, pad_rt;
    /* v6: wheels, joysticks and other game controllers the game reads through DirectInput. joy_connected has a bit
       per controller read in the last 2 s; joy_buttons the first 32 buttons held on any of them, bit n for button n;
       joy_pressed the buttons that went down since the last frame. */
    uint32_t joy_connected;
    uint32_t joy_buttons;
    uint32_t joy_pressed;
} SwoftyInput;

typedef struct SwoftyTextStyle {
    uint32_t size;
    uint32_t align;
    float px;
    uint32_t rgba;
    float tracking;
    float line_height;
    uint32_t outline_rgba;
    float outline_px;
    uint32_t shadow_rgba;
    float shadow_dx, shadow_dy, shadow_blur;
    float max_width;
    uint32_t font;
    /* v5: the id of a font loaded with load_font or load_font_memory; NULL or "" is the built-in font. */
    const char *font_id;
} SwoftyTextStyle;

typedef struct SwoftyOverlay {
    int (*available)(void);
    int (*on_paint)(SwoftyPaintFn fn, void *user, uint32_t *token);
    int (*remove)(uint32_t token);
    void (*size)(const SwoftyPaint *paint, float *width, float *height);
    void (*rect)(SwoftyPaint *paint, float x, float y, float w, float h, uint32_t rgba);
    void (*rect_outline)(SwoftyPaint *paint, float x, float y, float w, float h, float thickness, uint32_t rgba);
    void (*line)(SwoftyPaint *paint, float x0, float y0, float x1, float y1, float thickness, uint32_t rgba);
    void (*text)(SwoftyPaint *paint, float x, float y, float size, uint32_t rgba, const char *utf8);
    void (*measure)(const SwoftyPaint *paint, float size, const char *utf8, float *width, float *height);
    int (*load_image)(const char *id, const char *file);
    int (*image)(SwoftyPaint *paint, const char *id, float x, float y, float w, float h, uint32_t tint);
    /* v2 */
    void (*rect_rounded)(SwoftyPaint *paint, float x, float y, float w, float h, float radius, uint32_t rgba);
    void (*rect_rounded_outline)(SwoftyPaint *paint, float x, float y, float w, float h, float radius, float thickness,
                                 uint32_t rgba);
    void (*rect_gradient)(SwoftyPaint *paint, float x, float y, float w, float h, float radius, uint32_t from,
                          uint32_t to, uint32_t flags);
    void (*circle)(SwoftyPaint *paint, float cx, float cy, float radius, uint32_t rgba);
    void (*circle_outline)(SwoftyPaint *paint, float cx, float cy, float radius, float thickness, uint32_t rgba);
    void (*arc)(SwoftyPaint *paint, float cx, float cy, float radius, float from, float to, float thickness,
                uint32_t rgba);
    void (*polyline)(SwoftyPaint *paint, const float *xy, uint32_t count, float thickness, uint32_t rgba,
                     uint32_t flags);
    void (*polygon)(SwoftyPaint *paint, const float *xy, uint32_t count, uint32_t rgba);
    void (*text_styled)(SwoftyPaint *paint, float x, float y, const SwoftyTextStyle *style, const char *utf8);
    void (*measure_styled)(const SwoftyPaint *paint, const SwoftyTextStyle *style, const char *utf8, float *width,
                           float *height);
    int (*image_uv)(SwoftyPaint *paint, const char *id, float x, float y, float w, float h, float u0, float v0,
                    float u1, float v1, uint32_t tint);
    int (*image_nine)(SwoftyPaint *paint, const char *id, float x, float y, float w, float h, float left, float top,
                      float right, float bottom, float scale, uint32_t tint);
    int (*image_size)(const char *id, float *width, float *height);
    void (*push_clip)(SwoftyPaint *paint, float x, float y, float w, float h);
    void (*pop_clip)(SwoftyPaint *paint);
    void (*push_transform)(SwoftyPaint *paint, const float *m);
    void (*pop_transform)(SwoftyPaint *paint);
    void (*push_opacity)(SwoftyPaint *paint, float opacity);
    void (*pop_opacity)(SwoftyPaint *paint);
    void (*safe_area)(const SwoftyPaint *paint, float *x, float *y, float *w, float *h);
    float (*ui_scale)(const SwoftyPaint *paint);
    /* v3 */
    int (*input)(const SwoftyPaint *paint, SwoftyInput *out);
    int (*focus)(int on);
    /* v4 */
    int (*load_image_rgba)(const char *id, uint32_t width, uint32_t height, const void *rgba);
    /* v5 */
    int (*load_font)(const char *id, const char *file);
    int (*load_font_memory)(const char *id, const void *bytes, uint32_t size);
    void (*polygon_concave)(SwoftyPaint *paint, const float *xy, uint32_t count, uint32_t rgba);
} SwoftyOverlay;

#define SWOFTY_TELEMETRY_VERSION 2

/* SwoftyCarState.flags. Bits 0 and 1 say which UDP packets have filled the car. */
#define SWOFTY_CAR_FLAG_LAP_DATA (1u << 0)
#define SWOFTY_CAR_FLAG_STATUS (1u << 1)
#define SWOFTY_CAR_FLAG_IN_PIT_LANE (1u << 2)
#define SWOFTY_CAR_FLAG_RETIRED (1u << 3)
#define SWOFTY_CAR_FLAG_DISQUALIFIED (1u << 4)
#define SWOFTY_CAR_FLAG_FINISHED (1u << 5)
#define SWOFTY_CAR_FLAG_IN_GARAGE (1u << 6)
#define SWOFTY_CAR_FLAG_DRS_ALLOWED (1u << 7)
#define SWOFTY_CAR_FLAG_LAP_INVALID (1u << 8)

/* SwoftySessionState.flag. */
#define SWOFTY_FLAG_NONE 0u
#define SWOFTY_FLAG_GREEN 1u
#define SWOFTY_FLAG_BLUE 2u
#define SWOFTY_FLAG_YELLOW 3u
#define SWOFTY_FLAG_RED 4u

typedef struct SwoftyCarState {
    uint32_t version;
    uint32_t flags;
    float speed;
    float rpm;
    float max_rpm;
    int32_t gear;
    float throttle, brake, clutch, steer;
    float tyre_temp[4];
    float tyre_wear[4];
    float brake_temp[4];
    float fuel;
    float fuel_laps;
    int32_t position;
    uint32_t lap;
    uint32_t sector;
    float last_lap_time, current_lap_time, best_lap_time;
    float sector_time[3];
    float lap_distance;
    float world_pos[3];
    float world_vel[3];
    /* version 2 */
    uint8_t tyre_compound, tyre_visual, tyre_age_laps, pit_status;
    uint8_t result_status, driver_status, pit_stops, warnings;
    uint8_t penalty_seconds, drs, grid_position, ai_controlled;
    uint8_t drive_through_pens, stop_go_pens, corner_cut_warnings;
    int8_t fia_flag;
    uint32_t gap_front_ms, gap_leader_ms;
    float ers_store;
    float reserved;
} SwoftyCarState;

typedef struct SwoftySessionState {
    uint32_t version;
    uint32_t session_type;
    uint32_t track;
    uint32_t flag;
    uint32_t weather;
    uint32_t total_laps;
    uint32_t participant_count;
    uint32_t player_index;
    float session_time;
    float session_time_left;
    float track_temp, air_temp;
    /* version 2 */
    uint32_t safety_car_status;
    uint32_t track_length;
    uint32_t udp_format;
    uint32_t packets_seen;
    uint32_t pit_speed_limit;
    uint32_t red_flag;
    uint32_t reserved[2];
} SwoftySessionState;

typedef struct SwoftyParticipant {
    uint32_t version;
    uint32_t flags;
    char name[48];
    uint32_t team;
    int32_t position;
    uint32_t lap;
    float lap_distance;
    float best_lap_time;
    /* version 2 */
    uint32_t driver_id;
    uint8_t race_number, ai_controlled, nationality, my_team;
    float reserved[2];
} SwoftyParticipant;

typedef struct SwoftyTelemetryFeed {
    uint32_t version;
    uint32_t size;
    uint64_t seq;
    uint64_t frame;
    SwoftySessionState session;
    SwoftyCarState cars[24];
    SwoftyParticipant participants[24];
} SwoftyTelemetryFeed;

typedef struct SwoftyTelemetry {
    int (*available)(void);
    int (*session)(SwoftySessionState *out);
    int (*car)(uint32_t index, SwoftyCarState *out);
    int (*participant)(uint32_t index, SwoftyParticipant *out);
    int (*shared_memory)(const char **name);
} SwoftyTelemetry;

enum {
    SWOFTY_DB_INT = 0,
    SWOFTY_DB_FLOAT = 1,
    SWOFTY_DB_STRING = 2,
    SWOFTY_DB_ENUM = 3,
    SWOFTY_DB_ID = 4,
    SWOFTY_DB_BOOL = 5,
};

typedef struct SwoftyDbValue {
    uint8_t tag;
    int64_t i;
    double f;
    const char *s;
} SwoftyDbValue;

typedef struct SwoftyDbCursor {
    uint64_t table;
    uint64_t index;
    uint64_t count;
    const void *row;
} SwoftyDbCursor;

typedef struct SwoftyDb {
    int (*available)(void);
    int (*get)(const char *key, SwoftyDbValue *out);
    int (*get_hash)(uint64_t hash, SwoftyDbValue *out);
    int (*int_at)(const char *key, int64_t *out);
    int (*float_at)(const char *key, double *out);
    int (*string_at)(const char *key, const char **out);
    int (*bool_at)(const char *key, int32_t *out);
    int (*open)(const char *table, SwoftyDbCursor *cursor);
    int (*row)(const char *table, const char *label, SwoftyDbCursor *cursor);
    int (*step)(SwoftyDbCursor *cursor);
    int (*cell)(const SwoftyDbCursor *cursor, const char *field, SwoftyDbValue *out);
    const char *(*row_name)(const SwoftyDbCursor *cursor);
} SwoftyDb;

typedef struct SwoftyStorage {
    int (*available)(void);
    int (*read)(const char *path, void *buf, size_t cap, size_t *len);
    int (*write)(const char *path, const void *data, size_t len);
    int (*append)(const char *path, const void *data, size_t len);
    int (*remove)(const char *path);
    int (*size)(const char *path, uint64_t *out);
    int (*list)(const char *dir, char *buf, size_t cap, size_t *len);
} SwoftyStorage;

enum {
    SWOFTY_FLOW_NONE = 0,
    SWOFTY_FLOW_ENTERING = 1,
    SWOFTY_FLOW_UPDATING = 2,
    SWOFTY_FLOW_EXITING = 3,
};

enum {
    SWOFTY_CAREER_NONE = 0,
    SWOFTY_CAREER_MY_TEAM = 1,
    SWOFTY_CAREER_DRIVER = 2,
};

enum {
    SWOFTY_CAREER_COMPONENTS_UNSEEN = 0,
    SWOFTY_CAREER_COMPONENTS_LIVE = 1,
    SWOFTY_CAREER_COMPONENTS_FALLBACK = 2,
};

typedef struct SwoftyFlowState {
    uint32_t hash;
    uint32_t from;
    uint32_t to;
    uint32_t named;
    uint64_t transitions;
    char name[64];
} SwoftyFlowState;

typedef struct SwoftyCareerState {
    uint32_t loaded;
    uint32_t mode;
    uint32_t hub;
    uint32_t humans;
    uint32_t player_driver;
    uint32_t player_team;
    uint32_t has_player;
    uint32_t components;
    uint32_t component_mode;
    uint32_t team_hq_mode;
    uint32_t flow_career;
    uint32_t reserved;
    char key[32];
} SwoftyCareerState;

enum {
    SWOFTY_CAREER_START_PICK = 0,
    SWOFTY_CAREER_START_NEW = 1,
    SWOFTY_CAREER_START_CONTINUE = 2,
};

typedef struct SwoftyCareerStart {
    uint32_t mode;
    uint32_t kind;
    uint32_t blocked;
    uint32_t reserved;
    char route[64];
} SwoftyCareerStart;

typedef struct SwoftyCareer {
    int (*available)(void);
    int (*state)(SwoftyCareerState *out);
    int (*flow)(SwoftyFlowState *out);
    int (*flow_status)(uint32_t hash, uint32_t *status, uint64_t *age_ms);
    void *(*entity)(void);
    void *(*component)(const char *type);
    void *(*component_by_desc)(const void *desc);
    int (*post)(void *msg);
    int (*block)(uint32_t mode, const char *title, const char *body);
    int (*unblock)(uint32_t mode);
} SwoftyCareer;

typedef struct SwoftyPopup {
    int (*available)(void);
    int (*show)(const char *title, const char *body);
} SwoftyPopup;

/* Race HUD (swofty/hud.hpp), table version 1. Not part of SwoftyApi: the table comes from the core's
   SwoftyCoreHud export, so an addon built against this header also loads on an older core. Fields are only
   ever appended; version is the number of the last layout the core fills, so check it before calling a
   field added after version 1.
   Version 1: available; toast shows text (and an optional second line, detail) in the race HUD's central
   notification for about seconds, rounded to 2, 3, 4, 5, 6, 8, 10, 12, 15, 20 or 30, with icon NULL/"" for
   the default or a race_flags name (generic, diagonal, black, checkpoint, chequered, fast_lap,
   formation_lap, pp_icon, red, safety_car, virtual_safety_car, virtual_safety_car_green, flag_rival_won);
   set writes one HUD data leaf under ui_menu_data.hud_* or view_model_data.hud*: type SWOFTY_HUD_TEXT with
   a const char *, SWOFTY_HUD_BOOL or SWOFTY_HUD_INT with a const int32_t *. Strings are UTF-8, copied and
   capped at 200 bytes.
   Version 2 (the registered leaf table; fields after set): leaves_register declares n leaves (path, type,
   text_cap) and fills ids[i] with a handle; a path already registered with the same type returns its
   handle, with another type is invalid, and a path outside the hud prefixes is invalid. leaves_set writes n
   values by handle (const char * for text, const int32_t * for bool and int; no allocation, one lock):
   the core keeps the last written value per leaf and applies only what differs. leaves_begin/leaves_end
   (nestable, per thread) make every set in between one group, applied whole in a single tick. The core
   applies at most cap_per_tick leaves a tick and defers the rest, never drops one. generation is bumped
   when the game rebuilds its view model (session load, unload, a hud node recreated); the core then
   re-sends every registered leaf itself. stats fills a SwoftyHudStats (set size first; the core fills the
   fields it knows). The engine exposes no float or colour view-model setter, so there are no such types;
   pack a colour into an int leaf. Registered leaves are type-checked against v1 set too (a write of
   another type is invalid); the engine's own binding types cannot be read, so a template binding of
   another type is still caught only by swofty dev check. */
typedef struct SwoftyHudLeaf {
    uint32_t size;
    const char *path;
    uint32_t type;
    uint32_t text_cap;
} SwoftyHudLeaf;
typedef struct SwoftyHudStats {
    uint32_t size;
    uint32_t applied_last_tick;
    uint32_t queued;
    uint32_t dropped;
    uint32_t registered;
    uint32_t cap_per_tick;
    uint32_t failed;
    uint32_t generation;
    uint32_t resyncs;
    uint32_t v1_queued;
} SwoftyHudStats;
#define SWOFTY_API_HUD 1
#define SWOFTY_HUD_VERSION 2
enum { SWOFTY_HUD_TEXT = 0, SWOFTY_HUD_BOOL = 1, SWOFTY_HUD_INT = 2 };
typedef struct SwoftyHud {
    uint32_t version;
    int (*available)(void);
    int (*toast)(const char *text, const char *detail, float seconds, const char *icon);
    int (*set)(const char *path, uint32_t type, const void *value);
    /* version 2 */
    int (*leaves_register)(const SwoftyHudLeaf *leaves, uint32_t n, uint32_t *ids);
    int (*leaves_set)(const uint32_t *ids, const void *const *values, uint32_t n);
    int (*leaves_begin)(void);
    int (*leaves_end)(void);
    uint32_t (*generation)(void);
    int (*stats)(SwoftyHudStats *out);
} SwoftyHud;

/* UI view-model writes (ui::set_text, ui::set_bool, ui::set_ref in swofty/systems/ui.hpp), read through the
   SwoftyCoreUi export, so an addon built against this header also loads on an older core. A path is a dotted view-model
   node path (a leading '#' is dropped); the last dot splits the leaf from its parent node, and the parent resolves from
   the view-model registry root. A write is queued and applied on the game's flow thread; a later write to the same
   path replaces a queued one. Each call returns SWOFTY_ASSET_OK once queued, SWOFTY_ASSET_INVALID for a malformed path
   or a type clash with an earlier write, and SWOFTY_ASSET_UNAVAILABLE on a core without this table. A parent or
   target that does not resolve when the write is applied is logged, not returned. set_ref binds the leaf to the node
   at `target` (a path from the registry root, or a '#' path) and is refused in the log when the leaf exists and is
   not a reference. */
#define SWOFTY_UI_VERSION 1
typedef struct SwoftyUi {
    uint32_t size;
    uint32_t version;
    int (*set_text)(const char *path, const char *text);
    int (*set_bool)(const char *path, int value);
    int (*set_ref)(const char *path, const char *target);
} SwoftyUi;

/* Radio lines (swofty/systems/radio.hpp), read through the SwoftyCoreRadio export, so an addon built against
   this header also loads on an older core (the export is missing there). An addon posts a line of team radio
   (text, an optional clip of its own) for a driver; the core queues it, plays the clip when there is one and fires
   radio.line, radio.line.start and radio.line.end on the flow thread, which a receiver shows. Table version 2.
   post: line is a SwoftyRadioLine (size = sizeof it). The text is UTF-8 of 1 to SWOFTY_RADIO_TEXT_BYTES bytes with
   no control characters; audio is NULL or a relative path of a .wav (PCM) inside the calling addon's own folder
   (swofty/addons/<id>/), which must exist; vehicle is a vehicle id (0 to 21) or SWOFTY_RADIO_NO_CAR; driver is NULL
   or a driver reference ("game/<label>"), carried for receivers to match; at least one of the two is required.
   duration_ms 0 takes the clip's length, else a length from the text; any other value is clamped to
   SWOFTY_RADIO_MIN_MS..SWOFTY_RADIO_MAX_MS. Version 2 adds clips, clip_count, gain and flags, read when size covers
   flags: clips is NULL or clip_count (at most SWOFTY_RADIO_CLIPS) relative paths of 16-bit PCM .wavs of one rate and
   channel count inside the addon's folder, which the core joins into one clip (a crossfade of SWOFTY_RADIO_CROSSFADE_MS
   between two) and plays as the line's audio; audio must then be NULL. gain (above 0 up to SWOFTY_RADIO_GAIN_MAX; 0,
   below 0 and NaN play at the clip's own level) multiplies the samples of the clips, or of audio, which must then be
   16-bit PCM too when gain is not 1, before the line enters the radio; a result over full scale is soft-limited
   (a ceiling of SWOFTY_RADIO_LIMIT_MILLIDB thousandths of a dBFS, a short look-ahead) instead of clipped. flags SWOFTY_RADIO_TRANSCRIPT makes a transcript line (what a driver said, no audio and no
   clips): it fires the three events like any line but never takes the radio channel, so it neither waits for nor holds
   up other lines and the game's radio does not stop it; it starts on the next flow tick and ends after its duration.
   A version 1 core ignores the four fields: it plays audio only, at its own level, and queues a transcript as a normal
   line, so check the table version first. *id receives the line's id (bit 31 set, never an id of the game's own
   voice lines). Returns SWOFTY_RADIO_OK, or why the line was refused (nothing is queued): SWOFTY_RADIO_BAD_TEXT
   (empty, invalid UTF-8 or a control character), SWOFTY_RADIO_TOO_LONG, SWOFTY_RADIO_BAD_AUDIO (not a relative
   path inside the addon's folder, missing, or not a PCM .wav; for clips also more than SWOFTY_RADIO_CLIPS, audio
   set beside them, a clip that is not 16-bit PCM, or clips of different formats; a transcript with audio or clips;
   gain other than 1 on an audio that is not 16-bit PCM), SWOFTY_RADIO_BAD_SPEAKER (an unknown role or category, a
   vehicle past 21, neither a vehicle nor a driver, an invalid or over-long driver reference),
   SWOFTY_RADIO_RATE_LIMITED (SWOFTY_RADIO_RATE_LINES calls inside SWOFTY_RADIO_RATE_WINDOW_MS for the addon, refused
   ones included), SWOFTY_RADIO_FULL (the queue holds SWOFTY_RADIO_QUEUE_LINES lines and none ranks below this one, or
   SWOFTY_RADIO_QUEUE_LINES transcripts are showing),
   SWOFTY_RADIO_NO_ADDON (the caller's DLL is in no addon's manifest) or SWOFTY_RADIO_OFF (the core does not run the
   module on this build, or its feature is off). Any thread.
   cancel: drops the line of that id the caller posted: a queued one never starts, the playing one stops;
   SWOFTY_RADIO_OK, or SWOFTY_RADIO_UNKNOWN for no such line of the caller (it ended, or is another addon's).
   pending: how many of the caller's lines are queued or playing. */
#define SWOFTY_RADIO_VERSION 2
#define SWOFTY_RADIO_TEXT_BYTES 240
#define SWOFTY_RADIO_AUDIO_BYTES 120
#define SWOFTY_RADIO_DRIVER_BYTES 64
#define SWOFTY_RADIO_ADDON_BYTES 64
#define SWOFTY_RADIO_NO_CAR 0xff
#define SWOFTY_RADIO_MIN_MS 800
#define SWOFTY_RADIO_MAX_MS 30000
#define SWOFTY_RADIO_RATE_LINES 8
#define SWOFTY_RADIO_RATE_WINDOW_MS 10000
#define SWOFTY_RADIO_QUEUE_LINES 16
#define SWOFTY_RADIO_WAIT_MS 30000
#define SWOFTY_RADIO_CLIPS 24
#define SWOFTY_RADIO_CROSSFADE_MS 6
#define SWOFTY_RADIO_GAIN_MAX 4
#define SWOFTY_RADIO_LIMIT_MILLIDB -100
#define SWOFTY_RADIO_TRANSCRIPT 0x1
enum {
    SWOFTY_RADIO_ENGINEER = 0,
    SWOFTY_RADIO_DRIVER = 1,
};
enum {
    SWOFTY_RADIO_OTHER = 0,
    SWOFTY_RADIO_STRATEGY = 1,
    SWOFTY_RADIO_INCIDENT = 2,
};
enum {
    SWOFTY_RADIO_OK = 0,
    SWOFTY_RADIO_OFF = 1,
    SWOFTY_RADIO_NO_ADDON = 2,
    SWOFTY_RADIO_BAD_TEXT = 3,
    SWOFTY_RADIO_TOO_LONG = 4,
    SWOFTY_RADIO_BAD_AUDIO = 5,
    SWOFTY_RADIO_BAD_SPEAKER = 6,
    SWOFTY_RADIO_RATE_LIMITED = 7,
    SWOFTY_RADIO_FULL = 8,
    SWOFTY_RADIO_UNKNOWN = 9,
};
typedef struct SwoftyRadioLine {
    uint32_t size;
    uint8_t vehicle;
    uint8_t role;
    uint8_t category;
    uint8_t reserved;
    uint32_t duration_ms;
    const char *driver;
    const char *text;
    const char *audio;
    const char *const *clips;
    uint32_t clip_count;
    float gain;
    uint32_t flags;
    uint32_t reserved2;
} SwoftyRadioLine;

typedef struct SwoftyRadio {
    uint32_t size;
    uint32_t version;
    int (*post)(const SwoftyRadioLine *line, uint32_t *id);
    int (*cancel)(uint32_t id);
    uint32_t (*pending)(void);
} SwoftyRadio;

/* Voice commands (swofty/systems/voice.hpp), read through the SwoftyCoreVoice export, so an addon built against this
   header also loads on an older core (the export is missing there). The game keeps its own voice commands (its Talk
   binding, the voice panel on the MFD, its engineer's answers); an addon takes the place of the game's speech
   recogniser (the Microsoft Speech Platform). Table version 1.
   recognise: the calling addon becomes the recogniser. r->listen(r->user, 1) runs when the game opens its listening
   window (the player pressed Talk, or the window resumes after the engineer spoke) and (r->user, 0) when it closes
   it, on the game's thread: return at once. Call it from SwoftyAddonInit or SWOFTY_ON_LOAD, before the game sets up
   recognition at boot (later: SWOFTY_VOICE_LATE). One addon at a time (another one's call: SWOFTY_VOICE_TAKEN);
   NULL withdraws the caller. Without a recogniser the game keeps its own.
   heard: what was said in the window, UTF-8 text of at most SWOFTY_VOICE_TEXT_BYTES bytes, confidence 0 to 1; only
   the recogniser calls it (SWOFTY_VOICE_NOT_RECOGNISER), from any thread, also after the window closed. The core
   matches the text against the commands of the game's active list, ignoring letter case, punctuation and extra
   spaces. A match runs the game's own path: the panel shows the command as recognised and the engineer answers. Any
   other text fires voice.command on the flow thread; when a handler sets handled, the panel shows it as recognised,
   otherwise as not recognised and the engineer asks to say it again. Empty text is not recognised.
   commands: the commands a recogniser should expect, the game's active list first, then every addon command, each
   followed by '\n', UTF-8; SWOFTY_VOICE_TOO_SMALL with *len the size needed when cap is too small or out is NULL.
   add: a command of the calling addon, a phrase of 1 to SWOFTY_VOICE_PHRASE_BYTES - 1 bytes; *id receives its id
   (bit 31 set), which voice.command carries when the text matches the phrase. The same phrase twice gives the same
   id. At most SWOFTY_VOICE_COMMANDS across addons (SWOFTY_VOICE_FULL).
   state: SWOFTY_VOICE_STATE_OFF (no module, or its feature is off), _GAME (the game runs its own recogniser),
   _WAITING (a recogniser is registered, the game has not set recognition up yet), _IDLE or _LISTENING.
   run: runs a command of the game's active list as if the player had said it, with no speech: command is the
   keyword's name as the game's speech_recognition.xml spells it ("Box", "Engineer Quiet"; the same in every
   language) or its phrase in the speech language ("box this lap"). Any addon may call it, from any thread, whether an
   addon or the game recognises speech. SWOFTY_VOICE_OK: the game takes it on its next speech update exactly as a
   spoken one (the panel, the command, the engineer's answer; whether the game then acts, a pit stop for example, is
   the game's rule, as for a spoken command). SWOFTY_VOICE_NOT_ACTIVE: the game has no speech recognition, or its
   active list has no such enabled command right now (each session type and the engineer's questions have their own
   list). */
#define SWOFTY_VOICE_VERSION 1
#define SWOFTY_VOICE_TEXT_BYTES 240
#define SWOFTY_VOICE_PHRASE_BYTES 64
#define SWOFTY_VOICE_ADDON_BYTES 64
#define SWOFTY_VOICE_COMMANDS 64
#define SWOFTY_VOICE_ID_BIT 0x80000000u
enum {
    SWOFTY_VOICE_OK = 0,
    SWOFTY_VOICE_OFF = 1,
    SWOFTY_VOICE_NO_ADDON = 2,
    SWOFTY_VOICE_TAKEN = 3,
    SWOFTY_VOICE_LATE = 4,
    SWOFTY_VOICE_NOT_RECOGNISER = 5,
    SWOFTY_VOICE_BAD_TEXT = 6,
    SWOFTY_VOICE_FULL = 7,
    SWOFTY_VOICE_TOO_SMALL = 8,
    SWOFTY_VOICE_NOT_ACTIVE = 9,
};
enum {
    SWOFTY_VOICE_STATE_OFF = 0,
    SWOFTY_VOICE_STATE_GAME = 1,
    SWOFTY_VOICE_STATE_WAITING = 2,
    SWOFTY_VOICE_STATE_IDLE = 3,
    SWOFTY_VOICE_STATE_LISTENING = 4,
};
typedef void (*SwoftyVoiceListenFn)(void *user, int on);
typedef struct SwoftyVoiceRecogniser {
    uint32_t size;
    uint32_t reserved;
    void *user;
    SwoftyVoiceListenFn listen;
} SwoftyVoiceRecogniser;

typedef struct SwoftyVoice {
    uint32_t size;
    uint32_t version;
    int (*recognise)(const SwoftyVoiceRecogniser *r);
    int (*heard)(const char *text, float confidence);
    int (*commands)(char *out, size_t cap, size_t *len);
    int (*add)(const char *phrase, uint32_t *id);
    int (*state)(void);
    int (*run)(const char *command);
} SwoftyVoice;

/* Enabled-addon queries (swofty/addons.hpp), read through the SwoftyCoreAddons export, so an addon built against
   this header also loads on an older core (the export is missing there and on() returns 0). Table version 1.
   on: returns 1 when the addon with that id is enabled in the current launch profile (native or data-only), 0 when
   it is disabled, unknown, NULL or empty. Safe from any thread, from SWOFTY_REGISTER onward. */
#define SWOFTY_ADDONS_VERSION 1
typedef struct SwoftyAddons {
    uint32_t size;
    uint32_t version;
    int (*on)(const char *id);
} SwoftyAddons;

/* The game's own voice lines (swofty/systems/speech.hpp), read through the SwoftyCoreSpeech export, so an addon built
   against this header also loads on an older core (the export is missing there and every call answers
   SWOFTY_SPEECH_OFF). Table version 1. Every call works out the calling addon from its return address and answers
   SWOFTY_SPEECH_NO_ADDON for a DLL in no addon's manifest. Any thread.
   mute: holds the caller's mute on the game's voice lines whose speaker name starts with `speaker` ("engineer" holds
   engineer1) and whose category is `category` (SWOFTY_SPEECH_ANY_CATEGORY for every category). The game does not play
   a muted line and shows no subtitle for it; it retires the line as if it had played, so whatever waits on it goes
   on, and the core fires speech.line.dropped for it instead of speech.line. A line said through say_event or
   say_stems is never muted. The mute holds until unmute or the game exits; the same mute twice is one mute. Returns
   SWOFTY_SPEECH_OK, SWOFTY_SPEECH_BAD (a speaker that is empty, longer than 31 bytes or not [A-Za-z0-9_]),
   SWOFTY_SPEECH_FULL (the caller holds SWOFTY_SPEECH_MUTES mutes) or SWOFTY_SPEECH_OFF (the core cannot mute on this
   build: the speech events are off or the line layout is not proven).
   unmute: lifts that mute of the caller: SWOFTY_SPEECH_OK, or SWOFTY_SPEECH_UNKNOWN when the caller holds no such
   mute.
   mute_event, unmute_event: the same for the lines of one speech event of the game (`event`, any case, the name the
   game requests it by: "eng_radiocheck"), whatever its speaker and category. The event mutes and the speaker mutes
   share the SWOFTY_SPEECH_MUTES an addon may hold.
   say_event: makes the game's speech system say its speech event `event` (a name from the game's speech events,
   any case: "eng_gap_ahd", "eng_trailing"), then, as one utterance, the fragments the game's engineer says for each
   of `values` (count 0 to SWOFTY_SPEECH_VALUES) in order. The core picks the variant the game would say next; each
   part is a line of the game's on the event's speaker, with its radio sound, subtitle, volume and ducking, said one
   after another. The core says one line at a time, so an utterance waits for the one before it; a part the game will
   not play yet (under a line of higher priority) is asked for again for up to 20 seconds. *id (may be NULL) receives
   the game's line id of the first part (speech.line carries it), or 0 when the utterance waits behind another.
   Returns SWOFTY_SPEECH_OK, SWOFTY_SPEECH_BAD (a name that is empty, longer than SWOFTY_SPEECH_NAME_BYTES - 1 or not
   [A-Za-z0-9_], too many values, a value of an unknown kind or one the game has no fragments for),
   SWOFTY_SPEECH_UNKNOWN (the game has no such event loaded, or no variant it can say), SWOFTY_SPEECH_FULL (8
   utterances wait already) or SWOFTY_SPEECH_OFF (the core cannot reach the game's speech system on this build, or
   the session has none).
   say_stems: the same for 1 to SWOFTY_SPEECH_PARTS stems said back to back as one utterance. A stem is a line's
   subtitle stem ("eng_time_s_12") or "event#index" (variant index of a speech event, from 0: "eng_gap_ahd#2"). A
   stem that is not an event's name is looked up among the variants of the event its name less a variant suffix
   names ("eng_gap_ahd_03" in eng_gap_ahd); a stem whose event is named otherwise needs event#index.
   has_event, has_stem: 1 when the game's loaded speech events hold that event, or a variant with that stem (or that
   event#index), else 0. */
#define SWOFTY_SPEECH_VERSION 1
#define SWOFTY_SPEECH_NAME_BYTES 96
#define SWOFTY_SPEECH_PARTS 8
#define SWOFTY_SPEECH_VALUES 4
#define SWOFTY_SPEECH_MUTES 32
#define SWOFTY_SPEECH_ANY_CATEGORY 0xff
enum {
    SWOFTY_SPEECH_SECONDS = 1,
    SWOFTY_SPEECH_LAPTIME = 2,
    SWOFTY_SPEECH_NUMBER = 3,
};
enum {
    SWOFTY_SPEECH_OK = 0,
    SWOFTY_SPEECH_OFF = 1,
    SWOFTY_SPEECH_NO_ADDON = 2,
    SWOFTY_SPEECH_UNKNOWN = 3,
    SWOFTY_SPEECH_BAD = 4,
    SWOFTY_SPEECH_FULL = 5,
};
/* kind: SWOFTY_SPEECH_SECONDS (a gap or a time in seconds, 0 to 239.9, said to a tenth: "one point four seconds", "a
   minute and twelve point three seconds"; a whole minute plus under a second has no fragments), SWOFTY_SPEECH_LAPTIME
   (a lap time of 1:00.0 to 3:59.9 in seconds, said as minutes, seconds and tenth) or SWOFTY_SPEECH_NUMBER (a whole
   number 0 to 59). */
typedef struct SwoftySpeechValue {
    uint32_t kind;
    uint32_t reserved;
    double value;
} SwoftySpeechValue;

typedef struct SwoftySpeech {
    uint32_t size;
    uint32_t version;
    int (*mute)(const char *speaker, uint8_t category);
    int (*unmute)(const char *speaker, uint8_t category);
    int (*say_event)(const char *event, const SwoftySpeechValue *values, uint32_t count, uint32_t *id);
    int (*say_stems)(const char *const *stems, uint32_t count, uint32_t *id);
    int (*has_event)(const char *event);
    int (*has_stem)(const char *stem);
    int (*mute_event)(const char *event);
    int (*unmute_event)(const char *event);
} SwoftySpeech;
/* The calling addon's rows on the race MFD (swofty/mfd.hpp, manifest hud.mfd_rows), read through the SwoftyCoreMfd
   export, so an addon built against this header also loads on an older core (the export is missing there). Table
   version 1. A row is named by the id its addon's manifest gives it; the core finds the addon from the module that
   calls. Every call is safe from any thread; a change shows on the MFD from the next frame.
   value: *index receives the row's current value index.
   set_value: moves the row to that value (a read-only row too) and drops a set_text text. It fires no hud.mfd.row.
   set_text: shows text in place of the value's own until the value changes; "" goes back to the value's text.
   UTF-8, 1 to SWOFTY_MFD_TEXT_BYTES - 1 bytes.
   set_tone: colours the row's value, SWOFTY_MFD_TONE_*.
   set_pit_info: the pit graphics' info line (manifest hud.pit_info): label over value, the value in tone, on the pit
   window graphic and the pit lane timer. label 1 to SWOFTY_MFD_LABEL_BYTES - 1 bytes, value 0 to
   SWOFTY_MFD_TEXT_BYTES - 1; label "" hides the line. The last call from any addon with hud.pit_info shows.
   Each returns SWOFTY_MFD_OK, SWOFTY_MFD_NO_ROW (the calling addon has no such row on the MFD this launch: unknown
   id, the addon is off, or the page was full; for set_pit_info, the addon has no hud.pit_info or is off),
   SWOFTY_MFD_BAD_VALUE (index or tone out of range, text too long or with a control character) or SWOFTY_MFD_OFF
   (the build's MFD input is not proven; rows show their first value). */
#define SWOFTY_MFD_VERSION 1
#define SWOFTY_MFD_ROW_BYTES 33
#define SWOFTY_MFD_ADDON_BYTES 64
#define SWOFTY_MFD_TEXT_BYTES 17
#define SWOFTY_MFD_LABEL_BYTES 25
#define SWOFTY_MFD_OK 0
#define SWOFTY_MFD_NO_ROW 1
#define SWOFTY_MFD_BAD_VALUE 2
#define SWOFTY_MFD_OFF 3
#define SWOFTY_MFD_TONE_WHITE 0
#define SWOFTY_MFD_TONE_GREEN 1
#define SWOFTY_MFD_TONE_AMBER 2
#define SWOFTY_MFD_TONE_RED 3
typedef struct SwoftyMfd {
    uint32_t size;
    uint32_t version;
    int (*value)(const char *row, uint32_t *index);
    int (*set_value)(const char *row, uint32_t index);
    int (*set_text)(const char *row, const char *text);
    int (*set_tone)(const char *row, uint32_t tone);
    int (*set_pit_info)(const char *label, const char *value, uint32_t tone);
} SwoftyMfd;

/* The list a ui tile event (ui.home.tiles, ui.career_content.tiles, ui.car_category.tiles, ui.era.tiles) hands a
   handler, as a versioned table of C functions: payload version 2 carries `const SwoftyTileList *tiles` next to the
   opaque v1 `list`. `self` is the first argument of every function. A function a core does not implement is NULL (check
   it before the call): the home, career content and car category lists implement all five; the era list implements
   count, get, remove and move (insert is NULL: era boxes are added through era.box records). count returns the number of tiles (never negative). get fills a SwoftyTileView for tile i; the strings
   point into the core and stay valid only until the handler returns or the list is next edited, copy what you keep.
   remove, move and insert edit the list before the screen adds its tiles, and return SWOFTY_ASSET_OK, or
   SWOFTY_ASSET_INVALID for an index out of range, a spec with no id or title (or no route where the screen needs one),
   an id the list already holds, or an insert into a full list (the screen's room: 255 minus the tiles it already
   has, fewer on home and the car category tab). Tiles are the ui.tile records of the screen's place; the stock tiles
   the game builds itself are not in the list and cannot be removed. The era list is the addon boxes (era.box
   records) the picker is about to add, in order, limited to the boxes this picker shows: id is the box's entrant
   list, title its lang key, route the entrant list the tile selects, place "era". The core settles the list (cap, one tile per id)
   after the handlers run. A spec's title is a lang key unless `literal` is nonzero; image is a ui.texture_slice
   record id or a #array[name] reference, or empty. */
#define SWOFTY_TILE_LIST_VERSION 1
typedef struct SwoftyTileView {
    const char *id;
    const char *title;
    const char *route;
    const char *image;
    const char *place;
    int literal;
} SwoftyTileView;

typedef struct SwoftyTileSpec {
    const char *id;
    const char *title;
    const char *route;
    const char *image;
    int literal;
} SwoftyTileSpec;

typedef struct SwoftyTileList {
    uint32_t size;
    uint32_t version;
    void *self;
    int (*count)(void *self);
    int (*get)(void *self, int index, SwoftyTileView *out);
    int (*remove)(void *self, int index);
    int (*move)(void *self, int from, int to);
    int (*insert)(void *self, int at, const SwoftyTileSpec *spec);
} SwoftyTileList;

/* The track list ui.track_select.build hands a handler (payload version 2: `const SwoftyTrackList *tracks`).
   Same conventions as SwoftyTileList. The list is the screen's own view model list, rebuilt by the game just before
   the event, and read-only. count is the number of rows the screen holds (one per displayed track) on the Grand
   Prix and championship settings screens. get, remove and insert are NULL on this core: a row holds view-model
   property handles and a node reference to the track's data node, not its id, and the core has not proven how to read
   that id, nor that the rows can be edited at that moment (the game's own count and row nodes would disagree). When
   a core proves get, it writes the track id as the track registry names it. */
#define SWOFTY_TRACK_LIST_VERSION 1
typedef struct SwoftyTrackList {
    uint32_t size;
    uint32_t version;
    void *self;
    int (*count)(void *self);
    int (*get)(void *self, int index, const char **id);
    int (*remove)(void *self, int index);
    int (*insert)(void *self, int at, const char *id);
} SwoftyTrackList;

/* CSV recorder (swofty/log_csv.hpp). Not part of SwoftyApi: the table comes from the core's SwoftyCoreCsv
   export, so an addon built against this header also loads on an older core. Fields are only ever appended.
   Version 1: open declares a file swofty/addons/<addon id>/diag/<name>-<timestamp>.csv with n columns (names
   and SWOFTY_CSV_* types) and fills handle. The row is built on the calling thread: row_i32, row_f32 and
   row_text (pointer and byte length, truncated to 47 bytes) set one column of the row under construction,
   row_commit copies it into a ring read by the core's writer thread, which formats and writes it; a full ring
   drops the row and counts it (dropped). Booleans are i32 0/1. clock is a monotonic time in seconds. One
   writer thread per handle. */
#define SWOFTY_CSV_VERSION 1
enum { SWOFTY_CSV_I32 = 0, SWOFTY_CSV_F32 = 1, SWOFTY_CSV_TEXT = 2, SWOFTY_CSV_BOOL = 3 };
typedef struct SwoftyCsv {
    uint32_t version;
    int (*open)(const char *name, const char *const *columns, const uint32_t *types, uint32_t n, uint32_t *handle);
    int (*row_i32)(uint32_t handle, uint32_t column, int32_t value);
    int (*row_f32)(uint32_t handle, uint32_t column, float value);
    int (*row_text)(uint32_t handle, uint32_t column, const char *text, uint32_t len);
    int (*row_commit)(uint32_t handle);
    uint64_t (*dropped)(uint32_t handle);
    void (*close)(uint32_t handle);
    double (*clock)(void);
} SwoftyCsv;

/* Team HQ hub tabs (swofty/hub.hpp). Present on cores that export SwoftyCoreHub; the table is read through
   GetProcAddress, so an addon built against this header also loads on an older core and sees it absent.
   An addon's manifest `hub_tab` {name, title, options, data_group} makes the core add a Team HQ laptop tab
   for careers of data_group (after STANDINGS), whose page template is swofty_hub_<name> and whose data the
   core publishes at view_model_data.swofty_hub_<name> (title, count, o<k>.label/value/description).
   Version 1: available; hide_rnd(on) hides the R&D tab of Team HQ while on is set: Team HQ builds it
   hidden, and an open Team HQ hides or shows it on the next frame (cores before the live path leave it out
   from the next Team HQ entry instead); set_option(addon, option, value) picks the option state whose
   value is `value` (a choice value, "true"/"false", or a number) through the same command ADDON SETTINGS
   runs. */
#define SWOFTY_API_HUB 1
#define SWOFTY_HUB_VERSION 1
typedef struct SwoftyHub {
    uint32_t version;
    int (*available)(void);
    int (*hide_rnd)(int on);
    int (*set_option)(const char *addon, const char *option, const char *value);
} SwoftyHub;

/* Runtime string overrides (API v8): the localised text a lng_* key resolves to, changed while the
   game runs. language NULL or "*" means every language; otherwise a language code (eng, fre, ...)
   that applies while it is the game's current language and wins over "*". The text is UTF-8 and is
   copied. A change shows wherever the game looks the key up next; refresh() re-sends the current
   language to the game's language listeners so bound labels read their text again (game thread).
   Version 2 appends text and language, present when the core exports SwoftyCoreLangVersion and it
   returns 2 or more: text(key) writes the key's text in the current language (the override when one
   applies, else the game's text) as UTF-8 into out, with *len the byte count without the NUL, and
   returns SWOFTY_TOO_SMALL with *len set when cap is too small or out is NULL, or SWOFTY_ASSET_INVALID
   when no table has the key; language writes the current language code (eng, fre, ...). Both copy
   and work from any thread once the game's locale module is up; before that they return
   SWOFTY_ASSET_UNAVAILABLE. */
#define SWOFTY_LANG_VERSION 2
typedef struct SwoftyLang {
    int (*available)(void);
    int (*override_set)(const char *language, const char *key, const char *text);
    int (*override_clear)(const char *language, const char *key);
    int (*override_clear_all)(void);
    int (*refresh)(void);
    int (*text)(const char *key, char *out, size_t cap, size_t *len);
    int (*language)(char *out, size_t cap, size_t *len);
} SwoftyLang;

/* Extra career contents (no API version of its own: the table is read only when the core exports
   SwoftyCoreCareerContent, see swofty/career_content.hpp). A content is a tile on the career
   content select after the stock 2025 and 2026 ones, with its own save slots (its data group). The
   core builds the tile, presses it, routes it, passes its mode through the driver-career gate and
   answers the save-slot predicate for it. Strings are copied. */
#define SWOFTY_EVENT_CAREER_CONTENT_PRESSED "career.content.pressed"

enum {
    SWOFTY_CAREER_CONTENT_MODEL_2026 = 0,
    SWOFTY_CAREER_CONTENT_MODEL_2025 = 1,
};

enum {
    SWOFTY_CAREER_CONTENT_DRIVER = 1,
    SWOFTY_CAREER_CONTENT_MY_TEAM = 2,
};

enum {
    SWOFTY_CAREER_CONTENT_QUEUED = 0,
    SWOFTY_CAREER_CONTENT_LIVE = 1,
    SWOFTY_CAREER_CONTENT_OFF = 2,
};

typedef struct SwoftyCareerContentDesc {
    uint32_t size;
    uint32_t model;
    const char *id;
    const char *title;
    const char *description;
    const char *data_group;
    const char *suffix;
    const char *mode;
    const char *entitlement;
    int32_t car_group;
    uint32_t badge;
    uint32_t careers;
} SwoftyCareerContentDesc;

typedef struct SwoftyCareerContentInfo {
    uint32_t index;
    uint32_t state;
    int64_t mode_stat_id;
    int64_t data_group_index;
    uint32_t tiles;
    uint32_t presses;
    char id[64];
    char data_group[64];
    char why[192];
} SwoftyCareerContentInfo;

typedef struct SwoftyCareerContent {
    int (*available)(void);
    int (*add)(const SwoftyCareerContentDesc *desc);
    int (*info)(const char *id, SwoftyCareerContentInfo *out);
    int (*data_group)(const void *career, char *out, size_t cap);
    int (*pressed)(char *out, size_t cap);
} SwoftyCareerContent;

/* Per-career character overrides (swofty/characters.hpp). Present on cores that have them, NULL
   otherwise; SWOFTY_API_CHARACTERS marks a header that declares the table. Every entry is keyed by
   a career data group (the CareerSetupComponent data group, e.g. f1_career_2026) and applies only
   while the loaded career's data group is that one. swap() builds the character's UI ref (portrait,
   names, job) from another entrants.characters row under the character's own stat_id; replacement
   NULL drops the swap. mute() plays a speaker's lines at speech volume 0. string_set() and
   strings_json() hold runtime string overrides (SwoftyLang) that are set while the group's career
   is loaded; text NULL drops one. clear() drops every entry of the group that the calling module
   made. refresh() rebuilds the character list now (game thread). */
#define SWOFTY_API_CHARACTERS 1
typedef struct SwoftyCharacters {
    int (*available)(void);
    int (*career_group)(char *out, size_t cap);
    int (*swap)(const char *group, const char *character, const char *replacement);
    int (*mute)(const char *group, const char *speaker, int on);
    int (*string_set)(const char *group, const char *language, const char *key, const char *text);
    int (*strings_json)(const char *group, const char *json, size_t len);
    int (*clear)(const char *group);
    int (*refresh)(void);
} SwoftyCharacters;

/* Career wizard control (swofty/career_wizard.hpp). Present on cores that have it, NULL otherwise;
   SWOFTY_API_CAREER_WIZARD marks a header that declares the table. Every entry is keyed by the data
   group of the career content tile the wizard was opened from (wizard state +0x128). starts_in_f1()
   answers yes for the group (no F2 choice, no team-icons step). tile_route() makes the tile open
   route `to` instead of `from` (NULL or "" for any route); the route must exist in the front end's
   routes. replace_step() pushes step `with` where the wizard would push `step`; force_option()
   records option `with` where the player picked `option`. confirm_route() makes the confirm step
   open `to` instead of `from`. hide_driver_tab() drops a Choose Driver header tab. Passing the
   stock value back (on 0, with == step, to NULL) drops an entry. clear() drops every entry of the
   group that the calling module made. group() names the data group of the last career tile. */
#define SWOFTY_API_CAREER_WIZARD 1
typedef struct SwoftyCareerWizard {
    int (*available)(void);
    int (*group)(char *out, size_t cap);
    int (*starts_in_f1)(const char *group, int on);
    int (*tile_route)(const char *group, const char *from, const char *to);
    int (*replace_step)(const char *group, uint32_t step, uint32_t with);
    int (*force_option)(const char *group, uint32_t option, uint32_t with);
    int (*confirm_route)(const char *group, const char *from, const char *to);
    int (*hide_driver_tab)(const char *group, const char *tab, int on);
    int (*clear)(const char *group);
} SwoftyCareerWizard;

/* Wizard choices (swofty/career_wizard.hpp, standard library 1.11, experimental), from the core export
   SwoftyCoreCareerWizardChoices; not a SwoftyApi field. Table version 1. A choice is a tile added to a stock step of
   one data group's career wizard. Its press pushes option (0x20..0xff, bytes the game's own options never use), fires
   career.wizard.choice, then opens route (a link of the step's route group; NULL or "" for the route of the step the
   wizard pushed). The wizard pushes next_step after option (0: the step the game pushes after its own Create a Team
   option). id is the tile id ([a-z0-9_]); title and description are the tile's lng keys; chosen is the lng key of
   its breadcrumb row on the confirm step (NULL or "": none). The tile shows only in wizards whose options hold
   needs_option (0: every wizard of the group; 3: My Team). Version 1 takes choices on step 16 (team icons) only;
   while a group has one there that shows, the wizard shows step 16 even where the game would skip it.
   remove drops the calling addon's choice. picked: 1 when the running wizard's options hold option, 0 when not.
   chosen_text: the breadcrumb row of option reads text (UTF-8) for the running wizard; NULL or "" goes back to the
   choice's chosen key. step_route fires the route of the running wizard's last step from the screen whose view
   model is vm (a wizard step or a screen a choice opened). */
#define SWOFTY_CAREER_WIZARD_CHOICES_VERSION 1
typedef struct SwoftyWizardChoice {
    uint32_t size;
    uint32_t step;
    uint32_t option;
    uint32_t next_step;
    const char *group;
    const char *id;
    const char *title;
    const char *description;
    const char *chosen;
    const char *route;
    uint32_t needs_option;
} SwoftyWizardChoice;

typedef struct SwoftyCareerWizardChoices {
    uint32_t version;
    int (*available)(void);
    int (*add)(const SwoftyWizardChoice *choice);
    int (*remove)(const char *group, const char *id);
    int (*picked)(uint32_t option);
    int (*chosen_text)(uint32_t option, const char *text);
    int (*step_route)(void *vm);
} SwoftyCareerWizardChoices;

/* Era picker boxes (swofty/era.hpp). Present on cores that have them, NULL otherwise; the table is read
   only when the core exports SwoftyCoreEra, and SWOFTY_API_ERA marks a header that declares it. A box
   is a box in the Addons row of the Grand Prix / Time Trial era picker that selects entrant_list, which
   must be in the entrant lists of the core's host setup mode swofty_f1; the core skips, with a log
   line, a box whose list the screen's mode does not offer there. title is a lng_* key (NULL or "" for
   lng_<entrant_list>), image a texture path (NULL or "" for
   #overrides.home_screen.tiles_solo_6x6[<entrant_list>]), order sorts the boxes (then registration
   order). time_trial_entrant_list (since SWOFTY_API_ERA 2; NULL or "" for entrant_list) is the list the
   box selects on a Time Trial picker; it must be in swofty_f1's entrant lists too. On a Time Trial
   picker the core skips a box whose list holds more than 23 cars. only (since SWOFTY_API_ERA 3) is
   SWOFTY_ERA_ONLY_ANY (0, both pickers), SWOFTY_ERA_ONLY_GRAND_PRIX or SWOFTY_ERA_ONLY_TIME_TRIAL: the
   core leaves the box off the other picker; any other value is refused. A core that exports no
   SwoftyCoreEraOnly ignores the field. A descriptor that ends before time_trial_entrant_list (size
   0x28) is read without it, one that ends before only (size 0x30) without only. Strings are copied. */
#define SWOFTY_API_ERA 3
#define SWOFTY_ERA_ONLY_ANY 0
#define SWOFTY_ERA_ONLY_GRAND_PRIX 1
#define SWOFTY_ERA_ONLY_TIME_TRIAL 2
typedef struct SwoftyEraBox {
    uint32_t size;
    const char *entrant_list;
    const char *title;
    const char *image;
    int32_t order;
    const char *time_trial_entrant_list;
    uint32_t only;
} SwoftyEraBox;

typedef struct SwoftyEra {
    int (*available)(void);
    int (*add_box)(const SwoftyEraBox *box);
    int (*count)(void);
} SwoftyEra;

/* Standard library 1.6 (API v9): the registry, hook points and services. Each table is appended to
   SwoftyApi and also returned by a core export (SwoftyCoreRegistry, SwoftyCoreHooks, SwoftyCoreServices),
   so an addon built against this header also loads on an older core and reads the three libraries as
   unavailable there. A table's version is the number of the last layout the core fills; fields are only
   ever appended. Results are the SWOFTY_ASSET_* codes plus SWOFTY_TOO_SMALL: *len then holds the size
   needed, and the caller retries with a bigger buffer. The core copies every string and JSON text it is
   given; values come back in the caller's buffer. A refusal leaves its reason in last_error for the
   calling thread. Records, edits and selectors cross the ABI as JSON text: a record is its struct's
   SWOFTY_RECORD fields by name, a Ref is the record's full id ("game/ferrari_2025") or null, a keyed
   list is an array matched by its x-key fields, and a pointer names a keyed element as "slot=1"
   ("/teams/slot=1/seats/0"). Selectors (layer filters, handler scopes) are a JSON array whose entries
   must all match: {"content": id}, {"content_exact": id}, {"owner": addon}, {"data_group": name},
   {"mode": "time_trial"}, {"session_type": ["race"]}, {"track": id}, {"year": [from, to]},
   {"setup_mode": id}, {"vehicle_package": id}, {"entrant_list": name}, {"any": [selector, ...]}, {"not": selector}. */
#define SWOFTY_REGISTRY_VERSION 1
#define SWOFTY_HOOKS_VERSION 1
#define SWOFTY_SERVICES_VERSION 1

enum { SWOFTY_TOO_SMALL = 4 };

enum { SWOFTY_SCOPE_GLOBAL = 0, SWOFTY_SCOPE_PROFILE = 1, SWOFTY_SCOPE_CAREER = 2, SWOFTY_SCOPE_AUTOMATIC = 3 };
enum { SWOFTY_APPLIES_BOOT = 0, SWOFTY_APPLIES_CONTENT = 1, SWOFTY_APPLIES_SESSION = 2, SWOFTY_APPLIES_READ = 3 };
enum {
    SWOFTY_STATUS_OK = 0,
    SWOFTY_STATUS_NO_RECORD = 1,
    SWOFTY_STATUS_NO_REGISTRY = 2,
    SWOFTY_STATUS_INVALID = 3,
    SWOFTY_STATUS_LATE = 4,
};
enum { SWOFTY_PHASE_BEFORE = 0, SWOFTY_PHASE_REPLACE = 1, SWOFTY_PHASE_AFTER = 2 };
enum { SWOFTY_POINT_NOTIFY = 0, SWOFTY_POINT_MODIFY = 1, SWOFTY_POINT_CANCEL = 2 };

typedef struct SwoftyText {
    const char *data;
    size_t size;
} SwoftyText;

typedef int (*SwoftyProvideFn)(void *user, const char *registry, const char *id, char *out, size_t cap, size_t *len);
typedef void (*SwoftyListFn)(void *user, const char *registry, void (*add)(void *ctx, const char *id), void *ctx);
typedef void (*SwoftyRecordFn)(void *user, const char *registry, const char *id);
typedef int (*SwoftyConvertFn)(void *user, SwoftyText in, char *out, size_t cap, size_t *len);
typedef void (*SwoftyCheckFn)(void *user, SwoftyText value, void (*error)(void *ctx, const char *path, const char *msg),
                              void *ctx);
typedef int (*SwoftyEditFn)(void *user, SwoftyText in, char *out, size_t cap, size_t *len);
typedef int (*SwoftyMatchFn)(void *user, SwoftyText base);

/* One layer, as layer_ex takes it. id names one record; otherwise the layer is a selector over every
   record that passes all of match (run on the base value), prefix, tag (with tag_field, the JSON pointer
   of a Ref field whose target must be in the tag; NULL for the record itself) and is not in except.
   The change is edit (code) or patch (a JSON merge patch with keyed arrays and $delete). in is a
   selector array (LayerHandle::in), empty for everywhere. */
typedef struct SwoftyLayerDesc {
    uint32_t size;
    uint32_t scope;
    const char *registry;
    const char *id;
    SwoftyMatchFn match;
    void *match_user;
    const char *prefix;
    const char *const *except;
    size_t except_count;
    const char *tag;
    const char *tag_field;
    SwoftyText in;
    SwoftyEditFn edit;
    void *user;
    SwoftyText patch;
} SwoftyLayerDesc;

/* Registry table, version 1. declare: a registry's schema (JSON Schema subset with x-registry, x-version,
   x-applies, x-snapshot, x-snapshot-budget, x-key, x-ref); idempotent, the core keeps the highest minor of
   each major and its own schema for the registries it owns. add, variant, provide: records under the
   calling addon's own keys, the id comes back as "<addon id>/<key>". layer, layer_fn, layer_select,
   layer_ex: changes to any record, run on its effective value in load order. get takes
   "<name>@<major>" or "<name>". status returns a SWOFTY_STATUS_* value (not a result code). first and
   next list ids under a prefix in id order. option is the calling addon's option; called inside an
   edit it also records that the edit re-runs when the option changes. layer_ex returns the layer's
   handle; layer_in narrows it to where its selector array matches (refused on an Applies::boot
   registry). protect names fields of an own record that other addons' selectors skip. tag_* work on
   shared tags ("c/f1_cars"); tag_members writes a JSON array of ids. variant_patch is variant with a
   JSON merge patch. stat_id is the record's allocated stat id. */
typedef struct SwoftyRegistry {
    uint32_t version;
    int (*available)(void);
    int (*declare)(const char *registry, SwoftyText schema_json);
    int (*check)(const char *registry, SwoftyCheckFn fn, void *user);
    int (*adapter)(const char *registry, uint32_t from_major, uint32_t to_major, SwoftyConvertFn up,
                   SwoftyConvertFn down, void *user);
    int (*provide)(const char *registry, const char *id, SwoftyText value_json);
    int (*provide_fn)(const char *registry, SwoftyProvideFn fn, SwoftyListFn list, void *user);
    int (*invalidate)(const char *registry, const char *id);
    int (*layer)(const char *registry, const char *id, SwoftyText patch_json, uint32_t scope);
    int (*clear_layer)(const char *registry, const char *id, uint32_t scope);
    int (*get)(const char *registry_at_major, const char *id, char *out, size_t cap, size_t *len);
    int (*status)(const char *registry, const char *id);
    int (*origin)(const char *registry, const char *id, const char *pointer, char *addon, size_t cap);
    int (*first)(const char *registry, const char *prefix, char *id, size_t cap);
    int (*next)(const char *registry, const char *prefix, const char *after, char *id, size_t cap);
    int (*watch)(const char *registry, SwoftyRecordFn fn, void *user, uint32_t *token);
    int (*unwatch)(uint32_t token);
    int (*last_error)(char *out, size_t cap);
    int (*add)(const char *registry, const char *key, SwoftyText value_json, char *id, size_t cap);
    int (*variant)(const char *registry, const char *key, const char *base_id, SwoftyEditFn edit, void *user,
                   char *id, size_t cap);
    int (*layer_fn)(const char *registry, const char *id, SwoftyEditFn edit, void *user, uint32_t scope);
    int (*layer_select)(const char *registry, SwoftyMatchFn match, const char *prefix, const char *const *except,
                        size_t except_count, SwoftyEditFn edit, void *user, uint32_t scope);
    int (*option)(const char *id, uint32_t type, SwoftySettingValue *out);
    int (*migrate)(const char *registry, uint32_t from_major, uint32_t to_major, SwoftyConvertFn fn, void *user);
    int (*layer_ex)(const SwoftyLayerDesc *desc, uint32_t *layer);
    int (*layer_in)(uint32_t layer, SwoftyText selectors_json);
    int (*protect)(const char *registry, const char *id, const char *const *fields, size_t count);
    int (*tag_add)(const char *registry, const char *tag, const char *id);
    int (*tag_contains)(const char *registry, const char *tag, const char *id, int *out);
    int (*tag_members)(const char *registry, const char *tag, char *out, size_t cap, size_t *len);
    int (*variant_patch)(const char *registry, const char *key, const char *base_id, SwoftyText patch_json, char *id,
                         size_t cap);
    int (*stat_id)(const char *registry, const char *id, int64_t *out);
} SwoftyRegistry;

/* One call of a hook point or event, as a SwoftyHookFn sees it. payload is the point's struct, which
   starts with uint32_t size and uint32_t payload_version. replaced is set by the core after the replace
   phase. context is the moment's context, for the hooks table's context and context_in. */
typedef struct SwoftyHookCall {
    uint32_t size;
    uint32_t phase;
    const char *point;
    void *payload;
    int replaced;
    const void *context;
} SwoftyHookCall;

typedef int (*SwoftyHookFn)(void *user, SwoftyHookCall *call);

/* Hooks table, version 1. Events are hook points: attach a handler to a phase (SWOFTY_PHASE_*) with a
   priority (higher first); in the replace phase a non-zero return means handled. attach_in also takes a
   selector array: the core calls the handler only where it matches. define declares an addon point
   under the addon's own id (define_in with its kind, SWOFTY_POINT_*, and the scope it fires in). fire
   runs the chain on payload; *replaced is non-zero when a replace handler handled it. live is OK when
   the point is installed and runs its subscribers. context writes one part of a call's context as JSON:
   "mode", "content", "career", "weekend", "session", "player", "participants", or "record:<registry>";
   context_in sets *out to 1 when the context matches the selector array. */
typedef struct SwoftyHooks {
    uint32_t version;
    int (*available)(void);
    int (*live)(const char *point, uint32_t *payload_version);
    int (*attach)(const char *point, uint32_t phase, int32_t priority, SwoftyHookFn fn, void *user, uint32_t *token);
    int (*detach)(uint32_t token);
    int (*define)(const char *point, uint32_t payload_version);
    int (*fire)(const char *point, void *payload, int *replaced);
    int (*attach_in)(const char *point, uint32_t phase, int32_t priority, SwoftyText selectors_json, SwoftyHookFn fn,
                     void *user, uint32_t *token);
    int (*define_in)(const char *point, uint32_t payload_version, uint32_t kind, SwoftyText scope_json);
    int (*context)(const void *context, const char *part, char *out, size_t cap, size_t *len);
    int (*context_in)(const void *context, SwoftyText selectors_json, int *out);
} SwoftyHooks;

typedef void (*SwoftyServiceFn)(void *user, const void *table, size_t size, uint32_t version);

/* Services table, version 1. publish: a table of function pointers under a name and version (the table
   starts with uint32_t size and stays valid while the addon is loaded). when: fn runs on the flow thread
   once a table of that name, of at least min_version and min_size, is published; at once when it
   already is. */
typedef struct SwoftyServices {
    uint32_t version;
    int (*available)(void);
    int (*publish)(const char *name, uint32_t version, const void *table, size_t size);
    int (*when)(const char *name, uint32_t min_version, size_t min_size, SwoftyServiceFn fn, void *user);
} SwoftyServices;

/* Career operations (standard library 1.6), from the core export SwoftyCoreCareerOps; not a SwoftyApi
   field. Table version 1. Every call runs on the game's flow thread (an events, hook or on_frame callback;
   SWOFTY_ASSET_LATE from any other thread), reports SWOFTY_ASSET_UNAVAILABLE and logs the binding when one
   it needs does not resolve on the running build, and writes one [career-ops] log line.
   driver_stat: a driver reference ("game/<label>", "person/<label>") to the stat id of the drivers table row
   with that label. set_slots: a data group's career team slots, slot N (1-based) racing as team stat
   team_stats[N-1]; apply_lineup reads it for a season record. apply_lineup takes a JSON request, either
   {"season": <a career.season record>} (the core plans the seats) or {"lineup": {...}} (the seats, releases,
   numbers, cars and looks in stat ids, run as given), and writes a JSON report to out (SWOFTY_TOO_SMALL:
   *len holds the size needed). set_driver_ratings: one driver's base values of count statistics by game
   stat id (experience 0, racecraft 1, awareness 3, pace 4, focus 5). swap_drivers: two seated drivers
   exchange seats. Stat ids are the upper 16 bits of the game's keys.
   Table version 2 adds report_season: the addon that owns the active career's data group (its career
   content or career.mode record) says the season at the Championship's season_index is year; the core
   then fires career.season.start once per career and year, activates the season's records and freezes
   its snapshot. Any other caller gets SWOFTY_REFUSED; no career loaded, SWOFTY_ASSET_LATE. A report from
   off the flow thread also gets SWOFTY_ASSET_LATE, and the core runs it at the next flow tick.
   Table version 3 adds apply_teams: the request {"season": <a career.season record>}; each listed slot
   (1-12) races as its team (the data group's slot table, the Championship's participants), and a team
   with no career rows gets them, built from its donor's (contracts, R&D, standings, initial cash, renown
   and the side data found by team label); an empty team leaves the slot out of the Championship. The
   report has apply_lineup's shape, counted per slot. A core that has not implemented it leaves it NULL. The
   request {"start": {"data_group": "<group>", "year": <start season>}} dresses the slot rows of that season's
   added teams (a slot naming a team.identity an addon made) for the new-career wizard, and year 0 takes the dress
   off; the season start then dresses the same rows the same way. The report counts "dressed" and "undressed".
   Table version 4 adds set_seat, set_car_number and set_track_fuel. set_seat takes {"driver": <stat>,
   "team": <stat> or "slot": <1-based slot of the loaded career's data group>, "seat": 0 or 1, "car": <stat,
   optional>}: the driver takes that race seat in Driver Career; the seat's driver takes his old seat, or
   leaves the grid when he had none. The report is apply_lineup's with "holder": "swapped", "released" or
   "none". set_car_number: the driver's racing number (1-99) on his career row and the current weekend's
   copy; a number another row holds is SWOFTY_REFUSED unless flags has SWOFTY_NUMBER_SWAP, which gives that
   row the driver's old number. set_track_fuel takes {"track": "<code>" or "*", "set": "<data set>",
   "from": "<data set>"} (the fuel of the same track in another data set: burn per lap, race fuel rows and
   qualifying fuel), {"track", "set", "burn_per_lap": <kg>}, or {"copy": [{"set", "from"}, ...], "track"}
   (every pair checked before anything is written), or {"restore": true}; "why" names the reason in the
   log. The data sets are f1_2025, sprint_f1_2025, f1_2026 and sprint_f1_2026. The core puts the bytes
   back on career.unloaded and on restore. Table version 5 adds set_logo(team_id, logo_id): the team.identity
   record's logo for the rest of the session is the team.logo record (both ids as the registry spells them);
   SWOFTY_REFUSED when either record does not exist.
   Table version 6 adds set_look: the driver (a driver reference: "game/<label>", "person/<key>" or an addon's
   driver.identity id) wears the look (a look reference: "game/<label>" or an addon's driver.look id) in Driver
   Career: his entrant row's look, which every place that shows his body reads (grid presentation, portraits,
   cutscenes, the garage). The call refuses a look the game did not load (SWOFTY_ASSET_INVALID) and a driver the
   career does not seat. The report is one [career-ops] log line.
   Table version 7 adds current_round and team_stat. current_round: the loaded Driver Career's Championship
   season (season_index, 0 the first) and its current race weekend: round is the 1-based position of the weekend
   the career is at (the next race to run) and rounds the season's weekend count; SWOFTY_ASSET_LATE when no
   career is loaded or its season has no built weekends yet (also while the career is busy). team_stat: a team
   reference ("game/<label>", or an addon's team.identity id) to the stat id of the teams table row with that
   label; SWOFTY_ASSET_INVALID when the game has no such row. Version 7 also adds
   set_dropped_scores(data_group, best): while the loaded career is filed under data_group, the drivers'
   championship counts each driver's best `best` results (0 counts every result): the cumulative totals, and so
   the order, use the counted sum of the best per-round totals; the constructors' championship and the
   per-session points stay gross.
   Table version 8 adds standings: the loaded career's current season's drivers' championship as JSON,
   {"season": season_index, "rounds": n, "drivers": [{"driver": driver stat, "position": 1-based, "points": total,
   "rounds": [{"points": that round's points, "finishes": [{"session": id, "position": 1-based, "status": n}]}]}]},
   the drivers in the game's order (the order and the totals of its standings table, dropped scores included).
   A round's points add up its sessions' points; its finishes are the driver's result in each of its results
   sessions, with the game's status (points score at 0 and 1). Call it on the flow thread; SWOFTY_ASSET_LATE
   when no career is loaded (also while it is busy), SWOFTY_ASSET_UNAVAILABLE on a build the read is not proven
   on, SWOFTY_TOO_SMALL with *len set to the size when cap is too small. */
#define SWOFTY_CAREER_OPS_VERSION 8
enum { SWOFTY_REFUSED = 5 };
enum { SWOFTY_NUMBER_SWAP = 1 };

typedef struct SwoftyCareerOps {
    uint32_t version;
    int (*available)(void);
    int (*driver_stat)(const char *driver_ref, uint32_t *out);
    int (*set_slots)(const char *data_group, const uint32_t *team_stats, size_t count);
    int (*apply_lineup)(SwoftyText request_json, char *report, size_t cap, size_t *len);
    int (*set_driver_ratings)(uint32_t driver_stat, const uint16_t *stat_ids, const float *values, size_t count);
    int (*swap_drivers)(uint32_t a_stat, uint32_t b_stat);
    int (*report_season)(int32_t year, int32_t season_index);
    int (*apply_teams)(SwoftyText request_json, char *report, size_t cap, size_t *len);
    int (*set_seat)(SwoftyText request_json, char *report, size_t cap, size_t *len);
    int (*set_car_number)(uint32_t driver_stat, int32_t number, uint32_t flags);
    int (*set_track_fuel)(SwoftyText request_json, char *report, size_t cap, size_t *len);
    int (*set_logo)(const char *team_id, const char *logo_id);
    int (*set_look)(const char *driver_ref, const char *look_ref);
    int (*current_round)(int32_t *season_index, int32_t *round, int32_t *rounds);
    int (*team_stat)(const char *team_ref, uint32_t *out);
    int (*set_dropped_scores)(const char *data_group, uint32_t best);
    int (*standings)(char *json, size_t cap, size_t *len);
} SwoftyCareerOps;

/* Career saves (standard library 1.7.0, experimental), from the core export SwoftyCoreCareerSaves; not a
   SwoftyApi field. Table version 1. The core keeps a career index in the launcher's data folder
   ($DATA/careers/index.json, written at each profile load, career.loaded and profile save) and, beside it,
   one data file per career and addon ($DATA/careers/data/<career>/<addon>.json). index: the career index as
   JSON, {"version": 1, "careers": [{"career", "mode", "content", "team", "driver", "season", "round",
   "last_saved", "addons": [{"id", "need", "why"}], "status"}]}, written to json (SWOFTY_TOO_SMALL: *len holds
   the size needed). current: the loaded career's id, SWOFTY_ASSET_LATE with no career loaded. describe: a JSON
   request {"driver", "team", "season", "round", "label"} (every key optional) naming the loaded career for the
   index. need: the loaded career needs the addon (a version range, may be empty) for the reason; the index
   lists it and the launcher warns before Play when the addon is off. data_get/data_set/data_remove: an addon's
   own JSON for a career, versioned by the addon (the version is stored and handed back; the addon migrates).
   data_set is refused (SWOFTY_REFUSED) for a career the index does not know; data_get on a career with no data
   reports SWOFTY_ASSET_INVALID. missing: the careers the index knew that the last profile load did not find,
   as the index's career records. Calls from any thread. */
#define SWOFTY_CAREER_SAVES_VERSION 1

typedef struct SwoftyCareerSaves {
    uint32_t version;
    int (*available)(void);
    int (*index)(char *json, size_t cap, size_t *len);
    int (*current)(char *id, size_t cap, size_t *len);
    int (*describe)(SwoftyText request_json);
    int (*need)(const char *addon, const char *range, const char *why);
    int (*data_get)(const char *career, const char *addon, char *json, size_t cap, size_t *len, uint32_t *version);
    int (*data_set)(const char *career, const char *addon, uint32_t version, SwoftyText json);
    int (*data_remove)(const char *career, const char *addon);
    int (*missing)(char *json, size_t cap, size_t *len);
} SwoftyCareerSaves;

/* Championship standings (standard library 1.10, experimental), from the core export SwoftyCoreStandings; not a
   SwoftyApi field. Table version 1. The loaded Driver Career's or My Team's current season: the drivers' and the
   constructors' championships in the game's order with the game's totals (the dropped scores rule included for the
   drivers), and where the season is. The core reads them on the game's flow thread about once a second while a career
   is loaded and every call copies from that snapshot, so the calls are cheap and work from any thread.
   season: the snapshot's facts; seq changes whenever the snapshot does. round is the weekend the career is at (the
   next race to run, 1-based) and rounds the season's weekend count, both 0 while the season has no built weekends;
   scored counts the rounds with points or results and raced the rounds whose main race has results; flags has
   SWOFTY_STANDINGS_COMPLETE once the last round's main race has results. year is the season's year as the career's
   content reported it (career::report_season), 0 when none did.
   drivers and constructors: up to cap rows into out and the row count into *count (out may be NULL with cap 0 to ask
   for the count). A row's points are the game's total, round_points the points each round gave (calendar order; a
   round past SWOFTY_STANDINGS_MAX_ROUNDS is in the total only). wins and podiums count main-race finishes in first and
   in the top three with a status that scores (0 or 1); the main race is the round's last race session (a sprint
   weekend's sprint is not). A driver row names the driver (driver stat id), the team he races for now or, off the
   grid, the team of his last round, and his racing number (0 when it is not known); a constructors row has driver
   SWOFTY_STANDINGS_NONE, race number 0, and the wins and podiums of the drivers it fielded in each round. The player's
   row has SWOFTY_STANDINGS_PLAYER in flags. Before the first scored session the drivers list is empty and the
   constructors list holds the game's season-start order on 0 points.
   Every call but points_system reports SWOFTY_ASSET_LATE while no career is loaded (also in Grand Prix and the other
   modes) and before the first read, and SWOFTY_ASSET_UNAVAILABLE on a build the read is not proven on.
   Table version 2 adds points_system (a table of version 1 ends at constructors): the championship points system the
   running session scores by, read from the session's own setup when it starts. It answers in every mode that scores a
   race, a Grand Prix and a career included, and SWOFTY_ASSET_LATE when no such session runs. race and sprint hold the
   points per finishing position, first place first, with the trailing zeros cut: race_count and sprint_count are the
   positions that score, and sprint_count is 0 when the weekend has no sprint. fastest_lap_bonus is the point the fastest
   lap adds and fastest_lap_limit the lowest finishing position that earns it (10), both 0 when the system has no
   fastest lap point. source is SWOFTY_POINTS_FROM_GAME for one of the game's own presets (preset is its index in the
   game's list, -1 when it is not known) and SWOFTY_POINTS_FROM_BOX for the preset a box's rules.points (session.points)
   added (box holds the points rule's id). The table is that of the race; the sprint's is the sprint weekend's. */
#define SWOFTY_STANDINGS_VERSION 2
#define SWOFTY_STANDINGS_MAX_ROUNDS 32
#define SWOFTY_POINTS_MAX_PLACES 32
#define SWOFTY_POINTS_BOX_MAX 64
enum { SWOFTY_POINTS_FROM_GAME = 1, SWOFTY_POINTS_FROM_BOX = 2 };
#define SWOFTY_STANDINGS_NONE 0xffffffffu
enum { SWOFTY_STANDINGS_PLAYER = 1 };
enum { SWOFTY_STANDINGS_COMPLETE = 1 };

typedef struct SwoftyStandingsSeason {
    uint64_t seq;
    uint32_t mode;
    int32_t year;
    int32_t season_index;
    int32_t round;
    int32_t rounds;
    int32_t scored;
    int32_t raced;
    uint32_t flags;
    uint32_t drivers;
    uint32_t constructors;
    uint32_t reserved[4];
} SwoftyStandingsSeason;

typedef struct SwoftyStandingsRow {
    uint32_t driver;
    uint32_t team;
    int32_t position;
    int32_t points;
    int32_t wins;
    int32_t podiums;
    uint8_t race_number;
    uint8_t flags;
    uint8_t pad[2];
    int32_t round_points[SWOFTY_STANDINGS_MAX_ROUNDS];
    uint32_t reserved[1];
} SwoftyStandingsRow;

typedef struct SwoftyPointsSystem {
    uint32_t source;
    int32_t preset;
    uint32_t race_count;
    uint32_t sprint_count;
    int32_t fastest_lap_bonus;
    int32_t fastest_lap_limit;
    uint32_t reserved[2];
    int32_t race[SWOFTY_POINTS_MAX_PLACES];
    int32_t sprint[SWOFTY_POINTS_MAX_PLACES];
    char box[SWOFTY_POINTS_BOX_MAX];
} SwoftyPointsSystem;

typedef struct SwoftyStandings {
    uint32_t version;
    int (*available)(void);
    int (*season)(SwoftyStandingsSeason *out);
    int (*drivers)(SwoftyStandingsRow *out, uint32_t cap, uint32_t *count);
    int (*constructors)(SwoftyStandingsRow *out, uint32_t cap, uint32_t *count);
    int (*points_system)(SwoftyPointsSystem *out); /* version 2 */
} SwoftyStandings;

/* My Team (standard library 1.11, experimental), from the core export SwoftyCoreMyTeam; not a SwoftyApi field.
   Table version 1. Every call returns SWOFTY_ASSET_OK, SWOFTY_ASSET_LATE (no My Team career loaded or being created),
   SWOFTY_ASSET_UNAVAILABLE (a game function it needs does not resolve on the running build) or SWOFTY_ASSET_INVALID.
   The json calls write UTF-8 JSON into json (cap bytes) and its length into *len; a cap too small (or json NULL)
   returns SWOFTY_TOO_SMALL with *len set.
   team: the loaded My Team career's team. team_kind 0 is a game database team (an adopted team or an icon team), 1 a
   created team; flags has SWOFTY_MY_TEAM_EXISTING when the career runs an adopted existing team.
   grid_teams: the real teams of a career data group (f1_career_2025, f1_career_2026):
   [{"team": stat, "label": "...", "name": "...", "drivers": [{"driver": stat, "label": "...", "name": "..."}]}].
   adopt: makes a real team the team of the My Team career being created in this wizard run:
   {"team": stat or label, "teammate": stat or label, "driver": stat or label}; the teammate is the real driver who
   stays; driver (optional) is the driver the player races as, who may be off the team (a teamless driver the
   adoption seats), and a teamless teammate is seated with him in place of the team's own drivers.
   adoption: the pending adoption (wizard) or the loaded career's, as {"team", "teammate", "driver", "data_group",
   "state"}.
   clear_adoption: drops a pending adoption.
   The economy calls (cash .. snapshot) act on the loaded career's player team (its one human entrant) and run on the
   game's flow thread (SWOFTY_ASSET_LATE from another thread or with no career loaded); a write the game did not apply
   as asked returns SWOFTY_REFUSED. Writes go the game's way: cash as a My Team reward bank transaction, resource points
   through the game's wallet adjust, renown and sponsor loyalty as the game's award messages, facilities by completing
   upgrade nodes as a finished build does. Cash, facilities, renown and sponsors are My Team only
   (SWOFTY_ASSET_UNAVAILABLE in Driver Career); resource points work in both modes (the driver's wallet in Driver
   Career). cash: the bank balance Team HQ shows. add_cash: a non-zero 32-bit amount, the balance clamped to
   0..INT32_MAX. resource_points / add_resource_points: the spendable RP wallet, clamped to 0..999999 (SWOFTY_REFUSED
   for a wallet the game marks unlimited). facilities: {"team", "team_kind", "facilities": [{"facility":
   "engineering" | "personnel" | "corporate", "phase", "workforce": {"used", "cap"}, "next_phase_at", "level",
   "highest_phase_seen", "workforce_cap_override", "nodes_total", "nodes_built", "nodes_available", "building":
   [{"node", "name", "days", "days_left"}], "nodes": [{"node", "name", "status": "locked" | "available" | "building" |
   "built", "phase", "workforce", "cost", "days", "days_left"}]}], "teams": [{"team", "team_kind", "player", "phases":
   {"engineering": n, ...}, "levels": {"engineering": n, ...}}]}; "phase" and "workforce" are the Phase and workforce
   used / cap Team HQ shows, "level" the highest node phase built. set_facility: {"facility": name or 0..2, "phase":
   n} builds that facility's upgrades, lowest phase first, until Team HQ shows Phase n; {"facility", "level": 1..4}
   builds every upgrade up to that node phase; {"complete": true} (with an optional "facility" and "node") finishes
   the builds in progress. renown: the team's renown points and level (the renown
   tiers they reach). add_renown: points to add (clamped to 0..100000). add_sponsor_loyalty: loyalty for the primary
   sponsor, 1..100000, reason 0..5 (race weekend primary, race weekend secondary, seasonal goal, facility request,
   department event, activity). snapshot: {"mode", "team", "team_kind", "driver", "cash": {"balance", "accounts":
   [{"category", "balance", "minimum"}], "history": [{"type", "amount", "day"}]}, "resource_points": {"points", "per":
   "team" | "driver", "unlimited"}, "renown": {"points", "level", "tiers"}, "facilities": {"engineering": phase, ...},
   "facility_levels": {"engineering": level, ...},
   "sponsors": {"primary", "list": [{"sponsor", "name", "active", "slot", "loyalty", "level", "max_loyalty"}]},
   "cost_cap": {"season", "seasons": [{"season", "expenses", "cost_cap", "modifier"}]}}, null for a part the mode
   does not have.
   The setup calls (hide_setup_tile, skip_setup_question, setup_text) shape the My Team setup after a wizard choice's
   pick and hold while the running wizard holds that choice's option (SWOFTY_ASSET_LATE when it holds none);
   the core drops them once it no longer does. skip_setup_question: "facilities" or "car_development", the Background
   tile's middle questions (SWOFTY_ASSET_INVALID for another name); a skipped question takes its first card as the
   answer. setup_text: a lng_* key the game shows with text while the hold lasts; NULL or "" text drops it.
   Table version 2 adds the Team Principal move (flow thread, a loaded My Team career). switch_team moves the player
   to an AI race seat of team to_team (stat id; to_kind 0 a database team, 1 a created team): the human entrant row,
   the owner maps and the facilities' ai_auto flags change hands, and everything else (bank, resource points, R&D,
   facilities, sponsors, renown, cost cap) stays with its team. flags SWOFTY_MY_TEAM_RELEASE_OLD also releases every
   row left on the old team to free agency, for a team that is about to close. json (NULL or cap bytes; 512 is plenty,
   *len is its size without the NUL and nothing is written when it does not fit; the move is never repeated) is {"ok", "code", "error", "from": {"team", "kind"}, "to": {"team", "kind"},
   "driver", "released"}. A move fires my_team.team_switched; a refused one leaves the career as it was
   (SWOFTY_REFUSED). offers opens the game's confirm popup with Team Principal offers: request_json {"title", "text",
   "forced", "flags", "offers": [{"team" (stat id or label), "kind", "name", "line"}]}; *token (may be NULL) is the id
   the my_team.offer_result event carries once the player has chosen. forced: there is no way out, the popup comes back
   until an offer is accepted. Accepting calls switch_team with flags. */
#define SWOFTY_MY_TEAM_VERSION 2
enum { SWOFTY_MY_TEAM_EXISTING = 1 };
/* switch_team flags. */
enum { SWOFTY_MY_TEAM_RELEASE_OLD = 1 };

typedef struct SwoftyMyTeamInfo {
    uint32_t size;
    uint32_t team_stat;
    uint32_t team_kind;
    uint32_t vehicle_stat;
    uint32_t vehicle_kind;
    uint32_t flags;
    char data_group[64];
    char team_label[64];
    char team_name[64];
} SwoftyMyTeamInfo;

typedef struct SwoftyMyTeam {
    uint32_t version;
    int (*available)(void);
    int (*team)(SwoftyMyTeamInfo *out);
    int (*grid_teams)(const char *data_group, char *json, size_t cap, size_t *len);
    int (*adopt)(SwoftyText request_json);
    int (*adoption)(char *json, size_t cap, size_t *len);
    int (*clear_adoption)(void);
    int (*pick_team)(SwoftyText request_json);
    int (*hide_setup_tile)(const char *tile, int on);
    int (*cash)(int64_t *balance);
    int (*add_cash)(int64_t amount);
    int (*resource_points)(int64_t *points);
    int (*add_resource_points)(int64_t amount);
    int (*facilities)(char *json, size_t cap, size_t *len);
    int (*set_facility)(SwoftyText request_json);
    int (*renown)(double *points, int32_t *level);
    int (*add_renown)(double delta);
    int (*add_sponsor_loyalty)(int32_t amount, uint32_t reason);
    int (*snapshot)(char *json, size_t cap, size_t *len);
    int (*skip_setup_question)(const char *question, int on);
    int (*setup_text)(const char *key, const char *text);
    int (*switch_team)(uint32_t to_team, uint32_t to_kind, uint32_t flags, char *json, size_t cap, size_t *len);
    int (*offers)(SwoftyText request_json, uint32_t *token);
} SwoftyMyTeam;

/* My Team data groups (standard library 1.11, experimental), from the core export SwoftyCoreMyTeamGroups; not a
   SwoftyApi field. groups answers a JSON array with one object per career data group a My Team career can run on:
   {"group", "mode", "content", "owner", "stock"}. The stock My Team career comes first (stock true, content
   "game"), then every My Team content an addon registered (careers = my_team or both), in registration order, with
   its content id, the addon that registered it and its game mode label. SWOFTY_TOO_SMALL with *len set when cap
   is too small or json is NULL. */
#define SWOFTY_MY_TEAM_GROUPS_VERSION 1

typedef struct SwoftyMyTeamGroups {
    uint32_t size;
    uint32_t version;
    int (*groups)(char *json, size_t cap, size_t *len);
} SwoftyMyTeamGroups;

/* Career R&D (standard library 1.11, experimental), from the core export SwoftyCoreCareerRnd; not a SwoftyApi field.
   Every team's upgrades in both career modes (Driver Career too), and the game's own R&D transitions. Call them on
   the game's flow thread (SWOFTY_ASSET_LATE from another thread or with no career loaded); SWOFTY_ASSET_UNAVAILABLE
   on a build the calls are not proven on. JSON calls return SWOFTY_TOO_SMALL with *len set (the size without the
   NUL) when cap is too small or json is NULL. teams: {"day", "lifecycle": "research_develop_fit" | "research_only",
   "player_team", "teams": [{"team" (packed key), "team_stat", "player", "mode", "owner", "counts": {"total",
   "unavailable", "available", "in_progress", "pending_development", "in_development", "pending_fitting",
   "completed", "failed", "facility_locked"}}]}. upgrades: team -1 for the player's team or a packed team key;
   {"team", "team_stat", "player", "mode", "owner", "day", "lifecycle", "upgrades": [{"upgrade" (node hash), "car" (0 or
   1: in My Team each of the team's two cars has its own tree, so an upgrade is listed once per car; Driver Career
   has one tree, car 0), "name",
   "department": "aerodynamics" | "chassis" | "durability" | "powertrain" | "tyres", "department_id", "state":
   "unavailable" | "available" | "in_progress" | "completed" | "failed" | "invalid" | "pending_development" |
   "in_development" | "pending_fitting", "state_id", "fitted", "start_day", "end_day", "progress" (0..1, while in
   progress or in development), "cost", "days", "develop_cost", "develop_days", "adaptation", "facility_locked",
   "facility_level", "shared", "reason"}]}. A request is JSON: {"team": "player" | key, "upgrade": hash | "name":
   upgrade name | "all": true with an optional "department", "car": 0 | 1 (both cars when missing), "days": 0..365}. research and develop run the
   game's start (instant when days is 0 or missing, else ending that many days on) and, for an upgrade already in
   progress, its cancel first; RP is not charged. fit, unfit and cancel (with the game's refund) go through the R&D
   screen's purchase request handler, one upgrade on one car each (SWOFTY_ASSET_INVALID without "car" when the
   upgrade is on both cars). reset puts upgrades back to their unresearched state, as the
   game's reset does. A write returns SWOFTY_ASSET_OK when every named upgrade reached the stage, SWOFTY_REFUSED when
   one did not (the game refused, or prerequisites, a facility lock, adaptation, Tyres without the Tyres addon), and
   SWOFTY_ASSET_INVALID for a bad request; last answers the touched upgrades after the latest write on this thread,
   each with its "reason". */
#define SWOFTY_CAREER_RND_VERSION 1

typedef struct SwoftyCareerRnd {
    uint32_t size;
    uint32_t version;
    int (*teams)(char *json, size_t cap, size_t *len);
    int (*upgrades)(int64_t team, char *json, size_t cap, size_t *len);
    int (*research)(SwoftyText request_json);
    int (*develop)(SwoftyText request_json);
    int (*fit)(SwoftyText request_json);
    int (*unfit)(SwoftyText request_json);
    int (*cancel)(SwoftyText request_json);
    int (*reset)(SwoftyText request_json);
    int (*last)(char *json, size_t cap, size_t *len);
} SwoftyCareerRnd;

/* Session operations (standard library 1.6), from the core export SwoftyCoreSessionOps; not a SwoftyApi
   field. Table version 1. Every call runs on the game's flow thread and reports SWOFTY_ASSET_UNAVAILABLE
   when a game function it needs does not resolve on the running build. control: the mode (0 human, 1 AI)
   and the game's controller flag bits (PIT_LANE is bit 0) of the car with that index, read fresh from its
   controller set; SWOFTY_ASSET_LATE while the sets are not built (before the session's first build, or
   between a destroy and the next build). set_control: mode 0 or 1 for the car; the core queues it to the
   next frame when called from inside the controller swap, never applies it between the sets' destroy and
   build, and returns SWOFTY_REFUSED when a flag the core did not set keeps the car on AI. It reaches the
   game through Game_Set_VehicleController, so session.player.control fires for it. The spectator calls
   work on the session's spectator director: spectator_set_active turns the director and its HUD on or
   off; spectator_follow moves it to the car; spectator_set_camera takes 1 (TV pod) or 2 (broadcast);
   spectator_current reads the car (index, or -1 for none) and the camera (-1 for none) while the director
   is active, else SWOFTY_ASSET_LATE. Version 2 adds disqualify: it calls the game's Sess_Rules_Disqualify for the
   car on the session's rules object, which the core captures when the game initialises its rule manager; the
   car goes to the AI with the DISQUALIFIED reason. SWOFTY_ASSET_LATE before the session has a rule manager or
   while the car has no controller set, SWOFTY_ASSET_UNAVAILABLE when the binding does not resolve; queued to the
   next frame like set_control. Version 1 is the members before it and keeps its layout.
   Version 3 adds the red flag, the garages and the session clock. red_flag_show shows the game's red flag in a
   practice or qualifying session (RedFlagSystem state 1 with its countdown held, RedFlagStatusChangedMessage {1} and
   RedFlagWaved {0} posted on the game's bus, the HUD message flags_red opened, and the zone
   yellow messages flags_yellow* refused while it is out); SWOFTY_REFUSED in a race session or while a red flag is
   out, SWOFTY_ASSET_LATE with no live session. red_flag_withdraw closes the HUD messages the game still shows and resets the red flag
   this library showed (RedFlagSystem vtable slot 11); SWOFTY_ASSET_LATE when none is shown. red_flag_held answers 1 while one it showed is out.
   red_flag_frequency reads the session option red_flag_frequency (0 off, 1 reduced, 2 standard, 3 increased).
   garage_send puts the car with that vehicle id in its garage (Game_Garage_ReturnVehicleToGarage without the
   time skip, fuel or wear the pause menu's Return to Garage adds); SWOFTY_REFUSED, with no game call, for a car
   that Return to Garage refuses (pit lane record state 0 or 9..12, a return already pending at GarageSystem +0x220,
   or a record that does not read). garage_send_all does it for every car (the same call for every car of every
   garage entry), skips those cars and answers SWOFTY_REFUSED when it skipped every car. garage_exit_hold holds (1) or releases (0) the garage exit: the
   AI's garage release waits while held (the core re-asserts it every frame), and on release the next AI car leaves
   at once and the rest follow at the game's spacing; the player's garage cockpit leave commands fire
   session.garage.leave and are refused while held, and a leave already under way when the hold began is sent back
   to the garage once the car is out. garage_exit_held answers 1 while held. clock_pause and clock_resume add and
   remove the session clock's red flag pause reason (Sess_SessionTimeSystem_AddPauseReason / RemovePauseReason,
   reason 4); SWOFTY_ASSET_UNAVAILABLE for a remote clock (a network client's), where the game ignores them.
   clock_paused answers 1 while the core holds that reason. The core undoes a held red flag, garage exit and clock pause when the
   session ends. Every call that changes the game runs on the flow thread; a call from another thread is queued to
   the next frame. */
#define SWOFTY_SESSION_OPS_VERSION 3

typedef struct SwoftySessionOps {
    uint32_t version;
    int (*available)(void);
    int (*control)(uint32_t car, uint32_t *mode, uint32_t *flags);
    int (*set_control)(uint32_t car, uint32_t mode);
    int (*spectator_set_active)(int on);
    int (*spectator_follow)(uint32_t car);
    int (*spectator_set_camera)(int32_t camera);
    int (*spectator_current)(int32_t *car, int32_t *camera);
    int (*disqualify)(uint32_t car);
    int (*red_flag_show)(void);
    int (*red_flag_withdraw)(void);
    int (*red_flag_held)(void);
    int (*red_flag_frequency)(int32_t *value);
    int (*garage_send)(uint32_t car);
    int (*garage_send_all)(void);
    int (*garage_exit_hold)(int held);
    int (*garage_exit_held)(void);
    int (*clock_pause)(void);
    int (*clock_resume)(void);
    int (*clock_paused)(void);
} SwoftySessionOps;

/* Content ownership (standard library 1.8, experimental), from the core export SwoftyCoreContentOps; not a
   SwoftyApi member. owned reads whether the player owns the content behind an entitlement name such as
   "f1_2026" (the F1 2026 season content): SWOFTY_OWNERSHIP_OWNED, SWOFTY_OWNERSHIP_NOT_OWNED, or
   SWOFTY_OWNERSHIP_UNKNOWN before the game has the answer, for a name the core does not track, or on a build
   where the game binding does not resolve. The core reads the game's own answer on the flow thread and
   caches it; the call is a cache read and is safe from any thread. */
#define SWOFTY_CONTENT_OPS_VERSION 1
#define SWOFTY_OWNERSHIP_UNKNOWN 0
#define SWOFTY_OWNERSHIP_OWNED 1
#define SWOFTY_OWNERSHIP_NOT_OWNED 2

typedef struct SwoftyContentOps {
    uint32_t version;
    int (*owned)(const char *entitlement);
} SwoftyContentOps;

/* Live game state (standard library, osd), from the core export SwoftyCoreLive; not a SwoftyApi field, so
   SWOFTY_API_VERSION is unchanged and the table carries its own version. The core reads the game's memory
   (fault-free copies, verified sites only) on its frame tick into one cached snapshot; every call copies from
   that snapshot, so reads are cheap and consistent from any thread. A car is the game's vehicle id (the slot of
   g_Sess_VehicleTable), the same index as SwoftyCarOps and not the UDP participant index. car and subject
   return the same struct for any vehicle, the watched car included. Every struct starts with version and size and
   ends in reserved; a later version fills reserved and never moves an earlier member. A bit of have says the
   value behind it was read this frame; a clear bit means the game did not give it for that car and the field is
   zero, never another car's value. Calls answer SWOFTY_ASSET_UNAVAILABLE while no session is live, the build is
   not the one the offsets are from, or the group is off because a KB row it needs has no independent verify row
   yet (the core logs "live <group> off: needs <row>" once), and SWOFTY_ASSET_INVALID for a bad argument.
   Table version 7 appends driver_portrait; version 6 appends car_detail; version 5 appends tyre_icon_texture; version 4 appends images (see
   swofty/live_images.h); version 3 appends team_badge_texture. Check version >= 6 before calling car_detail and
   version >= 5 before reading tyre_icon_texture, and version >= 7 before calling driver_portrait.
   Version 2 adds driver_name and version 1 is the members up to seq; each keeps its layout, so
   check version >= 3 before calling team_badge_texture and version >= 2 before calling driver_name.
   session: the session header. car: one car by vehicle id. subject: the watched car while the spectator HUD is
   up, else the player's. turn: the official turn at that car's lap_m (SWOFTY_ASSET_UNAVAILABLE for a track
   without a table). track_turns: the whole turn list of the loaded track; count is the turns in the list on
   return, at most cap are written. team_badge: the timing tower team badge key of that car (the string after
   "#overrides.osd.timing_tower.team_badges_hud."), NUL-terminated within cap. seq: the snapshot counter, which
   changes on every refresh. driver_name (version 2): the driver name the game shows for that car, as UTF-8: the
   player's name for a car a human drives, else the display name of the driver record of the car's entrant; at most
   cap - 1 bytes, cut at a character boundary, then NUL. It reads the game's memory at the call (not the snapshot), so
   a timing tower can fetch one name per visible row.
   team_badge_texture (version 3): the texture path the race HUD timing pill binds for
   that car, NUL-terminated within cap: "#overrides.osd.timing_tower.team_badges_hud.<key>" for a catalogue team,
   "eaid://ui_package/art/textures/render_badge_<table> <index>" (or render_badge_default.tga) for a team record
   with show_custom_badge_in_UI set, or for a user-defined team's badge. My Team careers on the verified
   Steam 26566308 build use the saved assignment for the active mode and loaded career slot; an unavailable
   saved assignment is not replaced by the entrant fallback.
   SWOFTY_ASSET_UNAVAILABLE when the reference cannot be read or the path does not fit cap. */
#define SWOFTY_LIVE_VERSION 8
#define SWOFTY_LIVE_MAX_CARS 32
#define SWOFTY_LIVE_NO_GAP INT32_MIN

#define SWOFTY_LIVE_HAVE_IDENT (1ull << 0)
#define SWOFTY_LIVE_HAVE_SPEED (1ull << 1)
#define SWOFTY_LIVE_HAVE_GEAR (1ull << 2)
#define SWOFTY_LIVE_HAVE_RPM (1ull << 3)
#define SWOFTY_LIVE_HAVE_PEDALS (1ull << 4)
#define SWOFTY_LIVE_HAVE_STEER (1ull << 5)
#define SWOFTY_LIVE_HAVE_G (1ull << 6)
#define SWOFTY_LIVE_HAVE_ERS_STORE (1ull << 7)
#define SWOFTY_LIVE_HAVE_ERS_POWER (1ull << 8)
#define SWOFTY_LIVE_HAVE_ERS_LAP (1ull << 9)
#define SWOFTY_LIVE_HAVE_ERS_MODE (1ull << 10)
#define SWOFTY_LIVE_HAVE_PROGRESS (1ull << 11)
#define SWOFTY_LIVE_HAVE_CLASS (1ull << 12)
#define SWOFTY_LIVE_HAVE_GAP_LEADER (1ull << 13)
#define SWOFTY_LIVE_HAVE_PIT (1ull << 14)
#define SWOFTY_LIVE_HAVE_TYRE (1ull << 15)
#define SWOFTY_LIVE_HAVE_PENALTIES (1ull << 16)
#define SWOFTY_LIVE_HAVE_TYRE_WEAR (1ull << 17)
#define SWOFTY_LIVE_HAVE_BOOST (1ull << 18)
#define SWOFTY_LIVE_HAVE_AERO_MODE (1ull << 19)
#define SWOFTY_LIVE_HAVE_DRS (1ull << 20)
#define SWOFTY_LIVE_HAVE_IDENTITY (1ull << 21)
#define SWOFTY_LIVE_HAVE_CLUTCH (1ull << 22)
#define SWOFTY_LIVE_HAVE_WORLD (1ull << 23)
#define SWOFTY_LIVE_HAVE_SECTOR (1ull << 24)
#define SWOFTY_LIVE_HAVE_GAP_AHEAD (1ull << 25)
#define SWOFTY_LIVE_HAVE_PIT_LANE (1ull << 26)
#define SWOFTY_LIVE_HAVE_GARAGE (1ull << 27)
#define SWOFTY_LIVE_GARAGE_SAFETY_CAR 99
#define SWOFTY_LIVE_HAVE_TYRE_DAMAGE (1ull << 28)
#define SWOFTY_LIVE_TYRE_PUNCTURED 2
#define SWOFTY_LIVE_TYRE_BURST 3
#define SWOFTY_LIVE_HAVE_GRID (1ull << 29)
#define SWOFTY_LIVE_HAVE_LAP_TIMES (1ull << 30)
#define SWOFTY_LIVE_HAVE_TYRE_AGE (1ull << 31)
#define SWOFTY_LIVE_HAVE_DRS_ALLOWED (1ull << 32)
#define SWOFTY_LIVE_HAVE_PIT_LIMITER (1ull << 33)
#define SWOFTY_LIVE_HAVE_FIA_FLAG (1ull << 34)
#define SWOFTY_LIVE_HAVE_DRIVER_STATUS (1ull << 35)
#define SWOFTY_LIVE_HAVE_PIT_TIMING (1ull << 36)
#define SWOFTY_LIVE_HAVE_SECTOR_BESTS (1ull << 37)
#define SWOFTY_LIVE_HAVE_SC_DELTA (1ull << 38)
#define SWOFTY_LIVE_HAVE_SURFACE (1ull << 39)

#define SWOFTY_LIVE_CAR_PLAYER (1u << 0)
#define SWOFTY_LIVE_CAR_AI_DRIVING (1u << 1)
#define SWOFTY_LIVE_CAR_WATCHED (1u << 2)
#define SWOFTY_LIVE_CAR_RACER (1u << 3)

typedef struct SwoftyLiveCar {
    uint32_t version;
    uint32_t size;
    uint64_t have;
    uint32_t vehicle;
    uint32_t participant;
    uint8_t flags;
    uint8_t ers_class;
    uint8_t pad[2];
    float speed;
    float rpm, rpm_limit;
    int32_t gear;
    float throttle, brake, clutch;
    float steer;
    float g_lat, g_long;
    float world_pos[3], world_vel[3];
    float ers_store, ers_capacity;
    float ers_deploy, ers_harvest_k, ers_harvest_h, ers_max_deploy;
    float ers_harvested_lap, ers_deployed_lap, ers_harvest_limit_lap;
    int32_t ers_mode;
    int32_t lap;
    float lap_m;
    float total_m;
    int32_t position;
    uint8_t result_status;
    uint8_t pit_state;
    uint8_t tyre_visual;
    uint8_t tyre_actual;
    float time_penalty_s;
    int32_t gap_leader_ms, gap_ahead_ms;
    uint8_t drive_through, stop_go, warnings, track_limit_warnings;
    char tyre_letter;
    uint8_t sector;
    uint8_t drs;
    uint8_t pad2;
    uint8_t pit_status;
    uint8_t pit_stops;
    uint8_t pad3[2];
    /* The car's pit lane garage and pit box (SWOFTY_LIVE_HAVE_GARAGE): garage = 2 x the team's garage slot plus its
       seat (the reverse on tracks whose garage order runs the other way), pit box = garage / 2, and
       SWOFTY_LIVE_GARAGE_SAFETY_CAR (box 12) for the safety car. Both are 0 with the have bit clear on a build
       whose live state does not walk the pit lane. They take the first word of what was reserved[7]: the struct's
       size and every other offset are unchanged. */
    uint8_t garage;
    uint8_t pit_box;
    uint8_t pad4[2];
    /* Each wheel's tyre damage (SWOFTY_LIVE_HAVE_TYRE_DAMAGE), RL, RR, FL, FR: tyre_damage is the wheel's puncture
       state, SWOFTY_LIVE_TYRE_PUNCTURED or SWOFTY_LIVE_TYRE_BURST (0 none), and tyre_deflation its deflation level
       (0 without a puncture, 1 when one starts, growing until the tyre bursts at 2). They take the next five words of
       what was reserved: the struct's size and every other offset are unchanged. */
    uint8_t tyre_damage[4];
    float tyre_deflation[4];
    /* Each wheel's contact surface type (SWOFTY_LIVE_HAVE_SURFACE), RL, RR, FL, FR (matching tyre_damage and F1 UDP
       m_surfaceType: 0 tarmac, 1 rumble strip/kerb, 2 concrete, 3 rock, 4 gravel, 5 mud, 6 sand, 7 grass, 8 water,
       9 cobblestone, 10 metal, 11 ridged, 12 no contact/unknown). Takes the final reserved word: the struct's size
       (208 bytes) and every other offset are unchanged. */
    uint8_t surface[4];
} SwoftyLiveCar;

#define SWOFTY_LIVE_SHAVE_TYPE (1ull << 0)
#define SWOFTY_LIVE_SHAVE_CARS (1ull << 1)
#define SWOFTY_LIVE_SHAVE_PLAYER (1ull << 2)
#define SWOFTY_LIVE_SHAVE_WATCHED (1ull << 3)
#define SWOFTY_LIVE_SHAVE_TRACK_LENGTH (1ull << 4)
#define SWOFTY_LIVE_SHAVE_SAFETY_CAR (1ull << 5)
#define SWOFTY_LIVE_SHAVE_RED_FLAG (1ull << 6)
#define SWOFTY_LIVE_SHAVE_YELLOW (1ull << 7)
#define SWOFTY_LIVE_SHAVE_GAME_MODE (1ull << 8)
#define SWOFTY_LIVE_SHAVE_TRACK_NAME (1ull << 9)
#define SWOFTY_LIVE_SHAVE_SECTORS (1ull << 10)
#define SWOFTY_LIVE_SHAVE_ORDER (1ull << 11)
#define SWOFTY_LIVE_SHAVE_ROAD_ORDER (1ull << 12)
#define SWOFTY_LIVE_SHAVE_TIME_LEFT (1ull << 13)
#define SWOFTY_LIVE_SHAVE_TOTAL_LAPS (1ull << 14)
#define SWOFTY_LIVE_SHAVE_FASTEST_LAP (1ull << 15)
#define SWOFTY_LIVE_SHAVE_SAFETY_CAR_PHASE (1ull << 16)
#define SWOFTY_LIVE_SHAVE_DRS (1ull << 17)
#define SWOFTY_LIVE_SHAVE_PIT_WINDOW (1ull << 18)
#define SWOFTY_LIVE_SHAVE_START_LIGHTS (1ull << 19)
#define SWOFTY_LIVE_SHAVE_HUD (1ull << 20)
#define SWOFTY_LIVE_SHAVE_MFD (1ull << 21)
#define SWOFTY_LIVE_SHAVE_CAMERA (1ull << 22)
#define SWOFTY_LIVE_SHAVE_SUGGESTED_GEAR (1ull << 23)

#define SWOFTY_LIVE_NO_CAR 0xff
#define SWOFTY_LIVE_SC_DEPLOYED 0
#define SWOFTY_LIVE_SC_RETURNING 1
#define SWOFTY_LIVE_SC_RETURNED 2
#define SWOFTY_LIVE_SC_RESUME 3

#define SWOFTY_LIVE_HUD_MENU 1
#define SWOFTY_LIVE_HUD_CUTSCENE 2
#define SWOFTY_LIVE_HUD_REPLAY 4
#define SWOFTY_LIVE_HUD_PHOTO 8
#define SWOFTY_LIVE_HUD_PAUSED 16

#define SWOFTY_LIVE_MFD_CLOSED 0xff

#define SWOFTY_LIVE_CAMERA_UNKNOWN 0
#define SWOFTY_LIVE_CAMERA_COCKPIT 1
#define SWOFTY_LIVE_CAMERA_TCAM 2
#define SWOFTY_LIVE_CAMERA_TCAM_OFFSET 3
#define SWOFTY_LIVE_CAMERA_CHASE_NEAR 4
#define SWOFTY_LIVE_CAMERA_CHASE_FAR 5
#define SWOFTY_LIVE_CAMERA_OTHER 6
#define SWOFTY_LIVE_CAMERA_TRACKSIDE 7
#define SWOFTY_LIVE_CAMERA_REVERSE_POD 8
#define SWOFTY_LIVE_CAMERA_NOSE 9
#define SWOFTY_LIVE_CAMERA_NOSE_ALT 10
#define SWOFTY_LIVE_CAMERA_WING 11

#define SWOFTY_LIVE_MODE_UNKNOWN 0
#define SWOFTY_LIVE_MODE_GRAND_PRIX 1
#define SWOFTY_LIVE_MODE_TIME_TRIAL 2

typedef struct SwoftyLiveSession {
    uint32_t version;
    uint32_t size;
    uint64_t have;
    uint32_t type;
    uint32_t cars, racers;
    int32_t player;
    int32_t watched;
    int32_t subject;
    uint32_t generation;
    uint32_t subject_generation;
    float track_length_m;
    uint8_t safety_car;
    uint8_t red_flag;
    uint8_t yellow_sectors;
    uint8_t chequered;
    uint8_t game_mode;
    uint8_t spectator_gap_mode;
    uint8_t pad[2];
    char track_name[48];
    float sector_end_m[8];
    uint32_t sector_count;
    uint32_t order[SWOFTY_LIVE_MAX_CARS];
    uint32_t classified;
    uint32_t road_order[SWOFTY_LIVE_MAX_CARS];
    uint32_t on_track;
    /* The session time left and the session's length in seconds (SWOFTY_LIVE_SHAVE_TIME_LEFT) and the race's lap
       count (SWOFTY_LIVE_SHAVE_TOTAL_LAPS), from the game's memory where the core has proven it (Steam 26566308), else
       from the game's UDP Session packet (formats 2024 and 2025). They take the first three words of what was
       reserved[8]. */
    float time_left_s;
    uint32_t total_laps;
    float duration_s;
    /* The session's fastest lap (SWOFTY_LIVE_SHAVE_FASTEST_LAP): its time and its car's vehicle id. */
    uint32_t fastest_lap_ms;
    uint8_t fastest_lap_vehicle;
    /* The safety car's phase (SWOFTY_LIVE_SHAVE_SAFETY_CAR_PHASE): SWOFTY_LIVE_SC_DEPLOYED, _RETURNING (in this
       lap), _RETURNED or _RESUME, the last phase of this session's latest deployment. */
    uint8_t safety_car_phase;
    /* DRS (SWOFTY_LIVE_SHAVE_DRS): drs_enabled 1 once race control enables DRS, 0 once it disables it; drs_reason
       is why it was disabled (0 wet track, 1 safety car, 2 red flag, 3 minimum lap not reached, 0xff none given). */
    uint8_t drs_enabled;
    uint8_t drs_reason;
    /* The player's pit window (SWOFTY_LIVE_SHAVE_PIT_WINDOW): the ideal and the latest lap to pit and the predicted
       position on rejoining, 0 where the game gives none. */
    uint8_t pit_window_ideal_lap;
    uint8_t pit_window_latest_lap;
    uint8_t pit_rejoin_position;
    /* The start lights (SWOFTY_LIVE_SHAVE_START_LIGHTS): the lights lit, 1 to 5, and 0 from lights out. */
    uint8_t start_lights;
    /* The race HUD (SWOFTY_LIVE_SHAVE_HUD): hud_visible 1 while the game shows its race HUD (driving, or its
       spectator HUD while spectating), 0 while it hides it; hud_hidden_by is what hides it, SWOFTY_LIVE_HUD_*
       bits: _MENU no driving view (menus, the track intro, the grid's Start Race screen, the results),
       _CUTSCENE, _REPLAY, _PHOTO photo mode, _PAUSED a pause reason held (the pause menu). From the game's flow
       states and pause calls, not its HUD setting. */
    uint8_t hud_visible;
    uint8_t hud_hidden_by;
    /* The player's MFD (SWOFTY_LIVE_SHAVE_MFD): the panel open on it, SWOFTY_LIVE_MFD_CLOSED while it is closed, the
       value the game sends as m_mfdPanelIndex. From the game's MFD system where the core's MFD panel read is on for the
       running build, else from the game's UDP Car Telemetry packet while its UDP telemetry output is on. It takes the
       first byte of what was pad2[2]. */
    uint8_t mfd_panel;
    /* The camera the game shows (SWOFTY_LIVE_SHAVE_CAMERA): SWOFTY_LIVE_CAMERA_*, the player's on-board camera while
       driving (cockpit, T-cam, chase, nose, wing), else what the view state classifies (a trackside or replay
       camera). From the camera the game sets on its first viewport (the [view] kind=... log lines). It takes what
       was pad2. */
    uint8_t camera;
    /* The gear the game suggests to the player (SWOFTY_LIVE_SHAVE_SUGGESTED_GEAR): 1 to 8, or 0 while it suggests
       none. The game suggests a gear only with its gearbox assist on Manual and Suggested Gear; with any other
       gearbox assist the value stays 0. The value the game sends as m_suggestedGear: from the game's suggested gear
       object where the core's suggested gear read is on for the running build, else from the game's UDP Car Telemetry
       packet while its UDP telemetry output is on. It and pad3 take what was reserved[1]. */
    uint8_t suggested_gear;
    uint8_t pad3[3];
} SwoftyLiveSession;

#define SWOFTY_LIVE_TURN_OFFICIAL 1
#define SWOFTY_LIVE_TURN_LEARNED 2

typedef struct SwoftyLiveTurn {
    uint32_t version;
    uint32_t size;
    int32_t number;
    char letter;
    uint8_t right;
    uint8_t source;
    uint8_t pad;
    float distance_ahead_m;
    float apex_lap_m;
    char label[8];
    uint32_t reserved[4];
} SwoftyLiveTurn;

#define SWOFTY_LIVE_LAP_CURRENT_VALID (1u << 0)
#define SWOFTY_LIVE_LAP_LAST_VALID (1u << 1)

/* More of one car's state, from car_detail (table version 6). have holds the car's SWOFTY_LIVE_HAVE_* bits, the same
   as SwoftyLiveCar.have for that car in the same snapshot; a clear bit leaves its fields 0.
   SWOFTY_LIVE_HAVE_GRID: grid_position, the car's starting grid slot from 1.
   SWOFTY_LIVE_HAVE_TYRE_WEAR: tyre_wear, each wheel's tyre wear in percent (0 new, 100 worn out), RL, RR, FL, FR.
   SWOFTY_LIVE_HAVE_LAP_TIMES: laps_completed; current_lap_ms, the time of the lap in progress so far, and
   current_sector_ms, its sector 1 and sector 2 times (0 until the car crosses that sector line); last_lap_ms and
   last_sector_ms, the last completed lap (0 before the first one); best_lap_ms, best_lap_number (from 1) and
   best_sector_ms, the fastest valid completed lap and its sectors (0 while there is none); lap_flags,
   SWOFTY_LIVE_LAP_CURRENT_VALID and SWOFTY_LIVE_LAP_LAST_VALID.
   SWOFTY_LIVE_HAVE_TYRE_AGE: tyre_age_laps, the laps the fitted set has run, earlier stints on it included (the
   count the game sends as tyresAgeLaps); tyre_stint_laps, the laps since it was fitted.
   The fields below take the first ten words of what was reserved[17] and come from the game's UDP packets:
   SWOFTY_LIVE_HAVE_DRS_ALLOWED: drs_allowed, 1 while the car may open DRS; drs_distance_m, the distance to the
   next activation point (0 where the game gives none).
   SWOFTY_LIVE_HAVE_PIT_LIMITER: pit_limiter, 1 while the limiter is on.
   SWOFTY_LIVE_HAVE_FIA_FLAG: fia_flag, the flag shown to the car (-1 invalid, 0 none, 1 green, 2 blue, 3 yellow).
   SWOFTY_LIVE_HAVE_DRIVER_STATUS: driver_status, 0 in the garage, 1 flying lap, 2 in lap, 3 out lap, 4 on track.
   SWOFTY_LIVE_HAVE_PIT_TIMING: pit_lane_timer_active, 1 while the car is in the pit lane; pit_lane_ms, the time in
   the pit lane of the current visit, held at the last visit's time after the car leaves the lane; pit_stop_ms, the
   time stationary in the box, held the same way.
   SWOFTY_LIVE_HAVE_IDENTITY: race_number; team_id and driver_id, the team and driver ids the game sends over UDP
   (before the core's stock id rewrite); team_colour, the livery's first colour as 0xRRGGBB (0 where the game sends
   none).
   SWOFTY_LIVE_HAVE_SECTOR_BESTS: personal_best_sector_ms, the car's best time in each sector this session, from any
   lap (0 while it has none).
   SWOFTY_LIVE_HAVE_SC_DELTA: safety_car_delta_s, the car's delta to the time the safety car or the virtual safety car
   requires, in seconds as the game sends it (in every Lap Data packet; it has a meaning while one is out). */
typedef struct SwoftyLiveCarDetail {
    uint32_t version;
    uint32_t size;
    uint64_t have;
    uint32_t vehicle;
    uint8_t grid_position;
    uint8_t tyre_age_laps;
    uint8_t tyre_stint_laps;
    uint8_t lap_flags;
    float tyre_wear[4];
    uint32_t laps_completed;
    uint32_t current_lap_ms;
    uint32_t current_sector_ms[2];
    uint32_t last_lap_ms;
    uint32_t last_sector_ms[3];
    uint32_t best_lap_ms;
    uint32_t best_lap_number;
    uint32_t best_sector_ms[3];
    uint8_t drs_allowed;
    uint8_t pit_limiter;
    int8_t fia_flag;
    uint8_t driver_status;
    float drs_distance_m;
    uint8_t pit_lane_timer_active;
    uint8_t race_number;
    uint16_t team_id;
    uint32_t pit_lane_ms;
    uint32_t pit_stop_ms;
    uint32_t team_colour;
    uint16_t driver_id;
    uint8_t pad[2];
    uint32_t personal_best_sector_ms[3];
    float safety_car_delta_s;
    uint32_t reserved[6];
} SwoftyLiveCarDetail;

#define SWOFTY_LIVE_WEATHER_HAVE_RAINFALL (1u << 0)
#define SWOFTY_LIVE_WEATHER_HAVE_TRACK_WETNESS (1u << 1)

typedef struct SwoftyLiveWeather {
    uint32_t have;
    /* The weather timeline's current rainfall intensity, on the game's scale. */
    float rainfall;
    /* Track-wide accumulated wetness, from 0 (dry) to 1 (wet). */
    float track_wetness;
} SwoftyLiveWeather;

typedef struct SwoftyLiveImages SwoftyLiveImages;
typedef struct SwoftyLive {
    uint32_t version;
    int (*available)(void);
    int (*session)(SwoftyLiveSession *out);
    int (*car)(uint32_t vehicle, SwoftyLiveCar *out);
    int (*subject)(SwoftyLiveCar *out);
    int (*turn)(uint32_t vehicle, SwoftyLiveTurn *out);
    int (*track_turns)(uint32_t *count, SwoftyLiveTurn *out, uint32_t cap);
    int (*team_badge)(uint32_t vehicle, char *key, uint32_t cap);
    int (*seq)(uint64_t *frame);
    int (*driver_name)(uint32_t vehicle, char *out, uint32_t cap);
    int (*team_badge_texture)(uint32_t vehicle, char *path, uint32_t cap);
    const SwoftyLiveImages *(*images)(void);
    /* Version 5: fitted visual compound's effective GameDB "small" icon template.
       Pass the returned reference to images()->image(). No stock-letter fallback.
       UTF-8 buffer of 160 bytes suffices; INVALID for a short buffer/invalid car,
       UNAVAILABLE while fitted tyres, GameDB or the supported template are absent. */
    int (*tyre_icon_texture)(uint32_t vehicle, char *path, uint32_t cap);
    /* Version 6: one car's SwoftyLiveCarDetail by vehicle id, from the same snapshot as car. */
    int (*car_detail)(uint32_t vehicle, SwoftyLiveCarDetail *out);
    /* Version 7: the car's grid rundown portrait as a reference for images()->image or images()->image_full
       ("eaid://game_rtt_tex_NNNN", 25 bytes with its NUL), read from the view model leaf the game binds for the
       driver of the car's session entrant (<driver>.textures.GridRundownLeft.Thumbnail, else GridRundownRight).
       UNAVAILABLE while the entrant, its driver or the leaf is not there (no rundown queued, or before the race load
       asks for it), INVALID for a short buffer or a bad car. The reference can come before its pixels: image answers
       UNAVAILABLE until the capture armed by images()->start_portraits has read them. */
    int (*driver_portrait)(uint32_t vehicle, char *reference, uint32_t cap);
    /* Version 8: weather from the current live snapshot. Each value has its own bit; an absent field is zero.
       UNAVAILABLE outside a live session or when neither value can be read, INVALID for a null output. */
    int (*weather)(SwoftyLiveWeather *out);
} SwoftyLive;

/* Live car operations (standard library 1.6, experimental), from the core export SwoftyCoreCarOps; not a SwoftyApi
   field. Table version 2; version 1 is the first six members and keeps its layout. A car is the game's vehicle id
   (CarLive.vehicle_id, the slot of g_Sess_VehicleTable), dense from 0 in create order; the handle is that slot's
   CarLive and identifies the car while it exists (the game moves its last car into a destroyed car's slot). count:
   the cars in g_Sess_VehicleCount. car: the handle of the car with that index and its is_ai word (1 while the AI
   drives it, the player's car included). get and set take the index and optionally the handle (NULL skips the
   check) and one of the SWOFTY_CAR_* field ids; SWOFTY_ASSET_LATE when the slot is empty, holds another car or a
   system's owner does not match, SWOFTY_ASSET_INVALID for an unknown field or a value outside its range,
   SWOFTY_ASSET_UNAVAILABLE when the car has no such system, the running exe is not the build the field offsets were
   read from, or the field is off because a KB row it needs has no independent verify row yet (the core logs
   "<field> off: needs <row>" once). set writes one dword (an obfuscated value is re-encoded under its current key),
   only on the game's flow thread (else SWOFTY_ASSET_LATE), and the game reads it on its next use; the game
   overwrites it when it rebuilds the car, replays its R&D upgrades or applies a setup. SWOFTY_CAR_ENGINE_LIMITER is
   the handling value (rad/s); set also re-runs the engine's derived values (Car_Engine_ComputeDerived_Thunk), and
   answers SWOFTY_ASSET_UNAVAILABLE without writing when that function does not resolve. SWOFTY_CAR_FINAL_DRIVE and
   SWOFTY_CAR_GEAR_RATIO_1 + n (handling values) rebuild the gearbox ratio table after the write
   (Car_Tuning_SetFinalDrive 0x20|0x2000, no gear change); SWOFTY_ASSET_UNAVAILABLE when that function does not
   resolve or the gearbox builds its table from setup ratios.

   Version 2 members:
   field: the id of a field by its Handling path ("steering.max_steering_lock", "aero.lift_scale"), the path
   being the name car.profile records and the docs use; SWOFTY_ASSET_INVALID for an unknown path.
   layer: the core keeps a layer (owner, car index or SWOFTY_CAR_ALL, field, op, value, priority) and applies it
   to the matching cars now (on the flow thread) and again after every car.built, car.reset, R&D upgrade replay
   and setup apply, so the value outlives the game's own resets. Layers of one field compose by priority (lower
   first, so the higher one wins a set), then by the order they were added: set replaces the value, scale
   multiplies it, add adds to it. The base is the game's value after its last reset (a virtual field's neutral
   value: engine.power_scale 1, engine.limiter_offset_rpm 0, ai.grip_scale 1). A value outside the field's range
   is clamped when applied. token: the handle unlayer takes. SWOFTY_ASSET_UNAVAILABLE for an off field.
   unlayer: removes a layer by token and restores the cars it changed.
   refit_tyres: writes the TyrePhysicsGroup string of the car's Chassis and refits its tyres
   (Car_Tyre_SetWearFactor); SWOFTY_ASSET_UNAVAILABLE until a car-to-tyre-component lookup is bound.
   SWOFTY_CAR_TYRES_*_GRIP_SCALE is off: the tyre solver (Car_Suspension_SolveWheels) never reads
   CarSuspTyreType.grip_multiplier, only the AI snapshot and force feedback do.
   SWOFTY_CAR_CHASSIS_BALLAST_KG rebuilds the mass without fuel until the next fuel update.
   Virtual fields (engine.power_scale, engine.limiter_offset_rpm, ai.grip_scale) write nothing to game data: the
   core's handlers on site_Car_EngineDriveTorque and site_Ai_TableGripInput read them per car. */
#define SWOFTY_CAR_OPS_VERSION 5
#define SWOFTY_CAR_ALL 0xffffffffu

#define SWOFTY_CAR_STEERING_LOCK 1u
#define SWOFTY_CAR_CLUTCH_TORQUE 2u
#define SWOFTY_CAR_DIFF_ON_THROTTLE 3u
#define SWOFTY_CAR_DIFF_OFF_THROTTLE 4u
#define SWOFTY_CAR_TURBO_MAX_BOOST 5u
#define SWOFTY_CAR_FUEL_MASS 6u
#define SWOFTY_CAR_WING_SPEED_THRESHOLD 7u
#define SWOFTY_CAR_WING_DAMAGE_SCALE 8u
#define SWOFTY_CAR_WING_CHASSIS_DAMAGE_MULTIPLE 9u
#define SWOFTY_CAR_WING_SIDE_DETACH_SCALE 10u
#define SWOFTY_CAR_WING_FULL_DETACH_SCALE 11u
#define SWOFTY_CAR_SUSP_SPEED_THRESHOLD 12u
#define SWOFTY_CAR_SUSP_FRONT_DAMAGE_SCALE 13u
#define SWOFTY_CAR_SUSP_REAR_DAMAGE_SCALE 14u
#define SWOFTY_CAR_SUSP_WHEEL_DETACH_SCALE 15u
#define SWOFTY_CAR_SUSP_PARTS_DETACH_SCALE 16u
#define SWOFTY_CAR_SUSP_LINEAR_FRACTURE_LIMIT 17u
#define SWOFTY_CAR_SUSP_ANGULAR_FRACTURE_LIMIT 18u
#define SWOFTY_CAR_ENGINE_LIMITER 19u
#define SWOFTY_CAR_FINAL_DRIVE 20u
#define SWOFTY_CAR_GEAR_RATIO_1 21u /* 1st; 2nd..9th are 22u..29u */
#define SWOFTY_CAR_AERO_LIFT_SCALE 30u
#define SWOFTY_CAR_AERO_DRAG_SCALE 31u
#define SWOFTY_CAR_ENGINE_POWER_SCALE 32u
#define SWOFTY_CAR_ENGINE_LIMITER_OFFSET_RPM 33u
#define SWOFTY_CAR_AI_GRIP_SCALE 34u
#define SWOFTY_CAR_TYRES_FRONT_GRIP_SCALE 35u
#define SWOFTY_CAR_TYRES_REAR_GRIP_SCALE 36u
#define SWOFTY_CAR_CHASSIS_BALLAST_KG 37u
#define SWOFTY_CAR_BRAKES_BIAS 38u
#define SWOFTY_CAR_BRAKES_PRESSURE 39u
#define SWOFTY_CAR_SUSP_FRONT_CAMBER 40u
#define SWOFTY_CAR_SUSP_FRONT_TOE 41u
#define SWOFTY_CAR_SUSP_FRONT_ANTI_ROLL 42u
#define SWOFTY_CAR_SUSP_FRONT_RIDE_HEIGHT_OFFSET 43u
#define SWOFTY_CAR_SUSP_REAR_CAMBER 44u
#define SWOFTY_CAR_SUSP_REAR_TOE 45u
#define SWOFTY_CAR_SUSP_REAR_ANTI_ROLL 46u
#define SWOFTY_CAR_SUSP_REAR_RIDE_HEIGHT_OFFSET 47u

/* Version 3: the FuelECU mode tables (CarFuelEcu +0x28, stride 0x10 per mode, 0x40 per kind), 16 ids from
   SWOFTY_CAR_FUEL_BASE: base + kind * 4 + mode, kind 0 burn, 1 power, 2 revs, 3 temperature; mode 0 lean, 1 standard,
   2 rich, 3 max. Paths "fuel_ecu.fuel_burn_scale.lean" ... "fuel_ecu.temperature_scale.max". A write re-runs the
   active mode (Car_FuelEcu_SetMode_Thunk to another mode and back), so the car's engine and fuel flow follow. */
#define SWOFTY_CAR_FUEL_BASE 48u
#define SWOFTY_CAR_FUEL_BURN_LEAN 48u
#define SWOFTY_CAR_FUEL_POWER_LEAN 52u
#define SWOFTY_CAR_FUEL_REVS_LEAN 56u
#define SWOFTY_CAR_FUEL_TEMPERATURE_LEAN 60u

/* Version 4: the F1Aero slipstream scales (CarObfFloat at F1Aero +0xe8..+0x128), read afresh by the car step. */
#define SWOFTY_CAR_AERO_SLIPSTREAM_DRAG 64u
#define SWOFTY_CAR_AERO_SLIPSTREAM_FRONT_WING 65u
#define SWOFTY_CAR_AERO_SLIPSTREAM_REAR_WING 66u
#define SWOFTY_CAR_AERO_SLIPSTREAM_LIFT 67u
#define SWOFTY_CAR_AERO_SLIPSTREAM_CAR_WIDTH 68u

/* Version 5: the blocking evaluator's per-car AI config floats (ai.blocking.*), read afresh on every AI tick. Layers
   only (set is SWOFTY_ASSET_UNAVAILABLE): the core points the car's slot in its AI record at an own cell and puts
   the game's cell back when the last layer goes. get returns the value the AI reads. SWOFTY_ASSET_UNAVAILABLE
   until the AI system is built and settled. */
#define SWOFTY_CAR_AI_BLOCKING_FRACTION 69u
#define SWOFTY_CAR_AI_BLOCKING_FRACTION_RACE_START 70u
#define SWOFTY_CAR_AI_BLOCKING_MAX_DISTANCE 71u
#define SWOFTY_CAR_AI_BLOCKING_MAX_DISTANCE_RACE_START 72u

/* Version 6: the rest of the AI driver config's per-car slots, "ai.<group>.<key>" with the game's key spelling, one id
   each from 73 to 115 (alongside, divebomb_defense, offset_variation, overtake, space_seeking). Same rules as
   version 5. A curve slot (the *_graph, *_pull_out_time, overlap_percentage, concede_speed_diff,
   concede_time_vs_behind, min_presence_within_buffer and max_presence_alongside keys) is made a flat curve at the
   composed value; get returns the curve at x = 0 and a layer's base is that value. The space_seeking counts
   car_in_front_needed and total_queue_needed are int cells: the value is rounded to the nearest integer. */
#define SWOFTY_CAR_AI_ALONGSIDE_SPEED_DIFFERENCE_FOR_LIMITED_ZONE_YIELDING 73u
#define SWOFTY_CAR_AI_ALONGSIDE_YIELD_OVERTAKE_RATE 74u
#define SWOFTY_CAR_AI_ALONGSIDE_MIN_PRESENCE_WITHIN_BUFFER 75u
#define SWOFTY_CAR_AI_DIVEBOMB_DEFENSE_MAX_PRESENCE_ALONGSIDE 76u
#define SWOFTY_CAR_AI_DIVEBOMB_DEFENSE_MAX_TIME_TO_IGNORE 77u
#define SWOFTY_CAR_AI_DIVEBOMB_DEFENSE_MAX_TRACK_OFFSET 78u
#define SWOFTY_CAR_AI_DIVEBOMB_DEFENSE_MAX_TRACK_RADIUS 79u
#define SWOFTY_CAR_AI_OFFSET_VARIATION_MAX_OFFSET 80u
#define SWOFTY_CAR_AI_OFFSET_VARIATION_OFFSET_LIMIT_AT_CORNER_START 81u
#define SWOFTY_CAR_AI_OFFSET_VARIATION_OFFSET_LIMIT_BLEND_DISTANCE 82u
#define SWOFTY_CAR_AI_OFFSET_VARIATION_HALF_WIDTH_SCALING_GRAPH 83u
#define SWOFTY_CAR_AI_OFFSET_VARIATION_RADIUS_SCALAR_GRAPH 84u
#define SWOFTY_CAR_AI_OVERTAKE_ATTACKER_CLOSE_ENOUGH_CAR_LENGTHS 85u
#define SWOFTY_CAR_AI_OVERTAKE_BRAKING_ZONE_ABORT_OVERTAKE_TIME 86u
#define SWOFTY_CAR_AI_OVERTAKE_CLOSE_RANGE_CAR_LENGTHS_TO_CONTINUE_OVERTAKE 87u
#define SWOFTY_CAR_AI_OVERTAKE_CLOSE_RANGE_CAR_LENGTHS_TO_START_OVERTAKE 88u
#define SWOFTY_CAR_AI_OVERTAKE_OPPERTUNIST_OVERTAKE_TIME 89u
#define SWOFTY_CAR_AI_OVERTAKE_OPPERTUNIST_OVERTAKE_TRACK_SPEED_DIFFERENCE 90u
#define SWOFTY_CAR_AI_OVERTAKE_DANGER_OVERTAKE_CONTINUE_TIME_ADJUSTMENT 91u
#define SWOFTY_CAR_AI_OVERTAKE_DANGER_OVERTAKE_FULL_HEAT_TIME_ADJUSTMENT 92u
#define SWOFTY_CAR_AI_OVERTAKE_DANGER_OVERTAKE_INITIATE_TIME_ADJUSTMENT 93u
#define SWOFTY_CAR_AI_OVERTAKE_DANGER_OVERTAKE_PULL_OUT_TIME 94u
#define SWOFTY_CAR_AI_OVERTAKE_REGULAR_OVERTAKE_CONTINUE_TIME_ADJUSTMENT 95u
#define SWOFTY_CAR_AI_OVERTAKE_REGULAR_OVERTAKE_FULL_HEAT_TIME_ADJUSTMENT 96u
#define SWOFTY_CAR_AI_OVERTAKE_REGULAR_OVERTAKE_INITIATE_TIME_ADJUSTMENT 97u
#define SWOFTY_CAR_AI_OVERTAKE_REGULAR_OVERTAKE_PULL_OUT_TIME 98u
#define SWOFTY_CAR_AI_OVERTAKE_OVERLAP_PERCENTAGE 99u
#define SWOFTY_CAR_AI_OVERTAKE_CONCEDE_SPEED_DIFF 100u
#define SWOFTY_CAR_AI_OVERTAKE_CONCEDE_SLOWDOWN_SPEED_DIFF 101u
#define SWOFTY_CAR_AI_OVERTAKE_CONCEDE_TIME_VS_BEHIND 102u
#define SWOFTY_CAR_AI_SPACE_SEEKING_ADDED_BUFFER 103u
#define SWOFTY_CAR_AI_SPACE_SEEKING_SPEED_BELOW_FOLLOW 104u
#define SWOFTY_CAR_AI_SPACE_SEEKING_FIRST_SPEED_BELOW_FOLLOW 105u
#define SWOFTY_CAR_AI_SPACE_SEEKING_CAR_IN_FRONT_NEEDED 106u
#define SWOFTY_CAR_AI_SPACE_SEEKING_REMEMBER_CROWED 107u
#define SWOFTY_CAR_AI_SPACE_SEEKING_CONCEDE_OVERTAKE_BLOCKED_BY_CROWED_TIME 108u
#define SWOFTY_CAR_AI_SPACE_SEEKING_TOTAL_QUEUE_NEEDED 109u
#define SWOFTY_CAR_AI_SPACE_SEEKING_DISTANCE_BRAKING_POINT 110u
#define SWOFTY_CAR_AI_SPACE_SEEKING_TIME_TO_SWITCH_SIDES 111u
#define SWOFTY_CAR_AI_SPACE_SEEKING_TRACK_DISTANCE_NEEDED 112u
#define SWOFTY_CAR_AI_SPACE_SEEKING_TRACK_ABORT_DISTANCE 113u
#define SWOFTY_CAR_AI_SPACE_SEEKING_CARS_MOVING_AWAY_SPEED_TO_IGNORE 114u
#define SWOFTY_CAR_AI_SPACE_SEEKING_CAN_START_TRACK_RADIUS 115u

/* Version 6, continued: the rest of the blocking group, ids 116 to 127, same rules. The curve keys (start_blocking_minimum_time_to_corner, end_blocking_time_to_corner_vs_offset, blocking_offset_from_car_behind, merge_back_to_racing_line) are made flat like the other curve slots. */
#define SWOFTY_CAR_AI_BLOCKING_START_BLOCKING_INTERSECTION_TIME 116u
#define SWOFTY_CAR_AI_BLOCKING_START_BLOCKING_MAXIMUM_TIME_TO_CORNER 117u
#define SWOFTY_CAR_AI_BLOCKING_START_BLOCKING_MINIMUM_TIME_TO_CORNER 118u
#define SWOFTY_CAR_AI_BLOCKING_TIME_TO_CORNER_FOR_END_MERGE_RATE 119u
#define SWOFTY_CAR_AI_BLOCKING_TIME_TO_CORNER_FOR_START_MERGE_RATE 120u
#define SWOFTY_CAR_AI_BLOCKING_END_BLOCKING_TIME_TO_CORNER_VS_OFFSET 121u
#define SWOFTY_CAR_AI_BLOCKING_BLOCKING_OFFSET_FROM_CAR_BEHIND 122u
#define SWOFTY_CAR_AI_BLOCKING_BLOCKING_SPEED_DIFFERENTIAL 123u
#define SWOFTY_CAR_AI_BLOCKING_BLOCKING_THREAT_TIME_MODIFIER 124u
#define SWOFTY_CAR_AI_BLOCKING_BLOCKING_VARIABLE_OFFSET_FRACTION 125u
#define SWOFTY_CAR_AI_BLOCKING_AVOIDANCE_DECREASE_RATE 126u
#define SWOFTY_CAR_AI_BLOCKING_MERGE_BACK_TO_RACING_LINE 127u

/* Version 7: the EnergyRecoverySystem and the power unit wear rates, read by the game on every step, so a write reaches
   the car on the next one. ERS_MAX_DEPLOY_POWER W (2025 126.3e3, 2026 350e3); ERS_DEPLOY_LIMIT J deployed per lap
   (DeployLimitMGUK); ERS_HARVEST_LIMIT J the MGU-K may harvest per lap, the limit in force (the ERS reset copies
   HarvestLimitMGUK into it); the MGU-K and MGU-H harvest efficiencies; the MGU-K brake torque limit (Nm); the MGU-H
   exhaust power coefficient; the ES and MGU-K base wear rates. ENGINE_WEAR_*_RATE are the Engine's ICE, TC, MGU-H and
   CE wear rates (per hour of use). ERS_GEAR_BASE + mode * 8 + gear - 1 is the deploy fraction of one forward gear
   (1 to 8) in one ERS mode (0 none, 1 medium, 2 overtake, 3 hotlap): the game deploys MaxDeployPower x fraction x
   the track's factor, the product clamped to -1 .. 1. Group fields take scale layers only and multiply every field
   they name: ERS_DEPLOY_SCALE_BASE + mode the mode's eight gear cells, ERS_DEPLOY_SCALE_GEAR_1 + gear - 1 that gear in
   every mode, ERS_HARVEST_SCALE both harvest efficiencies, PU_WEAR_SCALE the six wear rates; get returns the group's
   own factor and set answers SWOFTY_ASSET_UNAVAILABLE. */
#define SWOFTY_CAR_ERS_MAX_DEPLOY_POWER 128u
#define SWOFTY_CAR_ERS_DEPLOY_LIMIT 129u
#define SWOFTY_CAR_ERS_HARVEST_LIMIT 130u
#define SWOFTY_CAR_ERS_HARVEST_EFFICIENCY_MGUK 131u
#define SWOFTY_CAR_ERS_HARVEST_EFFICIENCY_MGUH 132u
#define SWOFTY_CAR_ERS_MAX_BRAKE_TORQUE_MGUK 133u
#define SWOFTY_CAR_ERS_EXHAUST_POWER_COEFFICIENT 134u
#define SWOFTY_CAR_ERS_WEAR_RATE_ES 135u
#define SWOFTY_CAR_ERS_WEAR_RATE_MGUK 136u
#define SWOFTY_CAR_ENGINE_WEAR_ICE_RATE 137u
#define SWOFTY_CAR_ENGINE_WEAR_TC_RATE 138u
#define SWOFTY_CAR_ENGINE_WEAR_MGUH_RATE 139u
#define SWOFTY_CAR_ENGINE_WEAR_CE_RATE 140u
#define SWOFTY_CAR_ERS_GEAR_BASE 144u /* 144 .. 175 */
#define SWOFTY_CAR_ERS_DEPLOY_SCALE_BASE 176u /* 176 .. 179 */
#define SWOFTY_CAR_ERS_DEPLOY_SCALE_GEAR_1 180u /* 180 .. 187 */
#define SWOFTY_CAR_ERS_HARVEST_SCALE 188u
#define SWOFTY_CAR_PU_WEAR_SCALE 189u

#define SWOFTY_CAR_FUEL_MIX_LEAN 1u
#define SWOFTY_CAR_FUEL_MIX_STANDARD 2u
#define SWOFTY_CAR_FUEL_MIX_RICH 4u
#define SWOFTY_CAR_FUEL_MIX_MAX 8u

#define SWOFTY_CAR_OP_SET 0u
#define SWOFTY_CAR_OP_SCALE 1u
#define SWOFTY_CAR_OP_ADD 2u

typedef struct SwoftyCarOps {
    uint32_t version;
    int (*available)(void);
    int (*count)(uint32_t *cars);
    int (*car)(uint32_t index, void **handle, uint32_t *is_ai);
    int (*get)(uint32_t index, const void *handle, uint32_t field, float *value);
    int (*set)(uint32_t index, const void *handle, uint32_t field, float value);
    /* version 2 */
    int (*field)(const char *path, uint32_t *id);
    int (*layer)(const char *owner, uint32_t index, uint32_t field, uint32_t op, float value, int32_t priority,
                 uint32_t *token);
    int (*unlayer)(uint32_t token);
    int (*refit_tyres)(uint32_t index, const char *group);
    /* version 3. unlock_fuel_mixes: the mixes in mask (SWOFTY_CAR_FUEL_MIX_*) are offered on the MFD of every car
       while the owner's mask stays set; the core clears EngineModeAvail's entry of each (car, mix) every frame.
       A mask of 0 withdraws the owner's request. SWOFTY_ASSET_UNAVAILABLE when the table or the exe build is not
       the KB's. fuel_mix: the car's current mix (0 lean .. 3 max) in *mode. */
    int (*unlock_fuel_mixes)(const char *owner, uint32_t mask);
    int (*fuel_mix)(uint32_t index, uint32_t *mode);
    /* version 4. set_fuel_mix: switches the car to mix `mode` (0 lean .. 3 max) through the game's own mode switch.
       Only on the flow thread (SWOFTY_ASSET_LATE otherwise). SWOFTY_ASSET_INVALID for a mode above 3 or a mix the
       MFD does not offer the car (unlock_fuel_mixes makes one offered); SWOFTY_ASSET_UNAVAILABLE when the core has
       no mode switch on this build. */
    int (*set_fuel_mix)(uint32_t index, uint32_t mode);
    /* version 5. setup_slider: the step car_setup slider `slider` (0 to 41) holds in the setup the car last applied,
       and the setup screen's step count and range of that slider (the car_setup.sliders cells; the screen shows
       lerp(min, max, step / steps), psi for the tyre pressures 21 front right, 22 front left, 23 rear right, 24 rear
       left). steps, min and max may be NULL. SWOFTY_ASSET_LATE until the car has applied a setup;
       SWOFTY_ASSET_UNAVAILABLE, with *step set, when the screen's cells do not resolve on this build.
       queue_setup_step: the step a tyre pressure slider (21 to 24) takes when the crew fits the car's tyres at its
       next stop (session.pit_stop.tyres): the core writes it into the car's setup and re-applies the four pressure
       sliders alone, which sets the fitted tyres' pressures and fires car.setup.applied with the new steps. A step of
       -1 withdraws the request. SWOFTY_ASSET_INVALID for another slider or a step above the slider's count;
       SWOFTY_ASSET_UNAVAILABLE when the core has no setup apply call on this build. */
    int (*setup_slider)(uint32_t index, uint32_t slider, int32_t *step, int32_t *steps, float *min, float *max);
    int (*queue_setup_step)(uint32_t index, uint32_t slider, int32_t step);
} SwoftyCarOps;

/* Memory checks (standard library, swofty/mem.hpp), from the core export SwoftyCoreMem; not a SwoftyApi field, so
   SWOFTY_API_VERSION is unchanged and the table carries its own version. The core keeps one page table shared by
   every thread of every module, filled from the process working set (K32QueryWorkingSetEx, constant time per page)
   and from VirtualQuery only for pages that are not resident. It never touches a page to test it, so guard pages
   stay armed. An answer stays good for 250 ms, a refused one for 32 ms. Both calls are safe from any thread.
   Table version 1.
   readable: nonzero when all n bytes at p are committed and readable (an n of 0 counts as 1); 0 for a null
   pointer, an address in the first 64 KB or above user space, a range that wraps, and pages marked PAGE_GUARD or
   PAGE_NOACCESS. invalidate: drops every answer in the table, for every thread. */
#define SWOFTY_MEM_VERSION 1

typedef struct SwoftyMem {
    uint32_t version;
    int (*readable)(const void *p, size_t n);
    void (*invalidate)(void);
} SwoftyMem;

/* Game assets (standard library, swofty/game_assets.hpp), from the core export SwoftyCoreGameAssets; not a SwoftyApi
   field, so SWOFTY_API_VERSION is unchanged and the table carries its own version. NULL export or table: a core
   without it. Table version 1. Every call reads the game's archives in the game folder, with the overlay archives
   the launcher layers on them on top; it blocks on file reads, so call it off the game's threads. Calls are safe
   from any thread. The results are the SWOFTY_ASSET_* codes plus SWOFTY_TOO_SMALL; unavailable when the game
   folder is unknown, invalid for a bad argument or a resource, catalogue or name the game does not have.
   read: the decompressed bytes of fragment `fragment` of the resource at an eaid:// URI, or of all its fragments one
   after another with SWOFTY_GAME_ALL_FRAGMENTS; *len is set to the size, and a NULL buf or a cap below it returns
   SWOFTY_TOO_SMALL. The first call for a package (eaid://<package>/...) opens the index of every archive in
   2025_asset_groups/<package>/ and keeps it. texture: the header of the texture or texture array at uri (its first
   fragment): the engine format id, the size of the top level, the level and layer counts. texture_rgba: one level of
   one layer decoded to straight RGBA8 rows, top row first, width*height*4 bytes; formats 52 and 54 (BC1), 55 and 57
   (BC3), 65 (BC5, blue 0 and alpha 255) and 69 and 70 (BC7). catalogue_find: the texture array of a UI image
   catalogue entry and its layer: catalogue is the dotted name of a list in a UI database, the first part naming
   eaid://ui_package/databases/<part>.uidb ("overrides.team_logos.driver_career_2024_team_select"), name an entry's
   Name ("redbull"); texture_uri gets the array's eaid:// URI (SWOFTY_TOO_SMALL with *len when cap is too small).
   catalogue_name: the Name of the entry at index (an empty name for an entry without one), SWOFTY_ASSET_LATE past
   the last entry. */
#define SWOFTY_GAME_ASSETS_VERSION 1
#define SWOFTY_GAME_ALL_FRAGMENTS 0xffffffffu

typedef struct SwoftyGameTexture {
    uint32_t format, width, height, levels, layers;
} SwoftyGameTexture;

typedef struct SwoftyGameAssets {
    uint32_t version;
    int (*available)(void);
    int (*read)(const char *uri, uint32_t fragment, void *buf, size_t cap, size_t *len);
    int (*texture)(const char *uri, SwoftyGameTexture *out);
    int (*texture_rgba)(const char *uri, uint32_t layer, uint32_t level, void *rgba, size_t cap, uint32_t *width,
                        uint32_t *height);
    int (*catalogue_find)(const char *catalogue, const char *name, char *texture_uri, size_t cap, size_t *len,
                          uint32_t *layer);
    int (*catalogue_name)(const char *catalogue, uint32_t index, char *name, size_t cap, size_t *len);
} SwoftyGameAssets;

/* Game memory writes (standard library, swofty/game_mem.hpp, experimental), from the core export SwoftyCoreGameMem;
   not a SwoftyApi field, so SWOFTY_API_VERSION is unchanged and the table carries its own version. Table version 1.
   The owner of every call is the addon whose code calls it (the module of the return address), as the core's
   loader.log names it.
   write_data: copies n bytes from bytes into the data binding id at offset. size is the size the caller declares
   for the binding (sizeof of its type in swofty/game.hpp). The core checks that id is a data binding of the binding
   set that resolved on this build, that offset + n fits in size, that size is the one every earlier write of id
   declared, that the size bytes lie in one section of the game exe's image that is not code, that no other addon
   holds one of the bytes, and with expect (n bytes, or NULL) that the bytes there are expect now. It saves the
   bytes there on the owner's first write of the range, makes the pages writable for the copy only and puts their
   protection back. SWOFTY_ASSET_OK, SWOFTY_ASSET_UNAVAILABLE for an unknown or unresolved id or one that is not a
   data binding, SWOFTY_ASSET_INVALID for any other check that fails (the reason goes to loader.log).
   restore_data: copies back the saved bytes of the owner's writes of id (NULL: of every binding), newest first.
   SWOFTY_ASSET_OK also when the owner wrote nothing there.
   alloc: size bytes aligned to align (a power of two up to 4096) from the game allocator object allocator through
   its vtable (+0x18 alloc(self, size, align)); NULL allocator: the game's default allocator (g_Ne_DefaultAllocator).
   NULL when the allocator is not a game object whose slot points into the exe image, the arguments are out of
   range or the game's call returns NULL. free: gives p back to allocator (+0x38 free(self, p), NULL: the default
   one); a NULL p does nothing. Memory from alloc belongs to the game's heap and may be handed to game objects that
   free it themselves. Every call is safe from any thread. */
#define SWOFTY_GAME_MEM_VERSION 1

typedef struct SwoftyGameMem {
    uint32_t version;
    int (*write_data)(const char *id, size_t size, size_t offset, const void *bytes, size_t n, const void *expect);
    int (*restore_data)(const char *id);
    void *(*alloc)(void *allocator, size_t size, size_t align);
    void (*free)(void *allocator, void *p);
} SwoftyGameMem;

typedef struct SwoftyApi {
    uint32_t version;
    void (*log)(const char *fmt, ...);
    uintptr_t (*module_base)(void);
    int (*scan)(const char *section, const char *pattern, uintptr_t *out);
    uintptr_t (*resolve)(const char *id);
    int (*register_mixins)(const SwoftyMixin *mixins, size_t count);
    void *(*fields)(const void *obj, size_t size);
    int (*setting)(const char *id, uint32_t type, SwoftySettingValue *out);
    int (*watch_setting)(const char *id, SwoftySettingFn fn, void *user);
    const SwoftyAssets *assets;
    const SwoftyEvents *events;
    const SwoftyOverlay *overlay;
    const SwoftyTelemetry *telemetry;
    const SwoftyDb *db;
    const SwoftyStorage *storage;
    const SwoftyCareer *career;
    const SwoftyPopup *popup;
    const SwoftyLang *lang;
    const SwoftyCareerContent *career_content;
    const SwoftyCharacters *characters;
    const SwoftyCareerWizard *career_wizard;
    const SwoftyEra *era;
    const SwoftyRegistry *registry;
    const SwoftyHooks *hooks;
    const SwoftyServices *services;
} SwoftyApi;

typedef int (*SwoftyAddonInitFn)(const SwoftyApi *api);
typedef SwoftyAddonInitFn SwoftyModInitFn;

/* Lap host, from the core export SwoftyCoreLapHost; not a SwoftyApi field. Table version 4. What a lap module
   (a plugin that records laps and serves lap boards) needs from the core beyond the SDK. A string a function
   returns belongs to the calling thread until its next call of this table; never NULL. NULL table: a core
   without it.
   attach: the module's callbacks; one client, the last attach wins, NULL detaches. The core calls offer while
   it collects hook sets (the module calls add_hooks there) and settle once they are installed or dropped; tick
   on every flow tick; session_enter and session_watch(1) as a session starts, session_end as it ends;
   lap_line when a car starts a new lap; recording, board_session and player_id are asked by the core's toasts
   and name display.
   add_hooks: a named hook set installed like the core's own (hooks_active says whether it is in place).
   build: bit 0 the KB build, bit 1 a build the layouts are checked on. feature: a core feature switch.
   swofty_root, files_root: the game's swofty folder and the folder the launcher collects files from, UTF-8.
   mode_kind: 0 unknown, 1 time trial, 2 career, 3 other; it starts the mode watch. view_flags: the view state's
   flags. time_trial_*: the Time Trial mode's selection (track codes, entrant list, the player's team and a team
   reference's label), its track record stat (-1), setup(request JSON) for a session of that mode (0 pending,
   1 done, -1 failed with why) and setup_reset. press_list: an entrant list counts as the pressed box.
   session_unlisted: the session's list no box names. track: the track base's entry at index (0 past the end;
   kind 0 stock, 1 record, 2 older). content_ids: the stat ids of a content id registry. car, motion: the
   player's car this frame. sealing, recorded: fire laps.sealing and laps.recorded for a lap file the module
   wrote. copy: a guarded memory write. notice: one line of text the core paints at the top of the overlay frame
   (NULL or empty: none); the core asks the client notice_wanted once, at overlay setup, whether to arm the
   overlay for it, and gives screen every UI screen that opens. name_tick: the core's player name display step, run
   from the module's in-session tick (probe 1: its probe step).
   Table version 2 adds mark at the end: a timing line of the player's Time Trial lap, for server-timed laps. lap is
   the lap's number (0 to 100000), the lap_index of the lap file the lap ends in; the Time Trial plugin numbers each
   lap at its start line from 1, and a discarded lap keeps its number, so the numbers have gaps. which is 0 the start
   line, 1 sector 1, 2 sector 2, 3 the finish, and for pause n of the lap (1 to 4) 2n+2 as the game pauses and 2n+3 as
   it resumes; game_ms the game's lap clock at the line or the pause (0 at the start, at most an hour). Call it at the
   line or the pause, on the flow thread, and the finish before the lap's file is written. A core before 1.10.0
   refuses the pause marks. The core stamps the moment and hands it to the launcher, which sends it off the game's
   threads; 1 queued, 0 refused. A module takes a table of at least SWOFTY_LAP_HOST_V1_SIZE bytes and
   calls mark only on version 2 or later.
   Table version 4 adds input at the end: the input devices Windows lists and the core's virtual pad, for the lap
   file's input record. out->size is the caller's sizeof(SwoftyLapInput); the core fills at most that many bytes and
   answers 1, or 0 for a NULL or short out. It never waits: the device list is read on a thread of the core's own,
   at most every 5 seconds while someone asks, so the first answer of a process has age_s below 0 and no devices.
   pad_*: the virtual pad (XInputGetState and XInputGetCapabilities of slot 0, which the core answers while a claim
   holds it). pad_owners and pad_owners_seen are SWOFTY_LAP_PAD_* bits: who holds a claim now, and who held one
   since the process started. pad_set counts the slot 0 reads the virtual pad answered with held buttons or
   triggers, pad_idle the reads it answered with an idle pad because no real pad was in slot 0, and pad_real the
   reads a real pad passed through while a claim held it; all three only grow. devices: the game controllers,
   XInput slots first, then the HID joysticks, gamepads and multi-axis controllers Raw Input lists (an XInput pad
   is in both, its HID entry with SWOFTY_LAP_INPUT_XINPUT_HID). devices_total counts every one found, past the 16
   the array holds; keyboards and mice are counted only. name is the HID product string, UTF-8, "" when it
   could not be read; vendor and product are 0 when unknown. A module calls input only on version 4 or later, on
   a table of at least SWOFTY_LAP_HOST_V3_SIZE + sizeof(void *) bytes. */
typedef struct SwoftyLapClient {
    uint32_t size, version;
    void (*offer)(void);
    void (*settle)(void);
    void (*tick)(void);
    void (*session_enter)(void);
    void (*session_watch)(int live);
    void (*session_end)(void);
    void (*lap_line)(int car);
    int (*recording)(void);
    int (*board_session)(void);
    int (*player_id)(void *out, uint32_t size);
    void (*screen)(const char *name);
    int (*notice_wanted)(void);
} SwoftyLapClient;

typedef struct SwoftyLapTrack {
    const char *id, *code, *base, *addon, *name;
    int32_t stat_id;
    uint32_t kind, time_trial;
} SwoftyLapTrack;

typedef struct SwoftyLapCar {
    uint32_t size, has;
    float wetness, wheel_wetness, speed_kmh, throttle, brake, steer, rpm, max_rpm, g_lateral, g_long;
    int32_t gear, player, ai;
    uint8_t surface[4];
} SwoftyLapCar;

typedef struct SwoftyLapMotion {
    uint32_t size, has;
    float pos[3], vel[3], angvel[3], quat[4], spin[4], slip_angle[4], slip_ratio[4], drs;
    int32_t player, ai;
} SwoftyLapMotion;

#define SWOFTY_LAP_INPUT_DEVICES 16
#define SWOFTY_LAP_INPUT_NAME 64
#define SWOFTY_LAP_INPUT_KIND_XINPUT 1u
#define SWOFTY_LAP_INPUT_KIND_JOYSTICK 2u
#define SWOFTY_LAP_INPUT_KIND_GAMEPAD 3u
#define SWOFTY_LAP_INPUT_KIND_MULTI_AXIS 4u
#define SWOFTY_LAP_INPUT_VIRTUAL 1u
#define SWOFTY_LAP_INPUT_XINPUT_HID 2u
#define SWOFTY_LAP_PAD_TITLE 1u
#define SWOFTY_LAP_PAD_AGENT 2u
#define SWOFTY_LAP_PAD_PLUGIN 4u

/* One game controller. kind: SWOFTY_LAP_INPUT_KIND_*. slot: the XInput user index of an XInput device, 255
   otherwise. subtype: the XInput XINPUT_DEVSUBTYPE_* of an XInput device (1 gamepad, 2 wheel, 3 arcade stick,
   4 flight stick, ...), 0 otherwise. flags: SWOFTY_LAP_INPUT_VIRTUAL for slot 0 answered by the virtual pad,
   SWOFTY_LAP_INPUT_XINPUT_HID for a HID entry whose device path marks an XInput device. usage_page and usage are
   the HID top-level collection's, 0 for an XInput slot. */
typedef struct SwoftyLapInputDevice {
    uint8_t kind, slot, subtype, flags;
    uint16_t vendor, product, usage_page, usage;
    char name[SWOFTY_LAP_INPUT_NAME];
} SwoftyLapInputDevice;

typedef struct SwoftyLapInput {
    uint32_t size, version;
    uint32_t pad_owners, pad_owners_seen;
    uint64_t pad_set, pad_idle, pad_real;
    uint32_t keyboards, mice, count, devices_total;
    double age_s;
    SwoftyLapInputDevice devices[SWOFTY_LAP_INPUT_DEVICES];
} SwoftyLapInput;

#define SWOFTY_LAP_INPUT_VERSION 1

typedef void (*SwoftyLapFlowLinkFn)(uint8_t *state, uint32_t *link);
typedef int32_t (*SwoftyLapSectionFn)(void *user, const char *tag, const void *bytes, uint32_t len);

typedef struct SwoftyLapHost {
    uint32_t size, version;
    int (*attach)(const SwoftyLapClient *client);
    int (*add_hooks)(const char *name, const SwoftyMixin *mixins, size_t count);
    int (*hooks_active)(const char *name);
    int (*when_code_ready)(const char *what, void (*fn)(void));
    int (*code_ready)(void);
    /* Bit 0: the exe is the Steam KB build (PE timestamp 1789118616). Bit 1: its struct layouts were checked against the
       lap module's signatures (the KB build, its EA App link, Steam 1.0.145 and EA 1.0.145). A module that reads game
       structs asks bit 1, or feature(name) for whether one core feature is on; bit 0 stays clear on every later build. */
    uint32_t (*build)(void);
    const char *(*build_sha)(void);
    int (*feature)(const char *name);
    const char *(*swofty_root)(void);
    const char *(*files_root)(void);
    int (*session_kind)(void);
    int (*mode_kind)(void);
    const char *(*session_mode)(void);
    const char *(*session_content)(void);
    const char *(*content_title)(const char *content);
    const char *(*player_label)(uint32_t what); /* 0 team, 1 vehicle, 2 driver */
    uint32_t (*view_flags)(void);
    void *(*game_manager)(void);
    int (*flow_link_listen)(SwoftyLapFlowLinkFn listener);
    const char *(*time_trial_track)(int session);
    const char *(*time_trial_list)(void);
    int (*time_trial_team)(uint32_t *ref, const char **label);
    const char *(*time_trial_team_of)(uint32_t ref);
    int (*time_trial_track_stat)(void);
    int (*time_trial_setup)(const char *request, const char **why);
    void (*time_trial_setup_reset)(void);
    void (*press_list)(const char *entrant_list);
    int (*session_unlisted)(const char **list);
    int (*track)(uint32_t index, SwoftyLapTrack *out);
    uint32_t (*content_ids)(const char *registry, int64_t *out, uint32_t cap);
    int (*car)(SwoftyLapCar *out);
    int (*motion)(SwoftyLapMotion *out);
    uint32_t (*car_state)(void); /* bit 0 the car table resolves, bit 1 KB fields */
    uintptr_t (*player_car)(void);
    int (*sealing)(const char *path, int32_t time_ms, const uint8_t *body, uint32_t body_len, SwoftyLapSectionFn add_section,
                   void *user);
    int (*recorded)(const char *path, int32_t time_ms, int32_t valid);
    int (*copy)(void *to, const void *from, size_t n);
    void (*notice)(const char *text);
    void (*name_tick)(int probe);
    int (*mark)(int32_t lap, int32_t which, int32_t game_ms);
    /* Version 3: the core's own version (the launcher's, such as "1.10.0"), for the lap file header. */
    const char *(*core_version)(void);
    /* Version 4: the input devices and the virtual pad, SwoftyLapInput. */
    int (*input)(SwoftyLapInput *out);
} SwoftyLapHost;

#define SWOFTY_LAP_HOST_VERSION 4
#define SWOFTY_LAP_HOST_V1_SIZE offsetof(SwoftyLapHost, mark)
#define SWOFTY_LAP_HOST_V2_SIZE offsetof(SwoftyLapHost, core_version)
#define SWOFTY_LAP_HOST_V3_SIZE offsetof(SwoftyLapHost, input)
#define SWOFTY_LAP_CAR_SPEED 1u
#define SWOFTY_LAP_CAR_PEDALS 2u
#define SWOFTY_LAP_CAR_STEER 4u
#define SWOFTY_LAP_CAR_GEAR 8u
#define SWOFTY_LAP_CAR_RPM 16u
#define SWOFTY_LAP_CAR_G 32u
#define SWOFTY_LAP_CAR_SURFACE 64u
#define SWOFTY_LAP_CAR_WETNESS 128u
#define SWOFTY_LAP_CAR_WHEEL_WETNESS 256u
#define SWOFTY_LAP_MOTION_POS 1u
#define SWOFTY_LAP_MOTION_VEL 2u
#define SWOFTY_LAP_MOTION_ANGVEL 4u
#define SWOFTY_LAP_MOTION_ORIENT 8u
#define SWOFTY_LAP_MOTION_SPIN 16u
#define SWOFTY_LAP_MOTION_SLIP 32u
#define SWOFTY_LAP_MOTION_DRS 64u

/* Session host, from the core export SwoftyCoreSessionHost; not a SwoftyApi field. Table version 1. It serves
   one plugin that sets up an online session from outside the menus; each listener has one slot and a later call
   replaces it. root: the game's swofty folder, with a trailing backslash. on_ready: fn runs once the core's
   runtime setup is done, at once when it already is; the game's code is readable from then on. on_flow: every
   flow state change (the state's name hash and its new status), on the flow thread. on_screen: every screen
   the UI opens, by name. on_message: every game message before it is queued, with its reply callback and that
   callback's context; a nonzero answer takes the message, which is then not shown. on_home: the home view
   model on every home command. on_exit: the process is ending.
   pad_claim: takes (1) or drops (0) a claim on the core's virtual pad, installing it first; 0 when there is
   none, and pad_error says why. pad_set holds buttons and triggers, pad_release lets them go.
   direct_start_setup: the setup of the direct start's external target, polled on the flow thread until it
   answers 1 (done) or 2 (failed, the reason in why); 0 is pending. cover_step names the launch cover's step
   and its progress (ceiling below 0: none); cover_state copies the step's label and percent and answers 1
   while the cover is armed; cover_signal sets what the cover of an external target waits for: -1 failed,
   0 waiting, 1 shown. ui_set writes one UI view-model path (type 0: a string; 1: a bool and 2: an integer, both from
   an int32); car_category chooses a Car Category box by value as the screen would (empty: a stock one), 0 with the reason in why. */
#define SWOFTY_SESSION_HOST_VERSION 1
typedef int (*SwoftySessionSetupFn)(void *user, char *why, size_t cap);
typedef int (*SwoftySessionSignalFn)(void *user);
typedef struct SwoftySessionHost {
    uint32_t size;
    uint32_t version;
    const wchar_t *(*root)(void);
    void (*on_ready)(void (*fn)(void *user), void *user);
    void (*on_flow)(void (*fn)(uint32_t state, uint32_t status, void *user), void *user);
    void (*on_screen)(void (*fn)(const char *name, void *user), void *user);
    void (*on_message)(int (*fn)(const char *id, void *reply, void *ctx, void *user), void *user);
    void (*on_home)(void (*fn)(void *vm, void *user), void *user);
    void (*on_exit)(void (*fn)(void *user), void *user);
    int (*pad_claim)(int on);
    const char *(*pad_error)(void);
    void (*pad_set)(uint16_t buttons, uint8_t lt, uint8_t rt);
    void (*pad_release)(void);
    void (*direct_start_setup)(SwoftySessionSetupFn fn, void *user);
    void (*cover_step)(const char *what, float fraction, float ceiling);
    int (*cover_state)(char *label, size_t cap, int *percent);
    void (*cover_signal)(SwoftySessionSignalFn fn, void *user);
    int (*ui_set)(const char *path, int type, const void *value);
    int (*car_category)(const char *value, char *why, size_t cap);
} SwoftySessionHost;

typedef int (*SwoftyCoreAttachFn)(SwoftyApi *api);
typedef int (*SwoftyCoreInitFn)(const wchar_t *name, SwoftyAddonInitFn init);
typedef int (*SwoftyCoreCommitFn)(void);
typedef int (*SwoftyCoreStageFn)(int stage);
typedef int (*SwoftyAddonRegisterFn)(const SwoftyApi *api);
typedef const SwoftyRegistry *(*SwoftyCoreRegistryFn)(void);
typedef const SwoftyHooks *(*SwoftyCoreHooksFn)(void);
typedef const SwoftyServices *(*SwoftyCoreServicesFn)(void);
typedef const SwoftyCareerOps *(*SwoftyCoreCareerOpsFn)(void);
typedef const SwoftyCareerSaves *(*SwoftyCoreCareerSavesFn)(void);
typedef const SwoftyStandings *(*SwoftyCoreStandingsFn)(void);
typedef const SwoftySessionOps *(*SwoftyCoreSessionOpsFn)(void);
typedef const SwoftyCarOps *(*SwoftyCoreCarOpsFn)(void);
typedef const SwoftyContentOps *(*SwoftyCoreContentOpsFn)(void);
typedef const SwoftyLive *(*SwoftyCoreLiveFn)(void);
typedef const SwoftyMem *(*SwoftyCoreMemFn)(void);
typedef const SwoftyGameAssets *(*SwoftyCoreGameAssetsFn)(void);
typedef const SwoftyGameMem *(*SwoftyCoreGameMemFn)(void);
typedef const SwoftyLapHost *(*SwoftyCoreLapHostFn)(void);
typedef const SwoftySessionHost *(*SwoftyCoreSessionHostFn)(void);
typedef uint32_t (*SwoftyCoreLangVersionFn)(void);
typedef const SwoftyUi *(*SwoftyCoreUiFn)(void);
typedef const SwoftyRadio *(*SwoftyCoreRadioFn)(void);
typedef const SwoftyAddons *(*SwoftyCoreAddonsFn)(void);
typedef const SwoftySpeech *(*SwoftyCoreSpeechFn)(void);
typedef const SwoftyMfd *(*SwoftyCoreMfdFn)(void);
typedef const SwoftyVoice *(*SwoftyCoreVoiceFn)(void);
typedef const SwoftyMyTeam *(*SwoftyCoreMyTeamFn)(void);
typedef const SwoftyCareerWizardChoices *(*SwoftyCoreCareerWizardChoicesFn)(void);
typedef const SwoftyCareerRnd *(*SwoftyCoreCareerRndFn)(void);
typedef const SwoftyMyTeamGroups *(*SwoftyCoreMyTeamGroupsFn)(void);

#define SWOFTY_STAGE_WINDOW 1

#if defined(_WIN32)
#define SWOFTY_EXPORT __declspec(dllexport)
#else
#define SWOFTY_EXPORT __attribute__((visibility("default")))
#endif

/* Core exports for feature detection (API v9), and the addon export SWOFTY_ADDON() emits when the file
   that expands it includes swofty/registry.hpp: the loader calls SwoftyAddonRegister at the early stage,
   in load order, and SwoftyAddonInit at the stage the manifest asks for. */
SWOFTY_EXPORT const SwoftyRegistry *SwoftyCoreRegistry(void);
SWOFTY_EXPORT const SwoftyHooks *SwoftyCoreHooks(void);
SWOFTY_EXPORT const SwoftyServices *SwoftyCoreServices(void);
SWOFTY_EXPORT const SwoftyCareerOps *SwoftyCoreCareerOps(void);
SWOFTY_EXPORT const SwoftyCareerSaves *SwoftyCoreCareerSaves(void);
SWOFTY_EXPORT const SwoftyStandings *SwoftyCoreStandings(void);
SWOFTY_EXPORT const SwoftySessionOps *SwoftyCoreSessionOps(void);
SWOFTY_EXPORT const SwoftyCarOps *SwoftyCoreCarOps(void);
SWOFTY_EXPORT const SwoftyContentOps *SwoftyCoreContentOps(void);
SWOFTY_EXPORT const SwoftyLive *SwoftyCoreLive(void);
SWOFTY_EXPORT const SwoftyMem *SwoftyCoreMem(void);
SWOFTY_EXPORT const SwoftyGameAssets *SwoftyCoreGameAssets(void);
SWOFTY_EXPORT const SwoftyGameMem *SwoftyCoreGameMem(void);
SWOFTY_EXPORT const SwoftyLapHost *SwoftyCoreLapHost(void);
SWOFTY_EXPORT const SwoftySessionHost *SwoftyCoreSessionHost(void);
SWOFTY_EXPORT uint32_t SwoftyCoreLangVersion(void);
SWOFTY_EXPORT const SwoftyUi *SwoftyCoreUi(void);
SWOFTY_EXPORT const SwoftyRadio *SwoftyCoreRadio(void);
SWOFTY_EXPORT const SwoftyAddons *SwoftyCoreAddons(void);
SWOFTY_EXPORT const SwoftySpeech *SwoftyCoreSpeech(void);
SWOFTY_EXPORT const SwoftyMfd *SwoftyCoreMfd(void);
SWOFTY_EXPORT const SwoftyMyTeam *SwoftyCoreMyTeam(void);
SWOFTY_EXPORT const SwoftyCareerWizardChoices *SwoftyCoreCareerWizardChoices(void);
SWOFTY_EXPORT const SwoftyCareerRnd *SwoftyCoreCareerRnd(void);
SWOFTY_EXPORT const SwoftyMyTeamGroups *SwoftyCoreMyTeamGroups(void);

#ifdef __cplusplus
}
#endif
