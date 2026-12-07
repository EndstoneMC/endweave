#include "actor.h"

#include <utility>

namespace ew = endweave;

namespace endweave {
void Transformer<bp::PassengerOfBlockArguments_<2225>, bp::PassengerOfBlockArguments_<2259>>::transform(
    Context<bp::PassengerOfBlockArguments_<2259>> &ctx, bp::PassengerOfBlockArguments_<2225> &&from)
{
    auto &to = ctx.out();
    ew::transform_members(ctx, std::move(from), to);
    // ENDWEAVE: 2225 names neither the block type an actor rides nor the pack that defines it, so it
    // rides an empty block type from a nil pack.
    to.block_type = 0;
    to.pack_uuid = {};
}

} // namespace endweave
