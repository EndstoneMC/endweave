#pragma once

#include "endweave/protocol/transform.h"

#include <bedrock/protocol/attribute.h>

namespace bp = bedrock::protocol;

namespace endweave {
/** An environment attribute's value, which has no string arm at 2225. */
template <>
struct Transformer<decltype(bp::ConstantAttributeData_<2259>::attribute),
                   decltype(bp::ConstantAttributeData_<2225>::attribute)> {
    static void transform(Context<decltype(bp::ConstantAttributeData_<2225>::attribute)> &ctx,
                          decltype(bp::ConstantAttributeData_<2259>::attribute) &&from);
};

template <>
struct Transformer<bp::AttributeLayerData_<2259>, bp::AttributeLayerData_<2225>> {
    static void transform(Context<bp::AttributeLayerData_<2225>> &ctx, bp::AttributeLayerData_<2259> &&from);
};

template <>
struct Transformer<bp::UpdateEnvironmentAttributesData_<2259>, bp::UpdateEnvironmentAttributesData_<2225>> {
    static void transform(Context<bp::UpdateEnvironmentAttributesData_<2225>> &ctx,
                          bp::UpdateEnvironmentAttributesData_<2259> &&from);
};
} // namespace endweave
