#pragma once

#include "endweave/protocol/transform.h"

#include <bedrock/protocol/presence.h>

namespace bp = bedrock::protocol;

namespace endweave {
template <>
struct Transformer<bp::ServerConfigurationJoinInfo_<2225>, bp::ServerConfigurationJoinInfo_<2259>> {
    static void transform(Context<bp::ServerConfigurationJoinInfo_<2259>> &ctx,
                          bp::ServerConfigurationJoinInfo_<2225> &&from);
};

template <>
struct Transformer<bp::TransferPacket_<2225>, bp::TransferPacket_<2259>> {
    static void transform(Context<bp::TransferPacket_<2259>> &ctx, bp::TransferPacket_<2225> &&from);
};
} // namespace endweave
