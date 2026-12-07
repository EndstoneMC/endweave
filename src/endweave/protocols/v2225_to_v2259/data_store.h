#pragma once

#include "endweave/protocol/transform.h"

#include <bedrock/protocol/data_store.h>

namespace bp = bedrock::protocol;

namespace endweave {
template <>
struct Transformer<bp::ClientboundDataStorePacket_<2225>, bp::ClientboundDataStorePacket_<2259>> {
    static void transform(Context<bp::ClientboundDataStorePacket_<2259>> &ctx,
                          bp::ClientboundDataStorePacket_<2225> &&from);
};

template <>
struct Transformer<bp::ServerboundDataStorePacket_<2225>, bp::ServerboundDataStorePacket_<2259>> {
    static void transform(Context<bp::ServerboundDataStorePacket_<2259>> &ctx,
                          bp::ServerboundDataStorePacket_<2225> &&from);
};
} // namespace endweave
