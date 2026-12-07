#include "structure.h"

#include <utility>

namespace ew = endweave;

namespace endweave {
void Transformer<bp::StructureBlockUpdatePacket_<2225>, bp::StructureBlockUpdatePacket_<2259>>::transform(
    Context<bp::StructureBlockUpdatePacket_<2259>> &ctx, bp::StructureBlockUpdatePacket_<2225> &&from)
{
    auto &to = ctx.out();
    ew::transform_members(ctx, std::move(from), to);
    // ENDWEAVE: 2225 has no setting to keep structure voids, so they are not kept.
    to.keep_structure_void = false;
}

} // namespace endweave
