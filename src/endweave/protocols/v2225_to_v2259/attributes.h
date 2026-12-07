#pragma once

#include "endweave/protocol/transform.h"

#include <bedrock/protocol/attribute.h>

namespace bp = bedrock::protocol;

namespace endweave {
/** An environment attribute's value, which gains a string arm at 2259. */
template <>
struct Transformer<decltype(bp::ConstantAttributeData_<2225>::attribute),
                   decltype(bp::ConstantAttributeData_<2259>::attribute)> {
    static void transform(Context<decltype(bp::ConstantAttributeData_<2259>::attribute)> &ctx,
                          decltype(bp::ConstantAttributeData_<2225>::attribute) &&from);
};
} // namespace endweave
