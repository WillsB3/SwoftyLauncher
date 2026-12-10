#pragma once

#include "core/runtime/runtime.hpp"

#include <swofty/mixin.hpp>

namespace live_car {

inline constexpr uintptr_t RVA_WEATHER_SURFACE_STATE = 0x6ce91d8;

inline const runtime::Sig S_WEATHER{"g_Game_WeatherSurfaceState",
                                    "48 8B 05 ?? ?? ?? ?? 48 85 C0 74 35 80 B8 8B 0A 3F 00 00",
                                    RVA_WEATHER_SURFACE_STATE,
                                    runtime::Sig::riprel,
                                    0,
                                    3,
                                    7};

inline uintptr_t resolve_weather_surface()
{
    return runtime::same_build() ? swofty::api->module_base() + RVA_WEATHER_SURFACE_STATE
                                 : runtime::find(S_WEATHER, "weather surface", "live");
}

}
