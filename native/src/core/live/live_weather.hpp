#pragma once

#include "core/live/live_car_logic.hpp"
#include "core/runtime/build_proof.hpp"

#include <swofty_api.h>
#include <cmath>

namespace swofty_core::live {

namespace bp = runtime::build_proof;
inline constexpr bp::Proof RAINFALL{"the TrackInformationSystem +0xd28 / TimeOfDayOwner +0x318 rainfall layout",
                                    bp::bit(bp::Build::steam_1_0_145)};

template <class Read> SwoftyLiveWeather sample_weather(uintptr_t slot, bool rainfall_proven, Read read)
{
    SwoftyLiveWeather weather{};
    uintptr_t surface = 0;
    if (!slot || !read(slot, surface) || !surface)
        return weather;
    float value = 0;
    if (read(surface + live_car::SURFACE_STATE_WETNESS, value) && std::isfinite(value) && value >= 0 && value <= 1) {
        weather.track_wetness = value;
        weather.have |= SWOFTY_LIVE_WEATHER_HAVE_TRACK_WETNESS;
    }
    // The track information state's TimeOfDayOwner supplies the renderer's weather/rainfall/intensity value.
    uintptr_t owner = 0;
    if (rainfall_proven && read(surface + 0xd28, owner) && owner && read(owner + 0x318, value) && std::isfinite(value) &&
        value >= 0) {
        weather.rainfall = value;
        weather.have |= SWOFTY_LIVE_WEATHER_HAVE_RAINFALL;
    }
    return weather;
}

}
