#include "command.h"

#include <optional>
#include <utility>

namespace ew = endweave;

namespace endweave {
void Transformer<bp::CommandBlockUpdatePacket_<2225>, bp::CommandBlockUpdatePacket_<2259>>::transform(
    Context<bp::CommandBlockUpdatePacket_<2259>> &ctx, bp::CommandBlockUpdatePacket_<2225> &&from)
{
    auto &to = ctx.out();
    ew::transform_members(ctx, std::move(from), to);
    // ENDWEAVE: 2225 has no raw output, so the last output is the message it always was.
    to.last_output_is_raw_message = false;
}

void Transformer<bp::CommandOutputMessage_<2225>, bp::CommandOutputMessage_<2259>>::transform(
    Context<bp::CommandOutputMessage_<2259>> &ctx, bp::CommandOutputMessage_<2225> &&from)
{
    auto &to = ctx.out();
    ew::transform_members(ctx, std::move(from), to);
    // ENDWEAVE: 2225 has no raw message, so every output is its message id and parameters.
    to.raw_message = std::nullopt;
}

} // namespace endweave
