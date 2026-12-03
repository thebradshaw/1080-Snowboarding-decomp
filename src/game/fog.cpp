// Fog setting.
//
// The N64 fades far-away scenery into a fog color, which hides where the
// course stops being drawn. On (the default) keeps the game's fog. Off draws
// every surface in its own color at any distance. Works best with the Maximum
// draw distance, so there is no edge for the fog to hide. RT64 does the work
// (patches/runtime/rt64-camera-cuts.patch, rt64_rsp.cpp): with fog off, every
// fogged vertex gets a fog amount of 0.
//
// In thick fog the game also stops drawing the sky box and clears the screen
// to the fog color (BGBox_display, bootup.uso 0xD94, hooked in recomp/us.toml).
// With fog off the sky box is always drawn, so the sky doesn't turn into a
// flat fog-colored wall.

#include <atomic>
#include <cstdint>
#include <variant>

#include "game_config.h"
#include "recomp.h"
#include "recompui/config.h"

extern "C" void rt64_set_fog_enabled(bool enabled);

namespace {
enum class Fog : uint32_t {
    Off = 0,
    On = 1,
};

constexpr const char* option_id = "fog";
std::atomic<bool> fog_enabled{ true };
}

// Called just before BGBox_display compares the scene fog's alpha ($f6) with
// its limit. A negative alpha takes the "draw the sky box" path.
extern "C" void game_fog_sky_box(recomp_context* ctx) {
    if (!fog_enabled.load(std::memory_order_relaxed)) {
        ctx->f6.d = -1.0;
    }
}

namespace game {
void add_fog_option(recomp::config::Config& graphics) {
    graphics.add_enum_option(
        option_id,
        "Fog",
        "Fades far-away scenery into mist and haze. "
        "<recomp-color primary>On</recomp-color> (the default) keeps the game's fog. "
        "<recomp-color primary>Off</recomp-color> removes it everywhere, so the whole course is clear. "
        "Use the Maximum draw distance with Off, or the far edge of the course shows.",
        {
            { Fog::Off, "Off", "Off" },
            { Fog::On, "On", "On" },
        },
        Fog::On);
}

void update_fog() {
    auto& config = recompui::config::get_graphics_config();
    bool enabled = true;
    if (config.has_option(option_id)) {
        enabled = std::get<uint32_t>(config.get_option_value(option_id)) != static_cast<uint32_t>(Fog::Off);
    }
    fog_enabled.store(enabled, std::memory_order_relaxed);
    rt64_set_fog_enabled(enabled);
}
}
