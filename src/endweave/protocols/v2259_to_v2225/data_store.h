#pragma once

#include "endweave/protocol/transform.h"

#include <bedrock/protocol/data_store.h>

namespace bp = bedrock::protocol;

namespace endweave {
template <>
struct Transformer<bp::ClientboundDataStorePacket_<2259>, bp::ClientboundDataStorePacket_<2225>> {
    static void transform(Context<bp::ClientboundDataStorePacket_<2225>> &ctx,
                          bp::ClientboundDataStorePacket_<2259> &&from);
};

template <>
struct Transformer<bp::ServerboundDataStorePacket_<2259>, bp::ServerboundDataStorePacket_<2225>> {
    static void transform(Context<bp::ServerboundDataStorePacket_<2225>> &ctx,
                          bp::ServerboundDataStorePacket_<2259> &&from);
};
} // namespace endweave
