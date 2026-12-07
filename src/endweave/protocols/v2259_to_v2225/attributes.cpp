#include "attributes.h"

#include <type_traits>
#include <utility>
#include <variant>

namespace ew = endweave;

namespace endweave {
namespace {

/** Whether an attribute holds a string, which 2225 has no attribute for. */
bool holdsString(const bp::EnvironmentAttributeData_<2259> &attribute)
{
    return std::visit(
        []<class Payload>(const Payload &payload) {
            if constexpr (std::is_same_v<Payload, bp::ConstantAttributeData_<2259>>) {
                return std::holds_alternative<bp::StringAttributeData>(payload.attribute);
            }
            else {
                return std::holds_alternative<bp::StringAttributeData>(payload.from_attribute) ||
                       std::holds_alternative<bp::StringAttributeData>(payload.to_attribute);
            }
        },
        attribute.payload);
}

} // namespace

void Transformer<decltype(bp::ConstantAttributeData_<2259>::attribute),
                 decltype(bp::ConstantAttributeData_<2225>::attribute)>::
    transform(Context<decltype(bp::ConstantAttributeData_<2225>::attribute)> &ctx,
              decltype(bp::ConstantAttributeData_<2259>::attribute) &&from)
{
    std::visit(
        [&ctx]<class Alt>(Alt &&value) {
            if constexpr (std::is_same_v<std::remove_cvref_t<Alt>, bp::StringAttributeData>) {
                // ENDWEAVE: 2225 has no string attribute, and the layers leave out the attributes
                // that hold one, so a string that still reaches here drops the packet.
                ctx.cancel();
            }
            else {
                ctx.out() = std::forward<Alt>(value);
            }
        },
        std::move(from));
}

// ENDWEAVE: an attribute that holds a string names none 2225 has, so it is left out of the layer.
void Transformer<bp::AttributeLayerData_<2259>, bp::AttributeLayerData_<2225>>::transform(
    Context<bp::AttributeLayerData_<2225>> &ctx, bp::AttributeLayerData_<2259> &&from)
{
    std::erase_if(from.attributes, holdsString);
    ew::transform_members(ctx, std::move(from), ctx.out());
}

// ENDWEAVE: an attribute that holds a string is left out of the update, as it is of a layer.
void Transformer<bp::UpdateEnvironmentAttributesData_<2259>, bp::UpdateEnvironmentAttributesData_<2225>>::transform(
    Context<bp::UpdateEnvironmentAttributesData_<2225>> &ctx, bp::UpdateEnvironmentAttributesData_<2259> &&from)
{
    std::erase_if(from.attributes, holdsString);
    ew::transform_members(ctx, std::move(from), ctx.out());
}

} // namespace endweave
