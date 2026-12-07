#include "presence.h"

#include <optional>
#include <utility>

namespace ew = endweave;

namespace endweave {
void Transformer<bp::ServerConfigurationJoinInfo_<2225>, bp::ServerConfigurationJoinInfo_<2259>>::transform(
    Context<bp::ServerConfigurationJoinInfo_<2259>> &ctx, bp::ServerConfigurationJoinInfo_<2225> &&from)
{
    auto &to = ctx.out();
    ew::transform_members(ctx, std::move(from), to);
    // ENDWEAVE: 2225 has no managed chat, so the client is told of none and chats through Text.
    to.managed_chat = std::nullopt;
}

void Transformer<bp::TransferPacket_<2225>, bp::TransferPacket_<2259>>::transform(
    Context<bp::TransferPacket_<2259>> &ctx, bp::TransferPacket_<2225> &&from)
{
    auto &to = ctx.out();
    ew::transform_members(ctx, std::move(from), to);
    // ENDWEAVE: 2225 sets nothing on the transfer screen, so the client shows its own.
    to.server_transfer_settings = std::nullopt;
}

} // namespace endweave
