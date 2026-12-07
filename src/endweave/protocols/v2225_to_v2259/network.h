#pragma once

#include "endweave/protocol/transform.h"

#include <bedrock/protocol/network.h>

namespace bp = bedrock::protocol;

namespace endweave {
template <>
struct Transformer<bp::NetworkSettingsPacket_<2225>, bp::NetworkSettingsPacket_<2259>> {
    static void transform(Context<bp::NetworkSettingsPacket_<2259>> &ctx, bp::NetworkSettingsPacket_<2225> &&from);
};
} // namespace endweave
