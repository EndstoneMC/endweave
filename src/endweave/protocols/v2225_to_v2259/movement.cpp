#include "movement.h"

#include <cstddef>

namespace endweave {
void Transformer<bp::ActorDataFlagComponent_<2225>, bp::ActorDataFlagComponent_<2259>>::transform(
    Context<bp::ActorDataFlagComponent_<2259>> &ctx, bp::ActorDataFlagComponent_<2225> &&from)
{
    auto &to = ctx.out();
    // ENDWEAVE: 2225 has no flag past its last, so the two 2259 adds are clear.
    for (std::size_t flag = 0; flag < from.value.size(); ++flag) {
        to.value[flag] = from.value[flag];
    }
}

} // namespace endweave
