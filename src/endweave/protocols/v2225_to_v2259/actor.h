#pragma once

#include "endweave/protocol/transform.h"

#include <bedrock/protocol/actor.h>

namespace bp = bedrock::protocol;

namespace endweave {
template <>
struct Transformer<bp::PassengerOfBlockArguments_<2225>, bp::PassengerOfBlockArguments_<2259>> {
    static void transform(Context<bp::PassengerOfBlockArguments_<2259>> &ctx,
                          bp::PassengerOfBlockArguments_<2225> &&from);
};
} // namespace endweave
