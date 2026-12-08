#pragma once

#include "block_connections.h"
#include "endweave/protocol/block_connection.h"
#include "mappings.h"

#include <algorithm>
#include <array>
#include <bedrock/protocol/common.h>
#include <bedrock/protocol/nbt.hpp>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace endweave {

/** locked on a repeater: whether a powered repeater or comparator on either side of it outputs into it. */
class RepeaterConnectionHandler {
public:
    template <class Add>
    static void init(Add &&add)
    {
        for (const auto id : getBlocks().getBlockStates()) {
            add(id);
        }
    }

    template <class UserBlockData>
    static std::uint32_t connect(const bp::BlockPos &pos, std::uint32_t id, UserBlockData &&blocks)
    {
        const auto ways = getBlocks().find(id);
        const auto *self = findDiode(id);
        if (ways.empty() || self == nullptr) {
            return id;
        }
        // BDS RepeaterBlock::isLocked: DiodeBlock::getAlternateSignal, read off the two sides.
        const auto locks = [&](std::size_t side) {
            const auto neighbor = blocks(offsetPos(pos, OFFSETS[side]));
            const auto *diode = neighbor ? findDiode(*neighbor) : nullptr;
            return diode != nullptr &&
                   (diode->name == "minecraft:powered_repeater" || diode->name == "minecraft:powered_comparator") &&
                   static_cast<std::size_t>(diode->direction) == side;
        };
        const auto facing = static_cast<std::size_t>(self->direction);
        return ways[locks((facing + 1) % OFFSETS.size()) || locks((facing + 3) % OFFSETS.size()) ? 1 : 0];
    }

private:
    // BDS Direction::Type.
    enum class Direction : std::uint8_t {
        South,
        West,
        North,
        East,
    };

    static constexpr std::array<bp::BlockPos, 4> OFFSETS = {{{0, 0, 1}, {-1, 0, 0}, {0, 0, -1}, {1, 0, 0}}};
    static constexpr std::array<std::string_view, 3> DIODES = {
        "minecraft:unpowered_repeater", "minecraft:powered_repeater", "minecraft:powered_comparator"};

    struct Diode {
        std::string_view name;
        // Its minecraft:cardinal_direction, the side its input is on.
        Direction direction;
    };

    static Direction getDirection(const bp::CompoundTag &states)
    {
        constexpr std::array<std::string_view, 4> names = {"south", "west", "north", "east"};
        const auto it = states.find("minecraft:cardinal_direction");
        const auto *name = it != states.end() ? it->second.get_if<bp::StringTag>() : nullptr;
        const auto direction = std::ranges::find(names, name != nullptr ? name->value() : "");
        return direction != names.end() ? static_cast<Direction>(direction - names.begin()) : Direction::North;
    }

    // Every state of the repeaters and the powered comparator, by id.
    static const std::vector<std::pair<std::uint32_t, Diode>> &getDiodes()
    {
        static const auto diodes = [] {
            std::vector<std::pair<std::uint32_t, Diode>> result;
            for (const auto &profile : BlockConnections<2225, 2259>::profiles) {
                if (std::ranges::find(DIODES, profile.name) == DIODES.end()) {
                    continue;
                }
                forEachState(parseSnbt<bp::CompoundTag>(profile.states), [&](const bp::CompoundTag &states) {
                    result.emplace_back(computeRawSerializationIdHashForNetwork(profile.name, states),
                                        Diode{profile.name, getDirection(states)});
                });
            }
            std::ranges::sort(result, {}, &std::pair<std::uint32_t, Diode>::first);
            return result;
        }();
        return diodes;
    }

    static const Diode *findDiode(std::uint32_t id)
    {
        const auto &diodes = getDiodes();
        const auto it = std::ranges::lower_bound(diodes, id, {}, &std::pair<std::uint32_t, Diode>::first);
        return it != diodes.end() && it->first == id ? &it->second : nullptr;
    }

    static const ConnectedBlockStates &getBlocks()
    {
        static const ConnectedBlockStates blocks{Mappings<2225, 2259>::block_states,
                                                 [](const BlockStateUpdate &update) {
                                                     return update.name == "minecraft:unpowered_repeater" ||
                                                            update.name == "minecraft:powered_repeater";
                                                 },
                                                 {"locked"},
                                                 {bp::ByteTag{0}, bp::ByteTag{1}}};
        return blocks;
    }
};

/** The handlers of the 26.70 states BDS works out from neighbouring blocks.
 * @see ViaVersion ConnectionData#init. */
template <>
struct ConnectionHandlers<2225, 2259> {
    // TODO: scaffolding's bottom, which BDS sets where the block below is not scaffolding and fails
    // canProvideSupport(Up, BlockSupportType::Edge). BlockData has only full support, which differs from
    // Edge for cauldrons and composters, so this waits for an edge support bit from bedrock-dumper.
    using type = std::tuple<RepeaterConnectionHandler>;
};

} // namespace endweave
