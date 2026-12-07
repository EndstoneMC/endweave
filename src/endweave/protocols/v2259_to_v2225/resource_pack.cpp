#include "resource_pack.h"

#include <bedrock/protocol/editor.h>
#include <utility>

namespace endweave {
void Transformer<bp::ResourcePackStackPacket_<2259>, bp::ResourcePackStackPacket_<2225>>::transform(
    Context<bp::ResourcePackStackPacket_<2225>> &ctx, bp::ResourcePackStackPacket_<2259> &&from)
{
    auto &to = ctx.out();
    to.texture_pack_required = from.texture_pack_required;
    to.texture_pack_ids_and_versions = std::move(from.texture_pack_ids_and_versions);
    to.base_game_version = std::move(from.base_game_version);
    to.experiments = std::move(from.experiments);
    // ENDWEAVE: 2225 has only the core editor packs, so annotation packs are not included.
    to.include_editor_packs = from.editor_pack_types == bp::EditorPackType::Core;
}

} // namespace endweave
