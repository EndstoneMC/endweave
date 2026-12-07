#pragma once

#include "endweave/protocol/transform.h"

#include <bedrock/protocol/movement.h>

namespace bp = bedrock::protocol;

namespace endweave {
template <>
struct Transformer<bp::ActorDataFlagComponent_<2259>, bp::ActorDataFlagComponent_<2225>> {
    static void transform(Context<bp::ActorDataFlagComponent_<2225>> &ctx, bp::ActorDataFlagComponent_<2259> &&from);
};
} // namespace endweave
