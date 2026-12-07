#include "attributes.h"

#include <utility>
#include <variant>

namespace endweave {
void Transformer<decltype(bp::ConstantAttributeData_<2225>::attribute),
                 decltype(bp::ConstantAttributeData_<2259>::attribute)>::
    transform(Context<decltype(bp::ConstantAttributeData_<2259>::attribute)> &ctx,
              decltype(bp::ConstantAttributeData_<2225>::attribute) &&from)
{
    std::visit(
        [&ctx]<class Alt>(Alt &&value) {
            ctx.out() = std::forward<Alt>(value);
        },
        std::move(from));
}

} // namespace endweave
