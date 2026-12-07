#include "text.h"

#include <utility>

namespace ew = endweave;

namespace endweave {
void Transformer<bp::TextPacket_<2225>::MessageAndParams, bp::TextPacket_<2259>::MessageAndParams>::transform(
    Context<bp::TextPacket_<2259>::MessageAndParams> &ctx, bp::TextPacket_<2225>::MessageAndParams &&from)
{
    auto &to = ctx.out();
    ew::transform_members(ctx, std::move(from), to);
    // ENDWEAVE: 2225 queues no message, so each is shown as it arrives.
    to.queue = false;
}

} // namespace endweave
