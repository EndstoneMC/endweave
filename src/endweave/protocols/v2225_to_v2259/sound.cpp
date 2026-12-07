#include "sound.h"

#include <optional>
#include <utility>

namespace ew = endweave;

namespace endweave {
void Transformer<bp::PlaySoundPacket_<2225>, bp::PlaySoundPacket_<2259>>::transform(
    Context<bp::PlaySoundPacket_<2259>> &ctx, bp::PlaySoundPacket_<2225> &&from)
{
    auto &to = ctx.out();
    ew::transform_members(ctx, std::move(from), to);
    // ENDWEAVE: 2225 neither delays a sound nor attaches one to an actor, so it plays at once where
    // it is sent.
    to.start_delay_seconds = std::nullopt;
    to.attach_options = std::nullopt;
}

} // namespace endweave
