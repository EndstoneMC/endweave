#pragma once

#include "endweave/protocol/transform.h"

#include <bedrock/protocol/movement.h>

namespace bp = bedrock::protocol;

namespace endweave {
template <>
struct Transformer<bp::ActorDataFlagComponent_<2225>, bp::ActorDataFlagComponent_<2259>> {
    static void transform(Context<bp::ActorDataFlagComponent_<2259>> &ctx, bp::ActorDataFlagComponent_<2225> &&from);
};
} // namespace endweave
