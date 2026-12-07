#pragma once

#include "endweave/protocol/transform.h"

#include <bedrock/protocol/text.h>

namespace bp = bedrock::protocol;

namespace endweave {
template <>
struct Transformer<bp::TextPacket_<2225>::MessageAndParams, bp::TextPacket_<2259>::MessageAndParams> {
    static void transform(Context<bp::TextPacket_<2259>::MessageAndParams> &ctx,
                          bp::TextPacket_<2225>::MessageAndParams &&from);
};
} // namespace endweave
