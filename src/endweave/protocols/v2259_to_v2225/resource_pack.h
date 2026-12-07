#pragma once

#include "endweave/protocol/transform.h"

#include <bedrock/protocol/pack.h>

namespace bp = bedrock::protocol;

namespace endweave {
template <>
struct Transformer<bp::ResourcePackStackPacket_<2259>, bp::ResourcePackStackPacket_<2225>> {
    static void transform(Context<bp::ResourcePackStackPacket_<2225>> &ctx, bp::ResourcePackStackPacket_<2259> &&from);
};
} // namespace endweave
