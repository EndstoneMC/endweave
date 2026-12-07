#pragma once

#include "endweave/protocol/transform.h"

#include <bedrock/protocol/pack.h>

namespace bp = bedrock::protocol;

namespace endweave {
template <>
struct Transformer<bp::ResourcePackStackPacket_<2225>, bp::ResourcePackStackPacket_<2259>> {
    static void transform(Context<bp::ResourcePackStackPacket_<2259>> &ctx, bp::ResourcePackStackPacket_<2225> &&from);
};
} // namespace endweave
