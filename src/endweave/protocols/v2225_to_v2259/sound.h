#pragma once

#include "endweave/protocol/transform.h"

#include <bedrock/protocol/sound.h>

namespace bp = bedrock::protocol;

namespace endweave {
template <>
struct Transformer<bp::PlaySoundPacket_<2225>, bp::PlaySoundPacket_<2259>> {
    static void transform(Context<bp::PlaySoundPacket_<2259>> &ctx, bp::PlaySoundPacket_<2225> &&from);
};
} // namespace endweave
