#include "network.h"

#include <utility>

namespace ew = endweave;

namespace endweave {
void Transformer<bp::NetworkSettingsPacket_<2225>, bp::NetworkSettingsPacket_<2259>>::transform(
    Context<bp::NetworkSettingsPacket_<2259>> &ctx, bp::NetworkSettingsPacket_<2225> &&from)
{
    auto &to = ctx.out();
    ew::transform_members(ctx, std::move(from), to);
    // ENDWEAVE: 2225 sets no SCTP recovery profile, so the client keeps its default.
    to.sctp_recovery_profile = bp::SctpRecoveryProfile::Default;
}

} // namespace endweave
