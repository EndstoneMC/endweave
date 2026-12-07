#include "data_store.h"

namespace endweave {
// ENDWEAVE: 2259 names one variable where 2225 names a data store, a property and a path, and no
// mapping between the two is known, so the packet is dropped.
void Transformer<bp::ClientboundDataStorePacket_<2259>, bp::ClientboundDataStorePacket_<2225>>::transform(
    Context<bp::ClientboundDataStorePacket_<2225>> &ctx, bp::ClientboundDataStorePacket_<2259> && /*from*/)
{
    ctx.cancel();
}

// ENDWEAVE: dropped, as the clientbound data store packet is.
void Transformer<bp::ServerboundDataStorePacket_<2259>, bp::ServerboundDataStorePacket_<2225>>::transform(
    Context<bp::ServerboundDataStorePacket_<2225>> &ctx, bp::ServerboundDataStorePacket_<2259> && /*from*/)
{
    ctx.cancel();
}

} // namespace endweave
