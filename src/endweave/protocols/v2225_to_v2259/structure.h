#pragma once

#include "endweave/protocol/transform.h"

#include <bedrock/protocol/structure.h>

namespace bp = bedrock::protocol;

namespace endweave {
template <>
struct Transformer<bp::StructureBlockUpdatePacket_<2225>, bp::StructureBlockUpdatePacket_<2259>> {
    static void transform(Context<bp::StructureBlockUpdatePacket_<2259>> &ctx,
                          bp::StructureBlockUpdatePacket_<2225> &&from);
};
} // namespace endweave
