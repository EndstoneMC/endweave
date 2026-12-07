#include "command.h"

#include <utility>

namespace ew = endweave;

namespace endweave {
void Transformer<bp::CommandOutputMessage_<2259>, bp::CommandOutputMessage_<2225>>::transform(
    Context<bp::CommandOutputMessage_<2225>> &ctx, bp::CommandOutputMessage_<2259> &&from)
{
    auto raw_message = std::move(from.raw_message);
    auto &to = ctx.out();
    ew::transform_members(ctx, std::move(from), to);
    // ENDWEAVE: 2225 has no raw message, so one is sent as the message id with no parameters, which
    // a client shows as it is where it names no translation.
    if (raw_message.has_value()) {
        to.message_id = std::move(raw_message).value();
        to.params = {};
    }
}

} // namespace endweave
