#include "movement.h"

#include <cstddef>

namespace endweave {
void Transformer<bp::ActorDataFlagComponent_<2259>, bp::ActorDataFlagComponent_<2225>>::transform(
    Context<bp::ActorDataFlagComponent_<2225>> &ctx, bp::ActorDataFlagComponent_<2259> &&from)
{
    auto &to = ctx.out();
    // ENDWEAVE: 2225 has no flag past its last, so the two 2259 adds are dropped.
    for (std::size_t flag = 0; flag < to.value.size(); ++flag) {
        to.value[flag] = from.value[flag];
    }
}

} // namespace endweave
