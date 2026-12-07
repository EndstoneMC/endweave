#pragma once

#include "endweave/protocol/transform.h"

#include <bedrock/protocol/command.h>

namespace bp = bedrock::protocol;

namespace endweave {
template <>
struct Transformer<bp::CommandOutputMessage_<2259>, bp::CommandOutputMessage_<2225>> {
    static void transform(Context<bp::CommandOutputMessage_<2225>> &ctx, bp::CommandOutputMessage_<2259> &&from);
};
} // namespace endweave
