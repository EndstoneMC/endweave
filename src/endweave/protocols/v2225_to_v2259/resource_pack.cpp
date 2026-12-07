#include "resource_pack.h"

#include <bedrock/protocol/editor.h>
#include <utility>

namespace endweave {
void Transformer<bp::ResourcePackStackPacket_<2225>, bp::ResourcePackStackPacket_<2259>>::transform(
    Context<bp::ResourcePackStackPacket_<2259>> &ctx, bp::ResourcePackStackPacket_<2225> &&from)
{
    auto &to = ctx.out();
    to.texture_pack_required = from.texture_pack_required;
    to.texture_pack_ids_and_versions = std::move(from.texture_pack_ids_and_versions);
    to.base_game_version = std::move(from.base_game_version);
    to.experiments = std::move(from.experiments);
    // ENDWEAVE: 2225 only says whether to include the editor packs, the ones 2259 calls its core packs.
    to.editor_pack_types = from.include_editor_packs ? bp::EditorPackType::Core : bp::EditorPackType::None;
}

} // namespace endweave
