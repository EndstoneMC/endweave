#pragma once

#include "endweave/protocol/block_connection.h"
#include "endweave/protocol/encoding.h"
#include "endweave/protocol/mapping.h"
#include "endweave/protocol/rewrite.h"
#include "endweave/protocol/transform.h"
#include "endweave/protocol/version.h"
#include "endweave/protocols/enums.h"
#include "endweave/protocols/rewriters.h"
#include "endweave/protocols/v2168_to_v2193/transform.h"
#include "endweave/protocols/v2193_to_v2168/transform.h"
#include "endweave/protocols/v2193_to_v2225/transform.h"
#include "endweave/protocols/v2225_to_v2193/transform.h"
#include "endweave/protocols/v2225_to_v2259/transform.h"
#include "endweave/protocols/v2259_to_v2225/transform.h"
#include "endweave/rewriter/biome.h"
#include "endweave/rewriter/block.h"
#include "endweave/rewriter/dimension.h"
#include "endweave/rewriter/enum.h"
#include "endweave/rewriter/item.h"

#include <algorithm>
#include <array>
#include <bedrock/protocol.hpp>
#include <bedrock/protocol/serializer.hpp>
#include <bedrock/protocol/stream.hpp>
#include <cstddef>
#include <expected>
#include <format>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <utility>
#include <vector>

namespace bp = bedrock::protocol;

namespace endweave {

namespace detail {

inline constexpr int kSkipBegin = static_cast<int>(bp::MinecraftPacketIds::TitleSpecificPacketsStart);
inline constexpr int kSkipEnd = static_cast<int>(bp::MinecraftPacketIds::TitleSpecificPacketsEnd);

inline constexpr int kPacketIdCount = static_cast<int>(std::ranges::max(bp::enum_values<bp::MinecraftPacketIds>())) + 1;

template <int From, int To, int Id>
inline constexpr bool path_has_packet_v = bp::has_packet_v<From, Id> && path_has_packet_v<step(From, To), To, Id>;

template <int V, int Id>
inline constexpr bool path_has_packet_v<V, V, Id> = bp::has_packet_v<V, Id>;

template <int From, int To, int Id>
inline constexpr bool should_cancel_v =
    !(Id >= kSkipBegin && Id <= kSkipEnd) && bp::has_packet_v<From, Id> && !path_has_packet_v<From, To, Id>;

template <int From, int To, int Id>
consteval bool encodesAlike()
{
    using Packet = bp::packet_of_t<From, Id>;
    if constexpr (!std::is_same_v<Packet, bp::packet_of_t<To, Id>>) {
        return false;
    }
    else if constexpr (std::is_void_v<Packet>) {
        return true;
    }
    else {
        return same_encoding_v<Packet, From, To>;
    }
}

} // namespace detail

/** Whether `From` and `To` encode packet `Id` alike: one type, written by one serializer. */
template <int From, int To, int Id>
inline constexpr bool encodes_alike_v = detail::encodesAlike<From, To, Id>();

namespace detail {

template <int From, int To, int Id>
inline constexpr bool should_translate_v =
    From != To && !(Id >= kSkipBegin && Id <= kSkipEnd) && path_has_packet_v<From, To, Id> &&
    (Rewritable<From, To, Id> || !encodes_alike_v<From, To, Id> || carries_block_ids_v<bp::packet_of_t<From, Id>>);

template <int Cur, int To, int Id>
void chain(const Context<bp::packet_of_t<To, Id>> &ctx, bp::packet_of_t<Cur, Id> &&from)
{
    if constexpr (Cur == To) {
        ctx.out() = std::move(from);
    }
    else if constexpr (std::is_same_v<bp::packet_of_t<Cur, Id>, bp::packet_of_t<step(Cur, To), Id>>) {
        chain<step(Cur, To), To, Id>(ctx, std::move(from));
    }
    else {
        bp::packet_of_t<step(Cur, To), Id> next;
        endweave::transform_into(ctx, std::move(from), next);
        // Stop if a hop cancelled the packet.
        if (ctx.isCancelled()) {
            return;
        }
        chain<step(Cur, To), To, Id>(ctx, std::move(next));
    }
}

/** bedrock-protocol's codec errors as `std::error_code`s. */
class CodecErrorCategory final : public std::error_category {
public:
    [[nodiscard]] const char *name() const noexcept override
    {
        return "bedrock-protocol";
    }

    [[nodiscard]] std::string message(int error) const override
    {
        return std::format("{}", static_cast<bp::Errc>(error));
    }
};

inline std::error_code makeErrorCode(bp::Errc error)
{
    static const CodecErrorCategory category;
    return {static_cast<int>(error), category};
}

/** Encodes a packet already carried to `To`, after sending each enum value `To` cannot encode as its
 * policy says. */
template <int From, int To, class Packet>
std::expected<void, std::error_code> encode(bool &cancelled, Packet &packet, bp::BinaryWriter &out)
{
    if constexpr (EnumRewriter<From, To>::template rewrites_v<Packet>) {
        EnumRewriter<From, To>::rewriteEnums(Context<Packet>{cancelled, packet}, packet);
        if (cancelled) {
            return {};
        }
    }
    std::string translated;
    bp::BinaryWriter writer{translated};
    if (const auto written = bp::encode_<To>(packet, writer); !written) {
        return std::unexpected(makeErrorCode(written.error().reason));
    }
    // Read it back to catch a serializer and deserializer that disagree.
    if (const auto check = bp::decode_<To, Packet>(std::string_view{translated}); !check) {
        return std::unexpected(makeErrorCode(check.error().reason));
    }
    out.writeRawBytes(translated);
    return {};
}

template <int From, int To, int Id>
std::expected<void, std::error_code> handle(bool &cancelled, const Storages &storages, bp::BinaryReader &in,
                                            bp::BinaryWriter &out)
{
    static_assert(carries_enums_v<bp::packet_of_t<From, Id>, bp::packet_of_t<To, Id>, From, To>);
    // Leftover bytes mean the schema only models part of the packet, and fail the decode.
    auto result = bp::decode_<From, bp::packet_of_t<From, Id>>(in);
    if (!result) {
        return std::unexpected(makeErrorCode(result.error().reason));
    }

    auto &&packet = std::move(result).value();
    if constexpr (Rewritable<From, To, Id>) {
        Context<bp::packet_of_t<From, Id>> ctx{cancelled, packet};
        const auto rewrite = [&] {
            return
                [&]<RewriteResult Result, class Packet, class... Storage>(Result (*function)(Packet &, Storage &...)) {
                    if constexpr (std::is_same_v<Packet, Context<bp::packet_of_t<From, Id>>>) {
                        return function(ctx, std::get<std::remove_const_t<Storage> &>(storages)...);
                    }
                    else {
                        return function(packet, std::get<std::remove_const_t<Storage> &>(storages)...);
                    }
                }(&Rewriter<From, To, Id>::rewrite);
        };
        if constexpr (std::is_void_v<decltype(rewrite())>) {
            rewrite();
        }
        else if (auto rewritten = rewrite(); !rewritten) {
            return rewritten;
        }
        if (cancelled) {
            return {};
        }
    }
    if constexpr (!RewritesBlockIds<From, To, Id>) {
        BlockRewriter<From, To>::rewriteBlockIds(packet);
    }
    // Already rewritten for To, so an unchanged type is encoded at To as is.
    if constexpr (std::is_same_v<bp::packet_of_t<From, Id>, bp::packet_of_t<To, Id>>) {
        return encode<From, To>(cancelled, packet, out);
    }
    else {
        bp::packet_of_t<To, Id> translated;
        chain<From, To, Id>(Context<bp::packet_of_t<To, Id>>{cancelled, translated}, std::move(packet));
        // Discard whatever was written before a cancel.
        if (cancelled) {
            return {};
        }
        return encode<From, To>(cancelled, translated, out);
    }
}

/** @see ViaVersion PacketWrapper#cancel. */
inline std::expected<void, std::error_code> cancel(bool &cancelled, const Storages &, bp::BinaryReader &,
                                                   bp::BinaryWriter &)
{
    cancelled = true;
    return {};
}

} // namespace detail

/** How a translator handles a packet id, so the caller can skip ids that need nothing. */
enum class Action : char {
    Passthrough = 0,
    Translate = 1,
    Cancel = 2,
};

/** @see ViaVersion PacketHandler. */
using PacketHandler = std::expected<void, std::error_code> (*)(bool &, const Storages &, bp::BinaryReader &,
                                                               bp::BinaryWriter &);

namespace detail {

template <int From, int To, int Id>
consteval PacketHandler handlerFor()
{
    if constexpr (should_cancel_v<From, To, Id>) {
        return &cancel;
    }
    else if constexpr (should_translate_v<From, To, Id>) {
        return &handle<From, To, Id>;
    }
    else {
        return nullptr;
    }
}

template <int From, int To, int... Ids>
consteval std::array<PacketHandler, sizeof...(Ids)> makeHandlers(std::integer_sequence<int, Ids...>)
{
    return {handlerFor<From, To, Ids>()...};
}

template <int From, int To>
inline constexpr auto kHandlers = makeHandlers<From, To>(std::make_integer_sequence<int, kPacketIdCount>{});

} // namespace detail

/** Writes the packets for the blocks a connection's translation kept to send later. */
using UnsentBlockWriter = std::vector<std::string> (*)(BlockConnectionStorage &);

/** The handler table for one From-to-To pair, built at compile time and shared by every connection.
 * @see ViaVersion Protocol, Velocity StateRegistry.PacketRegistry.ProtocolRegistry. */
class Translator {
public:
    constexpr Translator() = default;

    constexpr Translator(std::span<const PacketHandler> handlers, UnsentBlockWriter write_unsent_blocks)
        : handlers_(handlers), write_unsent_blocks_(write_unsent_blocks)
    {
    }

    [[nodiscard]] constexpr PacketHandler get(int id) const
    {
        return id >= 0 && std::cmp_less(id, handlers_.size()) ? handlers_[id] : nullptr;
    }

    [[nodiscard]] constexpr Action getAction(int id) const
    {
        const PacketHandler handler = get(id);
        if (handler == nullptr) {
            return Action::Passthrough;
        }
        return handler == &detail::cancel ? Action::Cancel : Action::Translate;
    }

    [[nodiscard]] constexpr std::size_t size() const
    {
        return handlers_.size();
    }

    /** The packets for the blocks the translation through `storage` kept to send later, which it
     * then forgets. */
    [[nodiscard]] std::vector<std::string> writeUnsentBlocks(BlockConnectionStorage &storage) const
    {
        return write_unsent_blocks_ != nullptr ? write_unsent_blocks_(storage) : std::vector<std::string>{};
    }

private:
    std::span<const PacketHandler> handlers_;
    UnsentBlockWriter write_unsent_blocks_ = nullptr;
};

namespace detail {

template <int From>
constexpr Translator getTranslator(int to)
{
    Translator translator;
    ProtocolVersions::visit(to, [&]<int To>() {
        translator = Translator{kHandlers<From, To>, &BlockRewriter<From, To>::writeUnsentBlocks};
    });
    return translator;
}

} // namespace detail

/** @see Velocity StateRegistry.PacketRegistry#getProtocolRegistry. */
constexpr Translator getTranslator(int from, int to)
{
    Translator translator;
    ProtocolVersions::visit(from, [&]<int From>() {
        translator = detail::getTranslator<From>(to);
    });
    return translator;
}

namespace detail {

/** Every id `PacketHeader`'s 10-bit field can hold, so ids that only one version defines are compared too. */
inline constexpr std::size_t kIdSpace = 1024;

} // namespace detail

/** Whether two protocol versions encode every packet alike. */
template <int A, int B>
inline constexpr bool wire_identical_v = []<std::size_t... I>(std::index_sequence<I...>) {
    return (encodes_alike_v<A, B, static_cast<int>(I)> && ...);
}(std::make_index_sequence<detail::kIdSpace>{});

namespace detail {

template <std::size_t I>
consteval bool aliasHoldsAgainstSchema()
{
    constexpr auto entry = ProtocolVersions::WIRE_IDENTICAL[I];
    static_assert(wire_identical_v<entry.first, entry.second>,
                  "endweave: a WIRE_IDENTICAL entry no longer matches the schema. The version on the left is "
                  "routed as the one on the right on the strength of encoding every packet the same way, and "
                  "it now does not. Give it its own SUPPORTED_VERSIONS entry and write the transforms for the "
                  "packets that differ, or drop the entry if the version is gone.");
    return true;
}

template <std::size_t... I>
consteval bool aliasesHoldAgainstSchema(std::index_sequence<I...>)
{
    return (aliasHoldsAgainstSchema<I>() && ...);
}

} // namespace detail

// Checks every WIRE_IDENTICAL entry.
static_assert(detail::aliasesHoldAgainstSchema(std::make_index_sequence<ProtocolVersions::WIRE_IDENTICAL.size()>{}));

} // namespace endweave
