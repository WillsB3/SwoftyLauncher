use super::*;

#[test]
fn career_saves_table_matches_header() {
    assert_eq!(std::mem::size_of::<SwoftyCareerSaves>(), 104);
    assert_eq!(std::mem::offset_of!(SwoftyCareerSaves, describe), 32);
    assert_eq!(std::mem::offset_of!(SwoftyCareerSaves, missing), 72);
    assert_eq!(std::mem::offset_of!(SwoftyCareerSaves, data_import), 96);
    let header = include_str!("../include/swofty_api.h");
    assert!(header.contains(&format!(
        "#define SWOFTY_CAREER_SAVES_VERSION {CAREER_SAVES_VERSION}"
    )));
    for field in [
        "int (*index)(char *json, size_t cap, size_t *len);",
        "int (*describe)(SwoftyText request_json);",
        "int (*need)(const char *addon, const char *range, const char *why);",
        "int (*data_set)(const char *career, const char *addon, uint32_t version, SwoftyText json);",
        "int (*missing)(char *json, size_t cap, size_t *len);",
        "int (*data_import)(const char *career, SwoftyText json, uint32_t flags);",
        "#define SWOFTY_CAREER_DATA_REPLACE 1u",
        "SWOFTY_EXPORT const SwoftyCareerSaves *SwoftyCoreCareerSaves(void);",
    ] {
        assert!(header.contains(field), "{field}");
    }
}

#[test]
fn layout_matches_header() {
    assert_eq!(std::mem::size_of::<SwoftyApi>(), 200);
    assert_eq!(std::mem::offset_of!(SwoftyApi, registry), 176);
    assert_eq!(std::mem::offset_of!(SwoftyApi, services), 192);
    assert_eq!(std::mem::offset_of!(SwoftyApi, era), 168);
    assert_eq!(std::mem::size_of::<SwoftyEraBox>(), 56);
    assert_eq!(std::mem::offset_of!(SwoftyEraBox, order), 32);
    assert_eq!(std::mem::offset_of!(SwoftyEraBox, time_trial_entrant_list), 40);
    assert_eq!(std::mem::offset_of!(SwoftyEraBox, only), 48);
    assert_eq!(std::mem::size_of::<SwoftyEra>(), 24);
    assert_eq!(std::mem::offset_of!(SwoftyApi, characters), 152);
    assert_eq!(std::mem::offset_of!(SwoftyApi, career_wizard), 160);
    assert_eq!(std::mem::size_of::<SwoftyCharacters>(), 64);
    assert_eq!(std::mem::size_of::<SwoftyCareerWizard>(), 72);
    assert_eq!(std::mem::size_of::<SwoftyWizardChoice>(), 72);
    assert_eq!(std::mem::size_of::<SwoftyCareerWizardChoices>(), 56);
    assert_eq!(std::mem::offset_of!(SwoftyApi, career), 120);
    assert_eq!(std::mem::offset_of!(SwoftyApi, popup), 128);
    assert_eq!(std::mem::offset_of!(SwoftyApi, lang), 136);
    assert_eq!(std::mem::offset_of!(SwoftyApi, career_content), 144);
    assert_eq!(std::mem::size_of::<SwoftyLang>(), 56);
    assert_eq!(std::mem::size_of::<SwoftyCareer>(), 80);
    assert_eq!(std::mem::offset_of!(SwoftyCareer, block), 64);
    assert_eq!(std::mem::size_of::<SwoftyCareerStart>(), 80);
    assert_eq!(std::mem::offset_of!(SwoftyCareerStart, route), 16);
    assert_eq!(std::mem::size_of::<SwoftyPopup>(), 16);
    assert_eq!(std::mem::size_of::<SwoftyHud>(), 32);
    assert_eq!(std::mem::offset_of!(SwoftyHud, toast), 16);
    assert_eq!(std::mem::size_of::<SwoftyCareerContentDesc>(), 80);
    assert_eq!(std::mem::offset_of!(SwoftyCareerContentDesc, car_group), 64);
    assert_eq!(std::mem::offset_of!(SwoftyCareerContentDesc, careers), 72);
    assert_eq!(std::mem::size_of::<SwoftyCareerContentInfo>(), 352);
    assert_eq!(std::mem::offset_of!(SwoftyCareerContentInfo, id), 32);
    assert_eq!(std::mem::size_of::<SwoftyCareerContent>(), 40);
    assert_eq!(std::mem::size_of::<SwoftyFlowState>(), 88);
    assert_eq!(std::mem::offset_of!(SwoftyFlowState, name), 24);
    assert_eq!(std::mem::size_of::<SwoftyCareerState>(), 80);
    assert_eq!(std::mem::offset_of!(SwoftyCareerState, key), 48);
    assert_eq!(std::mem::offset_of!(SwoftyApi, assets), 72);
    assert_eq!(std::mem::offset_of!(SwoftyApi, events), 80);
    assert_eq!(std::mem::offset_of!(SwoftyApi, overlay), 88);
    assert_eq!(std::mem::offset_of!(SwoftyApi, telemetry), 96);
    assert_eq!(std::mem::offset_of!(SwoftyApi, db), 104);
    assert_eq!(std::mem::offset_of!(SwoftyApi, storage), 112);
    assert_eq!(std::mem::size_of::<SwoftyAssets>(), 64);
    assert_eq!(std::mem::offset_of!(SwoftyAssets, db_set_raw), 32);
    assert_eq!(std::mem::offset_of!(SwoftyAssets, overlay_file), 56);
    assert_eq!(std::mem::size_of::<SwoftyFragment>(), 24);
    assert_eq!(std::mem::size_of::<SwoftyEvent>(), 48);
    assert_eq!(std::mem::size_of::<SwoftyEvents>(), 32);
    assert_eq!(std::mem::size_of::<SwoftyOverlay>(), 88);
    assert_eq!(std::mem::size_of::<SwoftyCarState>(), 192);
    assert_eq!(std::mem::size_of::<SwoftySessionState>(), 80);
    assert_eq!(std::mem::size_of::<SwoftyParticipant>(), 92);
    assert_eq!(std::mem::size_of::<SwoftyTelemetryFeed>(), 6920);
    assert_eq!(std::mem::offset_of!(SwoftyTelemetryFeed, cars), 104);
    assert_eq!(std::mem::size_of::<SwoftyTelemetry>(), 40);
    assert_eq!(std::mem::size_of::<SwoftyDbValue>(), 32);
    assert_eq!(std::mem::offset_of!(SwoftyDbValue, i), 8);
    assert_eq!(std::mem::offset_of!(SwoftyDbValue, s), 24);
    assert_eq!(std::mem::size_of::<SwoftyDbCursor>(), 32);
    assert_eq!(std::mem::size_of::<SwoftyDb>(), 96);
    assert_eq!(std::mem::size_of::<SwoftyStorage>(), 56);
    assert_eq!(std::mem::offset_of!(SwoftyApi, log), 8);
    assert_eq!(std::mem::offset_of!(SwoftyApi, scan), 24);
    assert_eq!(std::mem::offset_of!(SwoftyApi, fields), 48);
    assert_eq!(std::mem::offset_of!(SwoftyApi, setting), 56);
    assert_eq!(std::mem::offset_of!(SwoftyApi, watch_setting), 64);
    assert_eq!(std::mem::size_of::<SwoftyMixin>(), 32);
    assert_eq!(std::mem::size_of::<SwoftySettingValue>(), 24);
    assert_eq!(std::mem::offset_of!(SwoftySettingValue, slider), 8);
    assert_eq!(std::mem::offset_of!(SwoftySettingValue, choice), 16);
    assert!(HEADER.contains(&format!("#define SWOFTY_API_VERSION {SWOFTY_API_VERSION}")));
    for name in [
        "SwoftyAddonInitFn",
        "SwoftyModInitFn",
        "SWOFTY_MIXIN_ON_LOAD = 6",
        "SWOFTY_SETTING_CHOICE = 3",
        "watch_setting",
        "SWOFTY_ASSET_UNAVAILABLE = 2",
        "const SwoftyAssets *assets;",
        "const SwoftyEvents *events;",
        "const SwoftyOverlay *overlay;",
        "const SwoftyTelemetry *telemetry;",
        "const SwoftyDb *db;",
        "const SwoftyStorage *storage;",
        "const SwoftyCareer *career;",
        "const SwoftyPopup *popup;",
        "const SwoftyLang *lang;",
        "} SwoftyLang;",
        "#define SWOFTY_RADIO_VERSION 2",
        "#define SWOFTY_RADIO_TEXT_BYTES 240",
        "} SwoftyRadioLine;",
        "SwoftyCoreRadio(void);",
        "#define SWOFTY_ADDONS_VERSION 1",
        "} SwoftyAddons;",
        "SwoftyCoreAddons(void);",
        "#define SWOFTY_SPEECH_VERSION 1",
        "} SwoftySpeechValue;",
        "} SwoftySpeech;",
        "SwoftyCoreSpeech(void);",
        "#define SWOFTY_MFD_VERSION 1",
        "} SwoftyMfd;",
        "SwoftyCoreMfd(void);",
        "#define SWOFTY_MY_TEAM_VERSION 2",
        "} SwoftyMyTeamInfo;",
        "} SwoftyMyTeam;",
        "SwoftyCoreMyTeam(void);",
        "#define SWOFTY_CAREER_WIZARD_CHOICES_VERSION 1",
        "} SwoftyWizardChoice;",
        "} SwoftyCareerWizardChoices;",
        "SwoftyCoreCareerWizardChoices(void);",
        "#define SWOFTY_MY_TEAM_GROUPS_VERSION 1",
        "} SwoftyMyTeamGroups;",
        "SwoftyCoreMyTeamGroups(void);",
        "#define SWOFTY_CAREER_RND_VERSION 1",
        "} SwoftyCareerRnd;",
        "SwoftyCoreCareerRnd(void);",
        "#define SWOFTY_EVENT_CAREER_STARTING \"career.starting\"",
        "SWOFTY_CAREER_START_CONTINUE = 2",
        "} SwoftyCareerStart;",
        "const SwoftyCareerContent *career_content;",
        "#define SWOFTY_EVENT_CAREER_CONTENT_PRESSED \"career.content.pressed\"",
        "} SwoftyCareerContentInfo;",
        "const SwoftyCharacters *characters;",
        "const SwoftyCareerWizard *career_wizard;",
        "#define SWOFTY_API_CHARACTERS 1",
        "#define SWOFTY_API_CAREER_WIZARD 1",
        "const SwoftyEra *era;",
        "#define SWOFTY_API_ERA 3",
        "const SwoftyRegistry *registry;",
        "const SwoftyHooks *hooks;",
        "const SwoftyServices *services;",
        "#define SWOFTY_REGISTRY_VERSION 1",
        "SwoftyCoreRegistry(void);",
        "#define SWOFTY_MEM_VERSION 1",
        "SwoftyCoreMem(void);",
        "#define SWOFTY_GAME_ASSETS_VERSION 1",
        "SwoftyCoreGameAssets(void);",
        "int (*load_image_rgba)(const char *id, uint32_t width, uint32_t height, const void *rgba);",
        "} SwoftyEraBox;",
        "#define SWOFTY_EVENT_CAREER_HUB \"career.hub\"",
        "} SwoftyCareerState;",
        "#define SWOFTY_EVENT_SESSION_START \"session.start\"",
        "#define SWOFTY_TELEMETRY_VERSION 2",
        "#define SWOFTY_EVENT_TELEMETRY_OVERTAKE \"telemetry.overtake\"",
        "#define SWOFTY_OVERLAY_VERSION 6",
        "uint32_t joy_pressed;",
        "void (*polygon_concave)(SwoftyPaint *paint, const float *xy, uint32_t count, uint32_t rgba);",
        "#define SWOFTY_LANG_VERSION 2",
        "SwoftyCoreLangVersion(void);",
        "} SwoftyInput;",
        "} SwoftyTextStyle;",
        "SWOFTY_DB_BOOL = 5",
        "} SwoftyTelemetryFeed;",
    ] {
        assert!(HEADER.contains(name), "{name}");
    }
    for name in [
        "SWOFTY_SETTING(",
        "SWOFTY_ON_CHANGE(",
        "struct setting",
        "SWOFTY_ADDON(",
        "SWOFTY_MOD(",
    ] {
        assert!(MIXIN_HEADER.contains(name), "{name}");
    }
}

#[test]
fn template_headers_match() {
    assert_eq!(
        include_str!("../../../templates/addon/native/include/swofty_api.h"),
        HEADER
    );
    assert_eq!(
        include_str!("../../../templates/addon/native/include/swofty/mixin.hpp"),
        MIXIN_HEADER
    );
    assert_eq!(
        include_str!("../../../templates/addon/native/include/swofty/assets.hpp"),
        ASSETS_HEADER
    );
    assert_eq!(
        include_str!("../../../templates/addon/native/include/swofty/events.hpp"),
        EVENTS_HEADER
    );
    assert_eq!(
        include_str!("../../../templates/addon/native/include/swofty/overlay.hpp"),
        OVERLAY_HEADER
    );
    assert_eq!(
        include_str!("../../../templates/addon/native/include/swofty/overlay_ui.hpp"),
        OVERLAY_UI_HEADER
    );
    assert_eq!(
        include_str!("../../../templates/addon/native/include/swofty/overlay_path.hpp"),
        OVERLAY_PATH_HEADER
    );
    assert_eq!(
        include_str!("../../../templates/addon/native/include/swofty/telemetry.hpp"),
        TELEMETRY_HEADER
    );
    assert_eq!(
        include_str!("../../../templates/addon/native/include/swofty/live.hpp"),
        LIVE_HEADER
    );
    assert_eq!(
        include_str!("../../../templates/addon/native/include/swofty/db.hpp"),
        DB_HEADER
    );
    assert_eq!(
        include_str!("../../../templates/addon/native/include/swofty/storage.hpp"),
        STORAGE_HEADER
    );
    assert_eq!(
        include_str!("../../../templates/addon/native/include/swofty/game_assets.hpp"),
        GAME_ASSETS_HEADER
    );
    assert_eq!(
        include_str!("../../../templates/addon/native/include/swofty/career.hpp"),
        CAREER_HEADER
    );
    assert_eq!(
        include_str!("../../../templates/addon/native/include/swofty/mem.hpp"),
        MEM_HEADER
    );
    assert_eq!(
        include_str!("../../../templates/addon/native/include/swofty/popup.hpp"),
        POPUP_HEADER
    );
    assert_eq!(
        include_str!("../../../templates/addon/native/include/swofty/lang.hpp"),
        LANG_HEADER
    );
    assert_eq!(
        include_str!("../../../templates/addon/native/include/swofty/career_content.hpp"),
        CAREER_CONTENT_HEADER
    );
    assert!(CAREER_CONTENT_HEADER.contains(CAREER_CONTENT_EXPORT));
    assert_eq!(
        include_str!("../../../templates/addon/native/include/swofty/characters.hpp"),
        CHARACTERS_HEADER
    );
    assert_eq!(
        include_str!("../../../templates/addon/native/include/swofty/career_wizard.hpp"),
        CAREER_WIZARD_HEADER
    );
    assert_eq!(
        include_str!("../../../templates/addon/native/include/swofty/era.hpp"),
        ERA_HEADER
    );
    assert_eq!(
        include_str!("../../../templates/addon/native/include/swofty/hud.hpp"),
        HUD_HEADER
    );
    assert_eq!(
        include_str!("../../../templates/addon/native/include/swofty/postfx.hpp"),
        POSTFX_HEADER
    );
    assert_eq!(
        include_str!("../../../templates/addon/native/include/swofty/postfx_vr.h"),
        POSTFX_VR_HEADER
    );
    assert_eq!(
        include_str!("../../../templates/addon/native/include/swofty/ease.hpp"),
        EASE_HEADER
    );
    assert_eq!(
        include_str!("../../../templates/addon/native/include/swofty/hud_format.hpp"),
        HUD_FORMAT_HEADER
    );
    assert_eq!(
        include_str!("../../../templates/addon/native/include/swofty/hud_frame.hpp"),
        HUD_FRAME_HEADER
    );
    assert_eq!(
        include_str!("../../../templates/addon/native/include/swofty/hud_leaves.hpp"),
        HUD_LEAVES_HEADER
    );
    assert_eq!(
        include_str!("../../../templates/addon/native/include/swofty/hud_slot.hpp"),
        HUD_SLOT_HEADER
    );
    assert_eq!(
        include_str!("../../../templates/addon/native/include/swofty/log_csv.hpp"),
        LOG_CSV_HEADER
    );
    assert_eq!(
        include_str!("../../../templates/addon/native/include/swofty/settings_struct.hpp"),
        SETTINGS_STRUCT_HEADER
    );
    assert_eq!(
        include_str!("../../../templates/addon/native/include/swofty/timing.hpp"),
        TIMING_HEADER
    );
    assert_eq!(
        include_str!("../../../templates/addon/native/include/swofty/fake_hud.hpp"),
        FAKE_HUD_HEADER
    );
    assert_eq!(
        include_str!("../../../templates/addon/native/include/swofty/fake_live.hpp"),
        FAKE_LIVE_HEADER
    );
    assert_eq!(
        include_str!("../../../templates/addon/native/include/swofty/addons.hpp"),
        ADDONS_HEADER
    );
    assert_eq!(
        include_str!("../../../templates/addon/native/include/swofty/mfd.hpp"),
        MFD_HEADER
    );
}

#[test]
fn capability_names_round_trip() {
    for c in Capability::ALL {
        assert_eq!(Capability::parse(c.as_str()), Some(c));
    }
    assert!(Capability::Assets.available_in(4));
    assert!(!Capability::Assets.available_in(3));
    for c in [
        Capability::ReadDb,
        Capability::OnFrame,
        Capability::Events,
        Capability::Overlay,
        Capability::Telemetry,
        Capability::Storage,
    ] {
        assert!(c.available_in(5));
        assert!(!c.available_in(4));
    }
    assert!(Capability::Career.available_in(6));
    assert!(!Capability::Career.available_in(5));
    assert!(Capability::Popup.available_in(7));
    assert!(!Capability::Popup.available_in(6));
    assert!(Capability::Lang.available_in(8));
    assert!(!Capability::Lang.available_in(7));
}

#[test]
fn assets_header_wraps_every_call() {
    for name in [
        "enum class Result { ok, late, unavailable, invalid };",
        "bool available(",
        "Result register_group(",
        "Result put_resource(",
        "Result db_set(std::string_view key",
        "Result db_set(uint64_t hash",
        "Result lang_set(",
        "Result lang_table(",
        "Result overlay_file(",
    ] {
        assert!(ASSETS_HEADER.contains(name), "{name}");
    }
}

#[test]
fn stdlib_headers_wrap_every_call() {
    for name in [
        "namespace swofty::events {",
        "bool available(",
        "Result subscribe(",
        "Result on_frame(",
        "Result unsubscribe(",
    ] {
        assert!(EVENTS_HEADER.contains(name), "{name}");
    }
    for name in [
        "namespace swofty::overlay {",
        "Result on_paint(",
        "void rect(",
        "void text(",
        "Result load_image(",
        "Result image(",
        "inline bool v2()",
        "void rect_rounded(",
        "void arc(",
        "void polyline(",
        "struct TextStyle",
        "Result image_nine(",
        "void push_clip(",
        "Rect safe_area(",
        "float ui_scale(",
        "inline bool v3()",
        "inline Input input(",
        "inline Result focus(",
        "inline bool v5()",
        "inline Result load_font(",
        "inline Result load_font_memory(",
        "inline void polygon_concave(",
        "std::string_view font;",
        "inline bool v6()",
        "bool joy_hit(uint32_t button) const",
        "bool joy_held(uint32_t button) const",
        "bool any_pressed() const",
    ] {
        assert!(OVERLAY_HEADER.contains(name), "{name}");
    }
    for name in ["struct PathVertex", "inline uint32_t flatten_path("] {
        assert!(OVERLAY_PATH_HEADER.contains(name), "{name}");
    }
    for name in [
        "namespace swofty::overlay::ui {",
        "inline Rect panel(",
        "inline bool button(",
        "inline bool toggle(",
        "inline bool slider(",
        "bool list(",
        "inline void draw_toasts(",
        "inline bool text_field(",
    ] {
        assert!(OVERLAY_UI_HEADER.contains(name), "{name}");
    }
    for name in [
        "namespace swofty::telemetry {",
        "Result session(",
        "Result car(",
        "Result participant(",
        "Result shared_memory(",
    ] {
        assert!(TELEMETRY_HEADER.contains(name), "{name}");
    }
    for name in [
        "namespace swofty::db {",
        "Result get(",
        "Result int_at(",
        "Result row(",
        "Result step(",
        "Result cell(",
    ] {
        assert!(DB_HEADER.contains(name), "{name}");
    }
    for name in [
        "namespace swofty::storage {",
        "Result read(",
        "Result write(",
        "Result append(",
        "Result remove(",
        "Result list(",
    ] {
        assert!(STORAGE_HEADER.contains(name), "{name}");
    }
}

#[test]
fn speech_constants_match_header() {
    let define = |name: &str| -> i64 {
        let prefix = format!("#define {name} ");
        let line = HEADER
            .lines()
            .find(|l| l.starts_with(&prefix))
            .unwrap_or_else(|| panic!("{name}"));
        let value = line[prefix.len()..].trim();
        match value.strip_prefix("0x") {
            Some(hex) => i64::from_str_radix(hex, 16).unwrap(),
            None => value.parse().unwrap(),
        }
    };
    assert_eq!(define("SWOFTY_SPEECH_VERSION"), SPEECH_VERSION as i64);
    assert_eq!(define("SWOFTY_SPEECH_NAME_BYTES"), SPEECH_NAME_BYTES as i64);
    assert_eq!(define("SWOFTY_SPEECH_PARTS"), SPEECH_PARTS as i64);
    assert_eq!(define("SWOFTY_SPEECH_VALUES"), SPEECH_VALUES as i64);
    assert_eq!(define("SWOFTY_SPEECH_MUTES"), SPEECH_MUTES as i64);
    assert_eq!(define("SWOFTY_SPEECH_ANY_CATEGORY"), SPEECH_ANY_CATEGORY as i64);
    for (name, value) in [
        ("SWOFTY_SPEECH_SECONDS = 1", SPEECH_SECONDS as i32),
        ("SWOFTY_SPEECH_LAPTIME = 2", SPEECH_LAPTIME as i32),
        ("SWOFTY_SPEECH_NUMBER = 3", SPEECH_NUMBER as i32),
        ("SWOFTY_SPEECH_OK = 0", SPEECH_OK),
        ("SWOFTY_SPEECH_OFF = 1", SPEECH_OFF),
        ("SWOFTY_SPEECH_NO_ADDON = 2", SPEECH_NO_ADDON),
        ("SWOFTY_SPEECH_UNKNOWN = 3", SPEECH_UNKNOWN),
        ("SWOFTY_SPEECH_BAD = 4", SPEECH_BAD),
        ("SWOFTY_SPEECH_FULL = 5", SPEECH_FULL),
    ] {
        assert!(HEADER.contains(name), "{name}");
        assert_eq!(name.rsplit("= ").next().unwrap().parse::<i32>().unwrap(), value);
    }
}

#[test]
fn mfd_constants_match_header() {
    let define = |name: &str| -> i64 {
        let prefix = format!("#define {name} ");
        let line = HEADER
            .lines()
            .find(|l| l.starts_with(&prefix))
            .unwrap_or_else(|| panic!("{name}"));
        line[prefix.len()..].trim().parse().unwrap()
    };
    assert_eq!(define("SWOFTY_MFD_VERSION"), MFD_VERSION as i64);
    assert_eq!(define("SWOFTY_MFD_ROW_BYTES"), MFD_ROW_BYTES as i64);
    assert_eq!(define("SWOFTY_MFD_ADDON_BYTES"), MFD_ADDON_BYTES as i64);
    assert_eq!(define("SWOFTY_MFD_TEXT_BYTES"), MFD_TEXT_BYTES as i64);
    assert_eq!(define("SWOFTY_MFD_LABEL_BYTES"), MFD_LABEL_BYTES as i64);
    assert_eq!(define("SWOFTY_MFD_OK"), MFD_OK as i64);
    assert_eq!(define("SWOFTY_MFD_NO_ROW"), MFD_NO_ROW as i64);
    assert_eq!(define("SWOFTY_MFD_BAD_VALUE"), MFD_BAD_VALUE as i64);
    assert_eq!(define("SWOFTY_MFD_OFF"), MFD_OFF as i64);
    assert_eq!(define("SWOFTY_MFD_TONE_WHITE"), MFD_TONE_WHITE as i64);
    assert_eq!(define("SWOFTY_MFD_TONE_GREEN"), MFD_TONE_GREEN as i64);
    assert_eq!(define("SWOFTY_MFD_TONE_AMBER"), MFD_TONE_AMBER as i64);
    assert_eq!(define("SWOFTY_MFD_TONE_RED"), MFD_TONE_RED as i64);
}

#[test]
fn radio_constants_match_header() {
    let define = |name: &str| -> i64 {
        let prefix = format!("#define {name} ");
        let line = HEADER
            .lines()
            .find(|l| l.starts_with(&prefix))
            .unwrap_or_else(|| panic!("{name}"));
        let value = line[prefix.len()..].trim();
        match value.strip_prefix("0x") {
            Some(hex) => i64::from_str_radix(hex, 16).unwrap(),
            None => value.parse().unwrap(),
        }
    };
    assert_eq!(define("SWOFTY_RADIO_VERSION"), RADIO_VERSION as i64);
    assert_eq!(define("SWOFTY_RADIO_TEXT_BYTES"), RADIO_TEXT_BYTES as i64);
    assert_eq!(define("SWOFTY_RADIO_AUDIO_BYTES"), RADIO_AUDIO_BYTES as i64);
    assert_eq!(define("SWOFTY_RADIO_DRIVER_BYTES"), RADIO_DRIVER_BYTES as i64);
    assert_eq!(define("SWOFTY_RADIO_ADDON_BYTES"), RADIO_ADDON_BYTES as i64);
    assert_eq!(define("SWOFTY_RADIO_NO_CAR"), RADIO_NO_CAR as i64);
    assert_eq!(define("SWOFTY_RADIO_MIN_MS"), RADIO_MIN_MS as i64);
    assert_eq!(define("SWOFTY_RADIO_MAX_MS"), RADIO_MAX_MS as i64);
    assert_eq!(define("SWOFTY_RADIO_RATE_LINES"), RADIO_RATE_LINES as i64);
    assert_eq!(define("SWOFTY_RADIO_RATE_WINDOW_MS"), RADIO_RATE_WINDOW_MS as i64);
    assert_eq!(define("SWOFTY_RADIO_QUEUE_LINES"), RADIO_QUEUE_LINES as i64);
    assert_eq!(define("SWOFTY_RADIO_WAIT_MS"), RADIO_WAIT_MS as i64);
    assert_eq!(define("SWOFTY_RADIO_CLIPS"), RADIO_CLIPS as i64);
    assert_eq!(define("SWOFTY_RADIO_CROSSFADE_MS"), RADIO_CROSSFADE_MS as i64);
    assert_eq!(define("SWOFTY_RADIO_GAIN_MAX"), RADIO_GAIN_MAX as i64);
    assert_eq!(define("SWOFTY_RADIO_LIMIT_MILLIDB"), RADIO_LIMIT_MILLIDB as i64);
    assert_eq!(define("SWOFTY_RADIO_TRANSCRIPT"), RADIO_TRANSCRIPT as i64);
    for (name, value) in [
        ("SWOFTY_RADIO_OK = 0", RADIO_OK),
        ("SWOFTY_RADIO_OFF = 1", RADIO_OFF),
        ("SWOFTY_RADIO_NO_ADDON = 2", RADIO_NO_ADDON),
        ("SWOFTY_RADIO_BAD_TEXT = 3", RADIO_BAD_TEXT),
        ("SWOFTY_RADIO_TOO_LONG = 4", RADIO_TOO_LONG),
        ("SWOFTY_RADIO_BAD_AUDIO = 5", RADIO_BAD_AUDIO),
        ("SWOFTY_RADIO_BAD_SPEAKER = 6", RADIO_BAD_SPEAKER),
        ("SWOFTY_RADIO_RATE_LIMITED = 7", RADIO_RATE_LIMITED),
        ("SWOFTY_RADIO_FULL = 8", RADIO_FULL),
        ("SWOFTY_RADIO_UNKNOWN = 9", RADIO_UNKNOWN),
    ] {
        assert!(HEADER.contains(name), "{name}");
        assert_eq!(name.rsplit("= ").next().unwrap().parse::<i32>().unwrap(), value);
    }
    assert!(HEADER.contains("SWOFTY_RADIO_ENGINEER = 0"));
    assert!(HEADER.contains("SWOFTY_RADIO_DRIVER = 1"));
    assert!(HEADER.contains("SWOFTY_RADIO_OTHER = 0"));
    assert!(HEADER.contains("SWOFTY_RADIO_STRATEGY = 1"));
    assert!(HEADER.contains("SWOFTY_RADIO_INCIDENT = 2"));
    assert_eq!(
        (
            RADIO_ENGINEER,
            RADIO_DRIVER,
            RADIO_OTHER,
            RADIO_STRATEGY,
            RADIO_INCIDENT
        ),
        (0, 1, 0, 1, 2)
    );
}

#[test]
fn voice_constants_match_header() {
    let define = |name: &str| -> i64 {
        let prefix = format!("#define {name} ");
        let line = HEADER
            .lines()
            .find(|l| l.starts_with(&prefix))
            .unwrap_or_else(|| panic!("{name}"));
        let value = line[prefix.len()..].trim().trim_end_matches('u');
        match value.strip_prefix("0x") {
            Some(hex) => i64::from_str_radix(hex, 16).unwrap(),
            None => value.parse().unwrap(),
        }
    };
    assert_eq!(define("SWOFTY_VOICE_VERSION"), VOICE_VERSION as i64);
    assert_eq!(define("SWOFTY_VOICE_TEXT_BYTES"), VOICE_TEXT_BYTES as i64);
    assert_eq!(define("SWOFTY_VOICE_PHRASE_BYTES"), VOICE_PHRASE_BYTES as i64);
    assert_eq!(define("SWOFTY_VOICE_ADDON_BYTES"), VOICE_ADDON_BYTES as i64);
    assert_eq!(define("SWOFTY_VOICE_COMMANDS"), VOICE_COMMANDS as i64);
    assert_eq!(define("SWOFTY_VOICE_ID_BIT"), VOICE_ID_BIT as i64);
    for (name, value) in [
        ("SWOFTY_VOICE_OK = 0", VOICE_OK),
        ("SWOFTY_VOICE_OFF = 1", VOICE_OFF),
        ("SWOFTY_VOICE_NO_ADDON = 2", VOICE_NO_ADDON),
        ("SWOFTY_VOICE_TAKEN = 3", VOICE_TAKEN),
        ("SWOFTY_VOICE_LATE = 4", VOICE_LATE),
        ("SWOFTY_VOICE_NOT_RECOGNISER = 5", VOICE_NOT_RECOGNISER),
        ("SWOFTY_VOICE_BAD_TEXT = 6", VOICE_BAD_TEXT),
        ("SWOFTY_VOICE_FULL = 7", VOICE_FULL),
        ("SWOFTY_VOICE_TOO_SMALL = 8", VOICE_TOO_SMALL),
        ("SWOFTY_VOICE_NOT_ACTIVE = 9", VOICE_NOT_ACTIVE),
        ("SWOFTY_VOICE_STATE_OFF = 0", VOICE_STATE_OFF),
        ("SWOFTY_VOICE_STATE_GAME = 1", VOICE_STATE_GAME),
        ("SWOFTY_VOICE_STATE_WAITING = 2", VOICE_STATE_WAITING),
        ("SWOFTY_VOICE_STATE_IDLE = 3", VOICE_STATE_IDLE),
        ("SWOFTY_VOICE_STATE_LISTENING = 4", VOICE_STATE_LISTENING),
    ] {
        assert!(HEADER.contains(name), "{name}");
        assert_eq!(name.rsplit("= ").next().unwrap().parse::<i32>().unwrap(), value);
    }
}

#[test]
fn career_rnd_table_matches_header() {
    assert!(HEADER.contains(&format!(
        "#define SWOFTY_CAREER_RND_VERSION {CAREER_RND_VERSION}\n"
    )));
}

#[test]
fn my_team_constants_match_header() {
    assert!(HEADER.contains(&format!("#define SWOFTY_MY_TEAM_VERSION {MY_TEAM_VERSION}\n")));
    assert!(HEADER.contains(&format!(
        "enum {{ SWOFTY_MY_TEAM_EXISTING = {MY_TEAM_EXISTING} }};"
    )));
    assert!(HEADER.contains(&format!(
        "enum {{ SWOFTY_MY_TEAM_RELEASE_OLD = {MY_TEAM_RELEASE_OLD} }};"
    )));
}
