#pragma once

#include <algorithm>
#include <array>
#include <bedrock/protocol/packets_fwd.hpp>
#include <bedrock/protocol/sound.h>
#include <string_view>

namespace bp = bedrock::protocol;

namespace endweave {

/** 2259 plays a thrown item's sounds as the projectile's own. Before it the player made the throw, and
 * a client has no such sounds for the projectile and plays nothing. */
template <int From, int To>
struct ProjectileSoundRewriter {
    static void rewrite(bp::LevelSoundEventPacket_<From> &packet)
    {
        if constexpr (From >= 2259 && To < 2259) {
            const std::string_view actor = packet.actor_identifier;
            if (!std::ranges::binary_search(kThrown, actor)) {
                return;
            }
            if (packet.sound_event == "throw") {
                packet.actor_identifier = "minecraft:player";
            }
            else if (packet.sound_event == "land") {
                packet.sound_event = actor == "minecraft:ice_ball" ? "ice_ball.break" : "glass";
            }
        }
    }

private:
    /** The actors 2259's `sounds.json` gives a throw that 2225's does not, sorted. */
    static constexpr std::array<std::string_view, 11> kThrown = {{
        "minecraft:egg",
        "minecraft:ender_pearl",
        "minecraft:eye_of_ender_signal",
        "minecraft:fishing_hook",
        "minecraft:ice_ball",
        "minecraft:ice_bomb",
        "minecraft:lingering_potion",
        "minecraft:snowball",
        "minecraft:splash_potion",
        "minecraft:wind_charge_projectile",
        "minecraft:xp_bottle",
    }};
    static_assert(std::ranges::is_sorted(kThrown));
};

} // namespace endweave
