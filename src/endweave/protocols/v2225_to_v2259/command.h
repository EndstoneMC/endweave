#pragma once

#include "endweave/protocol/transform.h"

#include <bedrock/protocol/command.h>

namespace bp = bedrock::protocol;

namespace endweave {
template <>
struct Transformer<bp::CommandBlockUpdatePacket_<2225>, bp::CommandBlockUpdatePacket_<2259>> {
    static void transform(Context<bp::CommandBlockUpdatePacket_<2259>> &ctx,
                          bp::CommandBlockUpdatePacket_<2225> &&from);
};

template <>
struct Transformer<bp::CommandOutputMessage_<2225>, bp::CommandOutputMessage_<2259>> {
    static void transform(Context<bp::CommandOutputMessage_<2259>> &ctx, bp::CommandOutputMessage_<2225> &&from);
};
} // namespace endweave
