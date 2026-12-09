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
//
// Each course also has its own Fog option (On by default), so fog can be kept
// on some courses and removed on others. Fog is drawn only when both the main
// Fog option and the current course's option are On. The current course is
// GameFlow.course (bootup .bss + 0xF8 + 0x64), the course id the game loads
// for every race, contest event and demo.

#include <atomic>
#include <string>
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

// The game's course ids (WorldRegistry_create's order), in the order the
// options are listed.
struct Course {
    int32_t id;
    const char* option_id;
    const char* name;
};

constexpr Course courses[] = {
    { 2, "fog_crystal_lake", "Crystal Lake" },
    { 3, "fog_crystal_peak", "Crystal Peak" },
    { 4, "fog_golden_forest", "Golden Forest" },
    { 5, "fog_mountain_village", "Mountain Village" },
    { 6, "fog_dragon_cave", "Dragon Cave" },
    { 7, "fog_deadly_fall", "Deadly Fall" },
    { 1, "fog_half_pipe", "Half Pipe" },
    { 0, "fog_air_make", "Air Make" },
    { 8, "fog_training", "Training" },
};
constexpr size_t course_count = sizeof(courses) / sizeof(courses[0]);
constexpr int32_t max_course_id = 8;

// GameFlow.course: bootup .bss (section 4) + 0xF8 (GameFlow) + 0x64.
constexpr uint32_t bootup_bss_section = 4;
constexpr uint32_t game_flow_course_offset = 0xF8 + 0x64;

std::atomic<bool> fog_on{ true };                    // the main Fog option
std::atomic<uint32_t> course_fog_mask{ 0x1FF };       // bit per course id: that course's option is On
std::atomic<int32_t> current_course{ -1 };            // -1 until the game picks a course
std::atomic<bool> fog_enabled{ true };                // what is drawn now

bool fog_enabled_for(int32_t course) {
    if (!fog_on.load(std::memory_order_relaxed)) {
        return false;
    }
    if (course < 0 || course > max_course_id) {
        return true;
    }
    return (course_fog_mask.load(std::memory_order_relaxed) >> course) & 1;
}

void apply() {
    bool enabled = fog_enabled_for(current_course.load(std::memory_order_relaxed));
    fog_enabled.store(enabled, std::memory_order_relaxed);
    rt64_set_fog_enabled(enabled);
}

uint32_t option_value(recomp::config::Config& config, const char* id) {
    if (!config.has_option(id)) {
        return static_cast<uint32_t>(Fog::On);
    }
    return std::get<uint32_t>(config.get_option_value(id));
}
}

// Called just before BGBox_display compares the scene fog's alpha ($f6) with
// its limit. A negative alpha takes the "draw the sky box" path. The sky box
// is drawn every frame of a race, so this is also where the current course is
// read, before the frame's draws reach the renderer.
extern "C" void game_fog_sky_box(uint8_t* rdram, recomp_context* ctx) {
    int32_t course = MEM_W(0, static_cast<int32_t>(section_addresses[bootup_bss_section] + game_flow_course_offset));
    if (course != current_course.load(std::memory_order_relaxed)) {
        current_course.store(course, std::memory_order_relaxed);
        apply();
    }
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

    for (const Course& course : courses) {
        graphics.add_enum_option(
            course.option_id,
            std::string("Fog: ") + course.name,
            std::string("Fog on ") + course.name + ". "
            "<recomp-color primary>On</recomp-color> (the default) keeps the game's fog on this course. "
            "<recomp-color primary>Off</recomp-color> removes it on this course only. "
            "The main Fog option set to Off removes fog on every course.",
            {
                { Fog::Off, "Off", "Off" },
                { Fog::On, "On", "On" },
            },
            Fog::On);
    }
}

void update_fog() {
    auto& config = recompui::config::get_graphics_config();
    fog_on.store(option_value(config, option_id) != static_cast<uint32_t>(Fog::Off), std::memory_order_relaxed);
    uint32_t mask = 0x1FF;
    for (const Course& course : courses) {
        if (option_value(config, course.option_id) == static_cast<uint32_t>(Fog::Off)) {
            mask &= ~(1u << course.id);
        }
    }
    course_fog_mask.store(mask, std::memory_order_relaxed);
    apply();
}

// The per-course option ids, in the order they are listed (launcher.cpp).
size_t fog_course_option_count() {
    return course_count;
}

const char* fog_course_option_id(size_t index) {
    return index < course_count ? courses[index].option_id : nullptr;
}
}
