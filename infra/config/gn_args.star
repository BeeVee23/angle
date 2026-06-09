# Copyright 2026 The Chromium Authors
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.

"""ANGLE GN arg definitions."""

load("@chromium-luci//gn_args.star", "gn_args")

gn_args.config(
    name = "android",
    args = {
        "target_os": "android",
    },
)

gn_args.config(
    name = "android_clang",
    configs = [
        "android",
        "clang",
        "siso",
    ],
)

gn_args.config(
    name = "android_static_analysis",
    args = {
        "android_static_analysis": "on",
    },
)

gn_args.config(
    name = "angle_ir",
    args = {
        "angle_ir": True,
        "enable_rust_clippy": True,
    },
)

gn_args.config(
    name = "arm",
    args = {
        "target_cpu": "arm",
    },
)

gn_args.config(
    name = "arm64",
    args = {
        "target_cpu": "arm64",
    },
)

gn_args.config(
    name = "asan",
    args = {
        "is_asan": True,
    },
)

gn_args.config(
    name = "capture",
    args = {
        "angle_with_capture_by_default": True,
    },
)

gn_args.config(
    name = "clang",
    args = {
        "is_clang": True,
    },
)

gn_args.config(
    name = "component",
    args = {
        "is_component_build": True,
    },
)

gn_args.config(
    name = "dcheck_off",
    args = {
        "dcheck_always_on": False,
    },
)

gn_args.config(
    name = "debug",
    args = {
        "is_debug": True,
    },
)

gn_args.config(
    name = "linux",
    args = {
        "target_os": "linux",
    },
)

gn_args.config(
    name = "linux_clang",
    configs = [
        "clang",
        "linux",
        "siso",
    ],
)

gn_args.config(
    name = "lsan",
    args = {
        "is_lsan": True,
    },
)

gn_args.config(
    name = "mac",
    args = {
        "target_os": "mac",
    },
)

gn_args.config(
    name = "mac_clang",
    configs = [
        "clang",
        "mac",
        "siso",
    ],
)

gn_args.config(
    name = "minimal_symbols",
    args = {
        "symbol_level": 1,
    },
)

gn_args.config(
    name = "opencl",
    args = {
        "angle_enable_cl": True,
    },
)

gn_args.config(
    name = "release",
    args = {
        "is_debug": False,
    },
    configs = [
        "minimal_symbols",
    ],
)

gn_args.config(
    name = "release_with_dchecks",
    args = {
        "dcheck_always_on": True,
    },
    configs = [
        "release",
    ],
)

gn_args.config(
    name = "siso",
    args = {
        "use_reclient": False,
        "use_remoteexec": True,
        "use_siso": True,
    },
)

# Smoke traces is a small list that covers decent GL functionality
_SMOKE_TRACES = [
    # antutu_refinery:benchmark
    "antutu_refinery",
    # asphalt_9_2024:custom
    "asphalt_9_2024",
    # aztec_ruins_high:benchmark
    "aztec_ruins_high",
    # balatro:custom
    "balatro",
    # basemark_gpu:benchmark
    "basemark_gpu",
    # batman_telltale:custom
    "batman_telltale",
    # dead_cells:custom
    "dead_cells",
    # diablo_immortal:custom
    "diablo_immortal",
    # dota_underlords:custom
    "dota_underlords",
    # genshin_impact:unity
    "genshin_impact",
    # grand_mountain_adventure:custom
    "grand_mountain_adventure",
    # honkai_star_rail:unity
    "honkai_star_rail",
    # manhattan_31:benchmark
    "manhattan_31",
    # minecraft_bedrock:custom
    "minecraft_bedrock",
    # ni_no_kuni:unreal
    "ni_no_kuni",
    # slingshot_test1:benchmark
    "slingshot_test1",
    # sonic_the_hedgehog:gles1
    "sonic_the_hedgehog",
    # tessellation:benchmark
    "tessellation",
    # tower_of_fantasy:unreal
    "tower_of_fantasy",
    # warcraft_rumble:unity
    "warcraft_rumble",
]

# Expand the smoke trace list to include more, but not all traces
# See http://anglebug.com/521900247 for more info
_REPRESENTATIVE_TRACES = _SMOKE_TRACES + [
    "ace_racer",
    "black_clover_m",
    "black_desert_mobile",
    "block_blast",
    "callbreak",
    "candy_crush_soda_saga",
    "car_chase",
    "clash_royale",
    "dc_dark_legion",
    "dead_by_daylight",
    "disney_mirrorverse",
    "driver_overhead_2",
    "honkai_impact_3rd",
    "identity_v",
    "injustice_2",
    "limbo",
    "lineage_2m",
    "monster_hunter_stories",
    "need_for_speed_no_limits",
    "odin_valhalla_rising",
    "passmark_simple_multiview",
    "pubg_mobile_battle_royale",
    "race_master_3d",
    "return_to_monkey_island",
    "shovel_knight_pocket_dungeon",
    "slay_the_spire",
    "solar_smash",
    "subway_surfers",
    "temple_run_2",
    "the_sims_mobile",
    "tmnt_shredders_revenge",
    "top_war",
    "trex_200",
    "umamusume_pretty_derby",
    "wuthering_waves",
]

gn_args.config(
    name = "smoke_traces",
    args = {
        "angle_restricted_traces": _SMOKE_TRACES,
    },
)

gn_args.config(
    name = "representative_traces",
    args = {
        "angle_restricted_traces": _REPRESENTATIVE_TRACES,
    },
)

gn_args.config(
    name = "tsan",
    args = {
        "is_tsan": True,
    },
)

gn_args.config(
    name = "ubsan",
    args = {
        "is_ubsan": True,
    },
)

gn_args.config(
    name = "win",
    args = {
        "target_os": "win",
    },
)

gn_args.config(
    name = "win_clang",
    configs = [
        "clang",
        "siso",
        "win",
    ],
)

gn_args.config(
    name = "x64",
    args = {
        "target_cpu": "x64",
    },
)

gn_args.config(
    name = "x86",
    args = {
        "target_cpu": "x86",
    },
)

gn_args.config(
    name = "android_arm64_builder_rel",
    configs = [
        "android_clang",
        "android_static_analysis",
        "arm64",
        "capture",
        "component",
        "opencl",
        "release_with_dchecks",
    ],
)

# For CQ, only run a subset of traces
gn_args.config(
    name = "android_cq_arm64_builder_rel",
    configs = [
        "android_arm64_builder_rel",
        "representative_traces",
    ],
)
