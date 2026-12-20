"""Every native test: what it builds, how it runs and the title CI reports it under.

tools/test_graph.py turns this list into ninja targets. A Unit is one test source built into one executable, with
the host C++ compiler or with zig, that runs from native/test. A Script runs a command, mostly a shell script, on
every invocation, after the scripts its `after` names. A Script's Programs are built into its folder in the graph
first, where Programs of different scripts share every object they compile alike, and `{out}` in its command is that
folder. Objects for the target `host` build with the host C++ compiler; a Program `when='sanitizers'` builds only
when that compiler links -fsanitize=address,undefined. Wine tests start a fake F1_25.exe under Wine and run only in
CI. The Wine test's cases (the CASES line of run_wine_test.sh) are scripts of their own that share one setup and run
side by side; the group `wine` runs them all.
"""

import glob
import os
import re
from dataclasses import dataclass, field

LINUX, WINDOWS, HOST = 'x86_64-linux-musl', 'x86_64-windows-gnu', 'host'


@dataclass
class Unit:
    """A test source built into one executable. `inputs` are the files, as globs relative to native/, it reads
    beyond the files its `args` name, so a change to one runs it again."""
    name: str
    title: str
    compiler: str = 'gcc'
    args: list = field(default_factory=list)
    inputs: list = field(default_factory=list)

    @property
    def source(self):
        return f'test/{self.name}_test.cpp'


@dataclass
class Objects:
    """Sources, relative to native/, compiled with the same flags for one target: a zig target triple or HOST."""
    sources: list
    flags: list
    target: str = LINUX


@dataclass
class Program:
    """An executable, a DLL (kind 'dll') or the object of one source (kind 'obj') linked from Objects."""
    out: str
    objects: list
    kind: str = 'exe'
    ldflags: list = field(default_factory=list)
    when: str = ''


@dataclass
class Script:
    name: str
    title: str
    command: list
    wine: bool = False
    after: list = field(default_factory=list)
    group: str = ''
    programs: list = field(default_factory=list)
    cwd: str = '..'


# Built with the host C++ compiler, or with zig for x86_64-linux-musl where the compiler is zig.
UNITS = [
    Unit('abi_layout', 'Live car and standings ABI layout unit test'),
    Unit('f1m_abi_layout', 'F1 Manager 2024 plugin ABI layout unit test'),
    Unit('activity_resume', 'Activity resume guard unit test'),
    Unit('ai_behaviour_cell', 'AI behaviour cell guard unit test'),
    Unit('compound_notice', 'Tyre and compound notice guard unit test'),
    Unit('results_points', 'Session results points guard unit test'),
    Unit('ui_walk', 'UI walk guard unit test'),
    Unit('ai_corner', 'AI brake line guard unit test'),
    Unit('ai_curves', 'AI team curves guard unit test'),
    Unit('ai_line_set', 'AI line set guard unit test'),
    Unit('ai_marker_cap', 'AI marker cap guard unit test'),
    Unit('ai_vehicle_slots', 'AI vehicle slot guard unit test'),
    Unit('collision_pool', 'Collision tile pool unit test'),
    Unit('trackinfo_tiles', 'TrackInfo height tiles unit test'),
    Unit('audio_queue', 'Audio job queue fix unit test'),
    Unit('badge_keys', 'Badge key map unit test'),
    Unit('direct_start', 'Direct start unit test'),
    Unit('direct_start_tt', 'Direct start Time Trial unit test'),
    Unit('characters_logic', 'Character override rules unit test'),
    Unit('wizard_choices', 'Career wizard choice rules unit test'),
    Unit('my_team_overview', 'My Team overview tile rules unit test'),
    Unit('dred', 'GPU device removal report unit test'),
    Unit('report_text', 'Crash report section text unit test'),
    Unit('hook_set', 'Core mixin set state unit test'),
    Unit('binding_policy', 'Binding drop policy unit test'),
    Unit('ers_newlap', 'ERS new-lap site unit test'),
    Unit('ers_mode', 'ERS mode guard offset unit test'),
    Unit('cutscene_team', 'Cutscene team record guard unit test'),
    Unit('estimate_laptime', 'Estimate lap time guard unit test'),
    Unit('fe_tile_guard', 'Front-end tile list guard unit test'),
    Unit('game_message_log', 'Stock game message log unit test'),
    Unit('gamelog_table', 'Game log channel table sections unit test', args=['../src/gamelog/log_channels.tsv'],
         inputs=['src/gamelog/log_channels.tsv']),
    Unit('garage_crew', 'Garage crew guard unit test'),
    Unit('garage_setup', 'Garage setup guard unit test'),
    Unit('setup_layout', 'Setup layout unit test'),
    Unit('setup_row_text', 'Setup row text over the number formatter unit test'),
    Unit('setup_steps', 'Setup steps read unit test'),
    Unit('garage_slots', 'Garage slot guard unit test'),
    Unit('gp_continue', 'Grand Prix continue guard unit test'),
    Unit('gp_track', 'Grand Prix remembered-track fallback unit test'),
    Unit('gp_weekend_track', 'Weekend track guard unit test'),
    Unit('grade', 'Shader look unit test'),
    Unit('heap_sizes', 'Heap size table unit test'),
    Unit('hud_leaves', 'HUD leaf table unit test'),
    Unit('hud_osd', 'HUD runtime headers test'),
    Unit('career_calendar', 'Data career calendar and ratings plan unit test'),
    Unit('hub_calendar', 'Career hub calendar diagnostic unit test'),
    Unit('input_devices', 'Lap host input devices table unit test'),
    Unit('lap_marks', 'Lap timing marks and lap host table unit test'),
    Unit('leaderboard_guard', 'Leaderboard guard unit test'),
    Unit('live_car', 'Live car signal mapping unit test'),
    Unit('load_stall', 'Load-stall watchdog trigger unit test'),
    Unit('log_csv', 'CSV recorder unit test'),
    Unit('main_menu', 'Main menu logic unit test'),
    Unit('mem_scan', 'Memory scan helpers unit test'),
    Unit('my_team_adopt', 'My Team adoption line-up plan unit test'),
    Unit('my_team_season_move', 'My Team season-end driver move guard unit test'),
    Unit('my_team_switch', 'My Team Team Principal move unit test'),
    Unit('myteam_partrates', 'My Team part rates guard unit test'),
    Unit('driver_head_miss', 'Driver head guard unit test'),
    Unit('team_move_sort', 'AI team-move sort guard unit test'),
    Unit('myteam_vehicle_guard', 'My Team vehicle base guard unit test'),
    Unit('myteam_vehicle_heal', 'My Team vehicle heal unit test'),
    Unit('myteam_vehicle_keep', 'My Team vehicle keep unit test'),
    Unit('pe_imports', 'Import table walk unit test (rewritten entries skipped, valid slots patched)', 'zig'),
    Unit('perf_logic', 'Profiler minute summary unit test'),
    Unit('pit_box', 'Pit box guard unit test'),
    Unit('pit_garage_state', 'Pit garage state guard unit test'),
    Unit('pit_slots', 'Pit slot guard unit test'),
    Unit('placed_record', 'placed record bound unit test'),
    Unit('guard_lines', 'Site guard log lines test',
         args=['../src/core/guards', 'guard_lines/expected.txt', 'guard_lines/added.txt', 'guard_lines/logged.txt'],
         inputs=['src/core/guards/**/*.cpp']),
    Unit('guard_registry', 'Core mixin-set registry order test', args=['../src/core'],
         inputs=['tools/core_link_order.txt', 'src/core/**/*.cpp']),
    Unit('guard_skips', 'Guard first-N log cap unit test'),
    Unit('guard_on_demand', 'On-demand guard arming unit test'),
    Unit('hashing', 'Shared hash helpers unit test'),
    Unit('steps', 'Boot step and slow addon init log line unit test'),
    Unit('report_queue', 'Registry report writer queue unit test'),
    Unit('protection_spans', 'Binding pass protection spans unit test'),
    Unit('game_mem_logic', 'Data binding write ledger unit test'),
    Unit('game_settings', 'Game setting override table unit test'),
    Unit('db_first_read', 'Database first-read probe unit test'),
    Unit('settings_logic', 'Addon settings model and requests file unit test'),
    Unit('mfd_rows', 'Race MFD addon rows unit test'),
    Unit('player_name', 'Player name sanitising unit test'),
    Unit('postfx', 'Post-process pass logic unit test'),
    Unit('scene_lighting_logic', 'Scene lighting ownership and filtering unit test'),
    Unit('race_control', 'Race control events unit test', 'zig'),
    Unit('live_udp', 'Live state UDP source, race HUD visibility and broadcast race control events unit test', 'zig'),
    Unit('tyre_damage', 'Tyre damage events unit test', 'zig'),
    Unit('speech', 'Speech events unit test', 'zig'),
    Unit('speech_control', 'Speech control unit test', 'zig'),
    Unit('radio', 'Radio module unit test', 'zig'),
    Unit('voice', 'Voice commands unit test', 'zig'),
    Unit('race_retirement', 'Race retirement driver guard unit test'),
    Unit('red_flag_recompute', 'Red flag recompute guard unit test'),
    Unit('replay_grid', 'Replay recorder grid guard unit test'),
    Unit('rnd_suppliers', 'R&D supplier budget unit test'),
    Unit('rules', 'Shader rules engine unit test', args=['../../packages/shaders/tests/rules_vectors.json']),
    Unit('save_heap', 'Save temp heap size unit test'),
    Unit('sequencer_records', 'Events sequencer record guard unit test'),
    Unit('session_enter', 'Session enter guard unit test'),
    Unit('session_job_probe', 'Session job list scan probe unit test'),
    Unit('part_pool', 'Model part pool log unit test'),
    Unit('pit_probe', 'Pit probe unit test'),
    Unit('field_census', 'Field census unit test'),
    Unit('humans_first', 'Humans first participant order unit test'),
    Unit('relocate', 'Capacity relocation plan unit test'),
    Unit('extension', 'Capacity extension table unit test'),
    Unit('vehicle_system', 'Capacity vehicle system plan unit test'),
    Unit('fn_site', 'Function-scoped capacity accessor unit test'),
    Unit('pit_lane', 'Pit lane capacity hooks unit test'),
    Unit('rip_scan', 'Capacity scanned accessor and vehicle table unit test',
         args=['../../re/db/relocations/vehicle_table.tsv'], inputs=['../re/db/relocations/vehicle_table.tsv']),
    Unit('session_loader', 'Load-stall report session loader section unit test'),
    Unit('unload_unstick', 'Unload unstick decision unit test'),
    Unit('boot_route', 'Load-stall report front end boot route section unit test'),
    Unit('setup_vm', 'Setup screen car guard unit test'),
    Unit('srv_clamp', 'Shader resource view clamp unit test'),
    Unit('srv_hook', 'Shader resource view addon callbacks unit test'),
    Unit('rtas_guard', 'Ray tracing build guard unit test'),
    Unit('d3d12_probe', 'D3D12 probe device sharing unit test'),
    Unit('arm_gate', 'D3D12 arm gate unit test'),
    Unit('asset_template', 'Asset group template archives unit test'),
    Unit('fs_snapshot', 'Asset manifest file system snapshot unit test'),
    Unit('font_upload', 'Overlay font atlas upload unit test'),
    Unit('texture_check', 'Overlay texture readback check unit test'),
    Unit('overlay_fonts', 'Overlay loaded fonts, glyph atlas and concave fill unit test',
         args=['../../apps/launcher/assets/fonts/DejaVuSans.ttf', 'fonts/swofty-test-cff.otf'],
         inputs=['../apps/launcher/assets/fonts/DejaVuSans.ttf', 'test/fonts/*.otf']),
    Unit('lang_scope', 'String scope unit test'),
    Unit('f1_world_logic', 'F1 World list append logic unit test'),
    Unit('tile_image', 'ui.tile image template and leaf choice unit test'),
    Unit('tile_records', 'ui.tile record logic unit test', args=['content/tiles/tiles.json'], inputs=['test/content/tiles/*.json']),
    Unit('my_team_economy', 'My Team economy reads and requests unit test'),
    Unit('career_rnd', 'Career R&D walks, requests and transitions plan unit test'),
    Unit('stall_order', 'Load-stall report running-threads order unit test'),
    Unit('standings_drop', 'Standings dropped scores unit test'),
    Unit('standings_read', 'Season standings read unit test'),
    Unit('standings_snapshot', 'Championship standings snapshot and SDK fake unit test'),
    Unit('teamhq_track', 'Team HQ track guard unit test'),
    Unit('teammate_pairs', 'Teammate pairs guard unit test'),
    Unit('theatre_list', 'Theatre list guard unit test'),
    Unit('thrustmaster_lcd', 'Thrustmaster LCD guard unit test'),
    Unit('resume_gate', 'Resume Career gate unit test'),
    Unit('resume_press', 'Resume list row press checks unit test'),
    Unit('tile_list_select', 'Tile list select guard unit test'),
    Unit('timing_live', 'Live to timing tower adapter test'),
    Unit('osd_editor', 'HUD editor preset layers, element keys, layer file and canvas geometry unit test'),
    Unit('toast', 'Lap toast message and state machine unit test'),
    Unit('track_acclim', 'Track acclimatisation guard decision unit test'),
    Unit('track_data_lookup', 'Track data lookup guard unit test (the game\'s GetTrack bytes)'),
    Unit('track_list_guard', 'Career calendar track list guard unit test'),
    Unit('track_record', 'Round track record guard unit test'),
    Unit('season_track', 'Season document missing track event unit test'),
    Unit('camera_target_key', 'Camera target key guard unit test'),
    Unit('track_select', 'Track select guard confirm decision unit test'),
    Unit('track_tabs', 'Track select Base / Addon tabs unit test'),
    Unit('build_proof', 'Per-build proof gates unit test'),
    Unit('mixin_gate', 'Core mixin set gate and commit lines unit test'),
    Unit('core_rank', 'Core mixin list rank order unit test'),
    Unit('picker_log_caps', 'Era picker log caps unit test'),
    Unit('tt_loaded', 'Time Trial loaded list board and team label unit test'),
    Unit('tt_blocked', 'Time Trial blocked without the integrity module unit test'),
    Unit('off_thread', 'Disk work off the game thread unit test'),
    Unit('tyre_curve', 'Tyre curve guard unit test'),
    Unit('tow_pass', 'Slipstream pass for large grids unit test'),
    Unit('anim_clip_time', 'Anim clip time guard unit test'),
    Unit('marshal_lights', 'Marshal lights guard unit test'),
    Unit('anim_packet_time', 'Anim packet time guard unit test'),
    Unit('phys_nonfinite', 'Physics non-finite log unit test'),
    Unit('race_end_probe', 'Race end probe unit test'),
    Unit('phys_list', 'Physics body list guard unit test'),
    Unit('car_contacts', 'Car contacts unit test'),
    Unit('physics_tuning', 'Physics tuning unit test'),
    Unit('tyre_models', 'Tyre model check unit test'),
    Unit('tyre_slots', 'Tyre slot guard unit test'),
    Unit('terminal_damage', 'Terminal damage records past the game\'s 27 unit test'),
    Unit('ui_registry_walk', 'UI registry walk unit test'),
    Unit('driver_portraits', 'Driver portrait names, view model paths and pixel rows unit test'),
    Unit('watchdog_grace', 'Boot watchdog grace unit test'),
    Unit('weather_chain', 'Weather setup chain order rules unit test'),
    Unit('events_dispatch', 'Events dispatcher unit test', 'zig'),
    Unit('session_lifecycle', 'Session lifecycle kind unit test', 'zig'),
    Unit('career_state', 'Career and flow-state tracking unit test', 'zig'),
    Unit('career_start', 'Career start gate unit test', 'zig'),
    Unit('career_content', 'Career content library unit test', 'zig'),
    Unit('era_logic', 'Era picker logic unit test', 'zig'),
    Unit('box_grid', 'Box grid rules unit test', 'zig'),
    Unit('vehicle_override', 'Vehicle override (team.vehicle_override) unit test'),
    Unit('calendar_track', 'Career calendar track guard unit test'),
    Unit('car_category', 'Car category boxes unit test', 'zig'),
    Unit('node_ref', 'ui::set_ref node handle link and release unit test', 'zig'),
    Unit('save_splice', 'Save splice unit test', 'zig'),
    Unit('career_saves', 'Career saves index unit test', 'zig'),
    Unit('online_career', 'Online career gate and shared career id unit test', 'zig'),
    Unit('plain_saves', 'Plain save store unit test', 'zig'),
    Unit('bag_scan', 'Bag scan and read stream unit test', 'zig'),
    Unit('entitlements', 'Entitlement check unit test', 'zig'),
    Unit('room_cover', 'Loading cover unit test', 'zig'),
    Unit('session_env', 'Loader session environment file unit test', 'zig'),
    Unit('testagent', 'Test agent logic unit test', 'zig'),
    Unit('storage_logic', 'Storage library path unit test', 'zig'),
    Unit('crash_dir', 'Crash report folder unit test', 'zig'),
    Unit('exit_logic', 'Crash report exit decision unit test', 'zig'),
    Unit('hw_settings', 'Hardware settings probe unit test', 'zig'),
    Unit('pacing_logic', 'Frame pacing logic unit test'),
    Unit('state_logic', 'State folder unit test', 'zig'),
    Unit('udp_ids', 'UDP id rewrite unit test', 'zig'),
    Unit('iat_scan', 'Protected exe pointer table scan unit test', 'zig'),
    Unit('udp_telemetry', 'UDP telemetry feed fill unit test', 'zig'),
    Unit('view_flow', 'View flow node unit test', 'zig'),
    Unit('stock_lens', 'Camera-scoped stock lens suppression request unit test'),
    Unit('pause_edge', 'Pause edge unit test', 'zig'),
    Unit('telemetry_feed', 'Telemetry feed unit test', 'zig'),
    Unit('save_diag', 'Save diagnostics log formatting unit test', 'zig'),
]

SDK = '-I../packages/sdk/include'
ENGINE = [f'src/core/registry/{x}.cpp' for x in ('store', 'table', 'validate', 'schema', 'engine')]
SAFETYHOOK = [Objects(['third_party/safetyhook/safetyhook.cpp'], ['-std=c++23', '-O2', '-Ithird_party/safetyhook']),
              Objects(['third_party/safetyhook/Zydis.c'], ['-O2', '-Ithird_party/safetyhook'])]
ZSTD = Objects(sorted(glob.glob('third_party/zstd/*/*.c', root_dir=os.path.dirname(os.path.dirname(os.path.abspath(__file__))))),
               ['-O2', '-DXXH_NAMESPACE=ZSTD_', '-DZSTD_LEGACY_SUPPORT=0', '-DZSTD_DISABLE_ASM', '-DDEBUGLEVEL=0',
                '-Ithird_party/zstd'])

REGISTRY_FLAGS = ['-Isrc', '-std=c++23', '-O2', '-Wall', '-Wextra', '-Wno-nullability-completeness',
                  '-Wno-cast-function-type-mismatch', SDK, '-DSWOFTY_FAKE_CORE_ENGINE=swofty_registry_engine']
REGISTRY_ENGINE = Objects(ENGINE, REGISTRY_FLAGS)
REGISTRY = [
    *[Program(test, [Objects([f'test/registry/{test}.cpp'] + extra, REGISTRY_FLAGS), REGISTRY_ENGINE])
      for test, extra in [('corpus_test', []), ('tolerant_edit_test', []), ('iterate_test', []), ('index_load_test', []),
                          ('declare_all_test', ['src/core/registry/older.cpp']), ('header_schemas_test', []), ('career_wait_test', []),
                          ('older_test', ['src/core/registry/older.cpp']), ('older_batch_test', ['src/core/registry/older.cpp']), ('career_scope_test', [])]],
    Program('store.windows.o', [Objects(['src/core/registry/store.cpp'], ['-Isrc', '-std=c++23', '-O2', '-Wall', '-Wextra', SDK], WINDOWS)], 'obj'),
    Program('pe_exports_test', [Objects(['test/registry/pe_exports_test.c'], ['-O2', '-Wall', '-Wextra', '-Isrc/loader'])]),
    Program('with_register.dll', [Objects(['test/registry/fixture_register.c'], ['-O2'], WINDOWS)], 'dll'),
    Program('without_register.dll', [Objects(['test/registry/fixture_plain.c'], ['-O2'], WINDOWS)], 'dll'),
]

CONTENT_FLAGS = ['-Isrc', '-std=c++23', '-O1', '-Wall', '-Wextra', '-Wno-nullability-completeness']
CONTENT_ENGINE = Objects(ENGINE, CONTENT_FLAGS + [SDK])
CONTENT_IDS = Objects(['src/core/apply/ids.cpp'], CONTENT_FLAGS + [SDK])
CONTENT_WINDOWS = ['-Isrc', '-std=c++23', '-O2', '-Wall', '-Wextra', SDK, '-Iinclude', '-Ithird_party/zstd']
CONTENT = [
    Program('lower_tool', [Objects(['test/content/lower_tool.cpp'], CONTENT_FLAGS + [SDK]), CONTENT_ENGINE]),
    Program('rows_tool', [Objects(['test/content/rows_tool.cpp', 'src/core/apply/scheduler.cpp'], CONTENT_FLAGS + [SDK]), CONTENT_IDS,
                          CONTENT_ENGINE]),
    Program('rows_test', [Objects(['test/content/rows_test.cpp', 'test/content/rows_test_packages.cpp',
                                   'test/content/rows_test_teams.cpp', 'test/content/rows_test_slots.cpp',
                                   'test/content/rows_test_career.cpp', 'test/content/rows_test_plan.cpp',
                                   'test/content/rows_test_career_rules.cpp', 'test/content/rows_test_composed.cpp',
                                   'src/core/apply/scheduler.cpp'],
                                  CONTENT_FLAGS + [SDK]),
                          CONTENT_IDS, CONTENT_ENGINE]),
    *[Program(test, [Objects([f'test/content/{test}.cpp'], CONTENT_FLAGS + [SDK]), CONTENT_IDS, CONTENT_ENGINE])
      for test in ('vehicle_tower_test', 'package_id_test', 'id_pool_test', 'wear_test', 'box_world_test', 'option_tags_test', 'kept_id_test')],
    Program('appliers.windows.o', [Objects(['src/core/apply/content/appliers.cpp'], CONTENT_WINDOWS, WINDOWS)], 'obj'),
    Program('logos.windows.o', [Objects(['src/core/apply/content/logos.cpp'], CONTENT_WINDOWS, WINDOWS)], 'obj'),
    Program('bc7_test', [Objects(['test/content/bc7_test.cpp'], CONTENT_FLAGS + ['-ffp-contract=off'])]),
    Program('gvdb_file_test', [Objects(['test/content/gvdb_file_test.cpp'], CONTENT_FLAGS)]),
    Program('logo_cache_test', [Objects(['test/content/logo_cache_test.cpp'], CONTENT_FLAGS)]),
    Program('logo_build_test', [Objects(['test/content/logo_build_test.cpp'], CONTENT_FLAGS + ['-ffp-contract=off', '-Ithird_party/zstd']), ZSTD]),
    Program('garage_test', [Objects(['test/content/garage_test.cpp'], CONTENT_FLAGS + ['-ffp-contract=off', '-Ithird_party/zstd']), ZSTD]),
    Program('box_ui_test', [Objects(['test/content/box_ui_test.cpp'], CONTENT_FLAGS + ['-ffp-contract=off', '-Ithird_party/zstd', SDK]), ZSTD]),
    Program('slices_test', [Objects(['test/content/slices_test.cpp'], CONTENT_FLAGS + [SDK])]),
    Program('logo_deliver_test', [Objects(['test/content/logo_deliver_test.cpp'],
                                          CONTENT_FLAGS + ['-ffp-contract=off', '-Ithird_party/zstd', SDK]), ZSTD]),
    Program('bc7_test.windows.o', [Objects(['test/content/bc7_test.cpp'], ['-Isrc', '-std=c++23', '-O2', '-Wall', '-Wextra',
                                                                          '-Wno-nullability-completeness', '-ffp-contract=off'], WINDOWS)], 'obj'),
]

SDK_HEADERS_FLAGS = ['-std=c++23', '-O1', '-Wall', '-Wextra', '-Werror', '-Wno-nullability-completeness',
                     '-Wno-missing-designated-field-initializers', SDK, '-Itest/sdk_stub']
SDK_C_FLAGS = ['-std=c11', '-Wall', '-Wextra', '-Werror', '-pedantic', SDK]
HOOK_FLAGS = ['-Isrc', '-std=c++23', '-O1', '-Wall', '-Wextra', '-Wno-nullability-completeness', SDK]


def hook_test(name):
    return Program(f'{name}_test', [Objects([f'test/hooks/{name}_test.cpp'], HOOK_FLAGS + ['-Ithird_party/safetyhook'])] + SAFETYHOOK)


CAREER_OPS_FLAGS = ['-Isrc', '-std=c++23', '-O1', '-Wall', '-Wextra', '-Werror', '-Wno-nullability-completeness']
SDK_OPS_FLAGS = ['-std=c++23', '-O1', '-Wall', '-Wextra', '-Werror', '-Wno-nullability-completeness',
                 '-Wno-missing-designated-field-initializers', SDK]
CAREER_OPS = [Program(t, [Objects([f'test/career_ops/{t}.cpp'], CAREER_OPS_FLAGS)])
              for t in ('lineup_plan_test', 'teams_plan_test', 'ops_logic_test', 'finalise_chunks_test', 'my_team_plan_test',
               'power_units_test')] + [
    Program(f'{t}{ext}', [Objects([f'test/career_ops/{t}.cpp'], SDK_OPS_FLAGS, target)])
    for t in ('sdk_ops_test', 'sdk_ops_v4_test', 'sdk_ops_v6_test', 'sdk_ops_v7_test', 'sdk_ops_v8_test')
    for ext, target in (('', LINUX), ('.exe', WINDOWS))]

SANITIZE = ['-fsanitize=address,undefined', '-fno-sanitize-recover=all']
SCHEMA_FLAGS = ['-Isrc', '-std=c++23', '-O2', '-Wall', '-Wextra', '-Werror', '-Wno-nullability-completeness', SDK]
SCHEMA_SAN_FLAGS = ['-Isrc', '-std=c++23', '-O1', '-g', '-Wall', '-Wextra'] + SANITIZE + [SDK]
SCHEMA = [
    Program('schema.obj', [Objects(['src/core/registry/schema.cpp'], SCHEMA_FLAGS, WINDOWS)], 'obj'),
    *[Program(t, [Objects([f'test/schema/{t}.cpp', 'src/core/registry/schema.cpp'], SCHEMA_FLAGS)])
      for t in ('schema_test', 'schema_agree')],
    Program('schema_test_san', [Objects(['test/schema/schema_test.cpp', 'src/core/registry/schema.cpp'], SCHEMA_SAN_FLAGS, HOST)],
            ldflags=SANITIZE, when='sanitizers'),
]

JSON_FLAGS = ['-std=c++23', '-O2', '-Wall', '-Wextra', '-Werror', '-Wno-nullability-completeness', SDK]
F1M_FLAGS = ['-std=c++23', '-O2', '-Wall', '-Wextra', '-Werror', '-Wno-nullability-completeness', SDK, '-Iinclude',
             '-Isrc/loader', '-If1m/common', '-If1m/core']
F1M_PORTABLE = [f'f1m/core/{f}.cpp' for f in ('abi', 'arm', 'bridge', 'capabilities', 'career', 'conflicts', 'core', 'crash', 'gui', 'guard', 'humans', 'live',
                                             'looks', 'looks_guard', 'log', 'net', 'queue', 'race', 'sites', 'state', 'status', 'ue', 'ws')]
F1M_CORE = Objects(F1M_PORTABLE, F1M_FLAGS)
F1M = [
    Program('f1m_gate_test', [Objects(['test/f1m/gate_test.cpp'], F1M_FLAGS)]),
    Program('f1m_track_guard_test', [Objects(['test/f1m/track_guard_test.cpp'], F1M_FLAGS)]),
    Program('f1m_string_guard_test', [Objects(['test/f1m/string_guard_test.cpp'], F1M_FLAGS)]),
    Program('f1m_reentry_test', [Objects(['test/f1m/reentry_test.cpp'], F1M_FLAGS)]),
    Program('f1m_track_fallback_test', [Objects(['test/f1m/track_fallback_test.cpp'], F1M_FLAGS)]),
    Program('f1m_heap_guard_test', [Objects(['test/f1m/heap_guard_test.cpp'], F1M_FLAGS)]),
    Program('f1m_core_test', [Objects(['test/f1m/core_test.cpp'], F1M_FLAGS), F1M_CORE]),
    Program('f1m_bridge_test', [Objects(['test/f1m/bridge_test.cpp'], F1M_FLAGS), F1M_CORE]),
    Program('f1m_live_test', [Objects(['test/f1m/live_test.cpp'], F1M_FLAGS), F1M_CORE]),
    Program('f1m_guard_test', [Objects(['test/f1m/guard_test.cpp'], F1M_FLAGS), F1M_CORE]),
    Program('f1m_follow_slice_test', [Objects(['test/f1m/follow_slice_test.cpp'], F1M_FLAGS)]),
    Program('f1m_looks_test', [Objects(['test/f1m/looks_test.cpp'], F1M_FLAGS), F1M_CORE]),
    Program('f1m_looks_guard_test', [Objects(['test/f1m/looks_guard_test.cpp'], F1M_FLAGS), F1M_CORE]),
    Program('f1m_crash_test', [Objects(['test/f1m/crash_test.cpp'], F1M_FLAGS), F1M_CORE]),
    Program('swofty_std.dll', [Objects(F1M_PORTABLE + ['f1m/core/win.cpp', 'f1m/core/crash_win.cpp'], F1M_FLAGS + ['-fms-extensions', '-isystem',
                                                                                        'third_party/safetyhook'], WINDOWS),
                               Objects(['third_party/safetyhook/safetyhook.cpp'], ['-std=c++23', '-O2', '-Ithird_party/safetyhook'],
                                       WINDOWS),
                               Objects(['third_party/safetyhook/Zydis.c'], ['-O2', '-Ithird_party/safetyhook'], WINDOWS)], 'dll',
            ldflags=['-lws2_32']),
]

JSON = [
    Program('json_test.obj', [Objects(['test/json/json_test.cpp'], JSON_FLAGS, WINDOWS)], 'obj'),
    Program('json_test', [Objects(['test/json/json_test.cpp'], JSON_FLAGS)]),
    Program('json_test_san', [Objects(['test/json/json_test.cpp'], ['-std=c++23', '-O1', '-g', '-Wall', '-Wextra'] + SANITIZE + [SDK], HOST)],
            ldflags=SANITIZE, when='sanitizers'),
]

TRACK_LISTS_FLAGS = ['-Isrc', '-std=c++23', '-O1', '-Wall', '-Wextra', '-Wno-nullability-completeness', SDK]
TRACK_LISTS = [Program(f'{t}_test', [Objects([f'test/tracks/{t}_test.cpp'], TRACK_LISTS_FLAGS)])
               for t in ('fits', 'list', 'per_package')] + [
    Program(f'{f}.windows.o', [Objects([f'src/core/apply/tracks/{f}.cpp'], TRACK_LISTS_FLAGS + ['-Iinclude'], WINDOWS)], 'obj')
    for f in ('list', 'per_package', 'data_session')]

APPLY_FLAGS = CONTENT_FLAGS + [SDK]
APPLY = [
    Program('apply_test', [Objects(['test/apply/apply_test.cpp', 'src/core/apply/scheduler.cpp'], APPLY_FLAGS), CONTENT_IDS,
                           CONTENT_ENGINE]),
    Program('files_test', [Objects(['test/apply/files_test.cpp'], APPLY_FLAGS)]),
    *[Program(f'{f}.windows.o', [Objects([f'src/core/apply/{f}.cpp'], APPLY_FLAGS, WINDOWS)], 'obj')
      for f in ('scheduler', 'ids', 'files')],
]

TRACKS = [
    Program('lower_test', [Objects(['test/tracks/lower_test.cpp'], APPLY_FLAGS), CONTENT_ENGINE, CONTENT_IDS]),
    Program('boot.windows.o', [Objects(['src/core/apply/tracks/boot.cpp'], ['-Isrc', '-std=c++23', '-O2', '-Wall', '-Wextra', SDK,
                                                                           '-Iinclude', '-Wno-nullability-completeness'], WINDOWS)], 'obj'),
]

SNAPSHOTS_FLAGS = ['-Isrc', '-std=c++23', '-O2', '-Wall', '-Wextra', '-Wno-nullability-completeness', SDK, '-Ithird_party/zstd']
SNAPSHOTS = [Program('snapshots_test', [
    Objects(['test/snapshots/snapshots_test.cpp', 'src/core/career/snapshots/snapshots.cpp',
             'src/core/career/snapshots/freeze.cpp', 'src/core/registry/store.cpp', 'src/core/registry/validate.cpp',
             'src/core/registry/schema.cpp'], SNAPSHOTS_FLAGS), ZSTD])]

CAR_LIVE = [Program(t, [Objects([f'test/hooks/{t}.cpp'], ['-Isrc', '-Iinclude', '-std=c++23', '-O1', '-Wall', '-Wextra', '-Werror',
                                                          '-Wno-nullability-completeness', SDK])])
            for t in ('car_live_test', 'car_profile_test', 'car_identity_test', 'ai_racecraft_test', 'setup_layout_registry_test')]

FAST_FAIL = [Program('fast_fail_test', [Objects(['test/fast_fail_test.cpp'], ['-Isrc', '-std=c++23', '-O2', '-Wall', '-Wextra',
                                                                              '-Wno-nullability-completeness'])])]

SCAN = [Program('scan_test', [Objects(['test/scan_test.cpp'], ['-Isrc', '-std=c++23', '-O2', '-Wall', '-Wextra',
                                                               '-Wno-nullability-completeness'])])]


def each(*programs):
    return ['lib/each.sh'] + [f'{{out}}/{p}' for p in programs]


WINE_CASES = re.search(r'^CASES=\((.*)\)$', open(os.path.join(os.path.dirname(__file__), 'run_wine_test.sh')).read(),
                       re.M).group(1).split()

SCRIPTS = [
    Script('wine_setup', 'Wine test: setup', ['bash', 'native/test/run_wine_test.sh', '--setup'], wine=True, group='wine'),
    *[Script(f'wine_{case}', f'Wine test: {case}', ['bash', 'native/test/run_wine_test.sh', '--case', case], wine=True,
             after=['wine_setup'], group='wine') for case in WINE_CASES],
    Script('registry', 'Registry core (shared corpus, Python reference, random stacks, read benchmark)',
           ['bash', 'native/test/run_registry_test.sh', '{out}'], programs=REGISTRY),
    Script('sdk_headers', 'Standard library 1.6 headers compile test', ['{out}/sdk_headers_test'], cwd='test', programs=[
        Program('sdk_headers_test.exe', [Objects(['test/sdk_headers_test.cpp'], SDK_HEADERS_FLAGS, WINDOWS)]),
        Program('sdk_headers_test', [Objects(['test/sdk_headers_test.cpp'], SDK_HEADERS_FLAGS)])]),
    Script('sdk_api_c', 'Standard library C API compile test', ['{out}/sdk_api_c_test'], cwd='test', programs=[
        Program('sdk_api_c_test.exe', [Objects(['test/sdk_api_c_test.c'], SDK_C_FLAGS, WINDOWS)]),
        Program('sdk_api_c_test', [Objects(['test/sdk_api_c_test.c'], SDK_C_FLAGS)])]),
    Script('schema', 'Schema check unit and agreement test', ['bash', 'native/test/run_schema_test.sh', '{out}'], programs=SCHEMA),
    Script('testagent_wine', 'Test agent Wine test', ['bash', 'native/test/run_testagent_test.sh'], wine=True),
    Script('content', 'Content registries (row engine, Classic Seasons lowering, variants, stat-id pools)',
           ['bash', 'native/test/run_content_test.sh', '{out}'], programs=CONTENT),
    Script('bind', 'Binding resolver Wine test', ['bash', 'native/test/run_bind_test.sh'], wine=True),
    Script('scene_lighting_context', 'Native scene lighting context reads',
           ['wine', '{out}/scene_lighting_context_test.exe'], wine=True, programs=[
               Program('scene_lighting_context_test.exe', [Objects(['test/scene_lighting_context_test.cpp'],
                                                                      ['-std=c++23', '-Isrc', '-I../packages/sdk/include'],
                                                                      WINDOWS)])]),
    Script('career_ops', 'Career operations planner and SDK calls host test', each(
        'lineup_plan_test', 'teams_plan_test', 'finalise_chunks_test', 'my_team_plan_test', 'power_units_test', 'sdk_ops_test', 'ops_logic_test', 'sdk_ops_v4_test', 'sdk_ops_v6_test',
        'sdk_ops_v7_test', 'sdk_ops_v8_test'), cwd='test', programs=CAREER_OPS),
    Script('json', 'swofty::json unit test', ['bash', 'native/test/run_json_test.sh', '{out}'], programs=JSON),
    Script('f1m', 'F1 Manager 2024 native (loader gate, core, capability table, bridge, sites.h)',
           ['bash', 'native/test/run_f1m_test.sh', '{out}'], programs=F1M),
    Script('build_gate', 'Loader build gate unit test', ['bash', 'native/test/run_build_gate_test.sh']),
    Script('apply', 'Live apply paths (scheduler, put-back, context, budgets, sizing, stat ids, reports)',
           ['bash', 'native/test/run_apply_test.sh', '{out}'], programs=APPLY),
    Script('tracks', "Track registries (seeds, record lowering, parity with the launcher's track activation)",
           ['bash', 'native/test/run_tracks_test.sh', '{out}'], programs=TRACKS),
    Script('save_sandbox', 'Save sandbox host and Wine test', ['bash', 'native/test/run_save_sandbox_test.sh'], wine=True),
    Script('runtime_assets', 'Runtime assets Wine test', ['bash', 'native/test/run_runtime_assets_test.sh'], wine=True),
    Script('track_lists', 'Box track lists (fit rules, calendar and More tracks, per-box entries, fuel plan, guard decision)',
           each('fits_test', 'list_test', 'per_package_test'), cwd='test', programs=TRACK_LISTS),
    Script('snapshots', 'Career snapshots (swofty_registry entry, freezes, budgets, migration, fixtures)',
           ['bash', 'native/test/run_snapshots_test.sh', '{out}'], programs=SNAPSHOTS),
    Script('net_trace', 'Socket trace Wine test', ['bash', 'native/test/run_net_trace_test.sh'], wine=True),
    Script('career_ui', 'Career UI Wine test', ['bash', 'native/test/run_career_ui_test.sh'], wine=True),
    Script('fast_fail', 'Fast-fail crash reports (fast-fail codes, reasons, exit statuses, byte patterns, cached prologue addresses, heap error storms)', ['{out}/fast_fail_test'],
           cwd='test', programs=FAST_FAIL),
    Script('log_fallback', 'Loader log fallback Wine test', ['bash', 'native/test/run_log_fallback_test.sh'], wine=True),
    Script('session_env_wine', 'Loader session environment Wine test', ['bash', 'native/test/run_session_env_test.sh'],
           wine=True),
    Script('lang_override', 'String override Wine test', ['bash', 'native/test/run_lang_override_test.sh'], wine=True),
    Script('toolkit', 'Overlay toolkit Wine test', ['bash', 'native/test/run_toolkit_test.sh'], wine=True),
    Script('hud', 'Overlay draw-list unit test', ['bash', 'native/test/run_hud_test.sh']),
    Script('directinput_observer', 'DirectInput observer Wine test', ['bash', 'native/test/run_directinput_observer_test.sh'],
           wine=True),
    Script('pit_hold', 'Extra pit-box hold, crew timing and replay host test', ['{out}/pit_hold_test'],
           cwd='test', programs=[Program('pit_hold_test', [Objects(['test/pit_hold_test.cpp'], HOOK_FLAGS)])]),
    Script('hud_slots', 'HUD slot reader and placement host test', ['bash', 'native/test/run_hud_slots_test.sh']),
    Script('hud_dial_template', 'HUD dial template host test', ['bash', 'templates/hud-dial/native/test/run_test.sh']),
    Script('f1m_guard_wine', 'F1 Manager 2024 track.guard Wine test (the exception handler on a guarded load)',
           ['bash', 'native/test/run_f1m_guard_wine_test.sh'], wine=True),
    Script('f1m_carrier_wine', 'F1 Manager 2024 loader stand-in for KeplerAPI.dll Wine test (forwarding, one loader when both proxies are there)',
           ['bash', 'native/test/run_f1m_carrier_wine_test.sh'], wine=True),
    Script('guard', 'Handler guard Wine test', ['bash', 'native/test/run_guard_test.sh'], wine=True),
    Script('pdh', 'GPU Engine counter calls Wine test (pinned pdh.dll, faults kept)', ['bash', 'native/test/run_pdh_test.sh'], wine=True),
    Script('mem_pages', 'Memory page checks Wine test', ['bash', 'native/test/run_mem_pages_test.sh'], wine=True),
    Script('phys_nonfinite_wine', "Physics non-finite log on the game's own code (each game image on disk; perf)",
           ['bash', 'native/test/run_phys_nonfinite_test.sh'], wine=True),
    Script('pe_imports_wine', 'Import table walk Wine test (rewritten entries skipped, valid slots patched)',
           ['bash', 'native/test/run_pe_imports_test.sh'], wine=True),
    Script('settings_get', 'Settings read memo Wine test', ['bash', 'native/test/run_settings_get_test.sh'], wine=True),
    Script('career_list', 'Career list Wine test', ['bash', 'native/test/run_career_list_test.sh'], wine=True),
    Script('hooks', 'Hook points, events and services host test', ['{out}/hooks_test'], cwd='test', programs=[hook_test('hooks')]),
    Script('game_points', 'Game hook points host test', ['{out}/game_points_test'], cwd='test', programs=[hook_test('game_points')]),
    Script('ui_hot', 'Hot UI points (lang.lookup, ui.vm.resolve) and view-model path host test', ['{out}/ui_hot_test'], cwd='test',
           programs=[hook_test('ui_hot')]),
    Script('ui_points', 'UI game points (era, home, screen built, route open, track select) and MFD page rules host test', ['{out}/ui_points_test'], cwd='test',
           programs=[hook_test('ui_points')]),
    Script('session_points', 'Session control, AI controller and spectator points host test', ['{out}/session_points_test'],
           cwd='test', programs=[hook_test('session_points')]),
    Script('session_flags', 'Red flag, garage and session clock operations host test', ['{out}/session_flags_test'],
           cwd='test', programs=[hook_test('session_flags')]),
    Script('hooked_accessor', 'Hooked capacity accessor re-encoding and span checks host test', ['{out}/hooked_accessor_test'],
           cwd='test', programs=[hook_test('hooked_accessor')]),
    Script('extension_stub', 'Capacity extension table stubs host test', ['{out}/extension_stub_test'],
           cwd='test', programs=[hook_test('extension_stub')]),
    Script('car_live', 'Live car operations host test', each('car_live_test', 'car_profile_test', 'car_identity_test', 'ai_racecraft_test', 'setup_layout_registry_test'), cwd='test',
           programs=CAR_LIVE),
    Script('w5_review', 'Hook points review test', ['{out}/w5_review_test'], cwd='test',
           programs=[Program('w5_review_test', [Objects(['test/hooks/w5_review_test.cpp'], HOOK_FLAGS)])]),
    Script('live', 'Live state memory reads, derivations and telemetry fill', ['bash', 'native/test/run_live_test.sh']),
    Script('tyre_images', 'Live tyre image catalogues, mod routes and archive worker',
           ['bash', 'native/test/run_tyre_images_test.sh'], wine=True),
    Script('game_assets', 'Game assets library (archive index, overlay archives, texture decode, UI catalogues, real game files)',
           ['{out}/game_assets_test'], cwd='test',
           programs=[Program('game_assets_test', [Objects(['test/game_assets_test.cpp'], CONTENT_FLAGS + [SDK, '-Ithird_party/zstd']),
                                                  ZSTD])]),
    Script('core_sites_exported', 'Core site names exported (host-only)', ['bash', 'native/test/run_core_sites_exported_test.sh']),
    Script('garage_placement', 'Garage placement and crew poses', ['bash', 'native/test/run_garage_placement_test.sh']),
    Script('garage_crew_sites', 'Garage crew guard sites export test', ['bash', 'native/test/run_garage_crew_sites_test.sh']),
    Script('scan', 'Pattern scan and scan cache unit test', ['bash', 'native/test/run_scan_test.sh', '{out}'], programs=SCAN),
    Script('pin', 'CPU pin plan (CI, taskset, affinity, job count)', ['bash', 'native/test/pin_test.sh']),
    Script('wineserver', 'Wine test wineserver lookup (beside wine, lib folders, versions)',
           ['bash', 'native/test/wineserver_test.sh']),
    Script('game_run', 'Wine test game runs (wineserver settle, cmd /c exit code, one retry for a Wine start failure)',
           ['bash', 'native/test/game_run_test.sh']),
    Script('std_templates', 'Standard library templates', ['python3', 'tools/std/templates.py']),
    Script('loading_report', 'Loading report on synthetic loader.log runs', ['python3', '-I', 'native/test/loading_report_test.py']),
    Script('setup_row_scene', "Setup row text against the game's car setup scene (F1_25_DIR)",
           ['python3', '-I', 'native/test/setup_row_scene_test.py']),
    Script('sigverify', 'Core signatures on the KB build and Steam 1.0.145 (skipped without both executables)',
           ['python3', '-I', 'native/test/sigverify_test.py']),
    Script('init_check', 'Static initializer check: run order, inline variables and hook guard arming',
           ['python3', '-I', 'native/test/init_check_test.py']),
    Script('ninja_deps', 'Ninja deps log check (damage from two writers, removal, incremental again)',
           ['python3', '-I', 'native/test/ninja_deps_test.py']),
    Script('patch_sites', 'Every line that writes game code is in tools/patch_sites.txt',
           ['python3', '-I', 'native/tools/patch_sites.py', '--check']),
    Script('patch_sites_tool', 'Patch site list and patches.json on a fixture tree and a synthetic exe',
           ['python3', '-I', 'native/test/patch_sites_test.py']),
]

