# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

endweave is a protocol-translation plugin for [Endstone](https://github.com/EndstoneMC/endstone).
It lets a Minecraft: Bedrock client on an older (or newer) protocol join a server running a
different one by translating packets on the wire. The wire codec comes from the sibling
[bedrock-protocol](https://github.com/EndstoneMC/bedrock-protocol) library. endweave owns the
translation semantics.

It ships as a Python wheel, `endstone-endweave`. The plugin is Python; the translation engine is a
C++23 extension, `endweave._pipeline`, built with nanobind against bedrock-protocol.

## Architecture

Two halves, and only bytes, ints and strings cross between them.

- **The plugin** (`src/endweave/*.py`) owns connections, the handshake, config, commands and
  logging. It is ViaVersion's platform and connection layer, ported to Endstone's packet events.
- **The engine** (`src/endweave/protocol/*.h`, `src/endweave/protocols/`, bound in
  `src/endweave/_pipeline.cpp`) owns the per-packet work. It names no Endstone type, so it shares
  nothing with Endstone's own pybind11 module.

### The plugin

`plugin.py` stands in for the netty pipeline. `on_packet_receive` runs at `LOWEST`, so other
plugins read a received packet as the server's version; `on_packet_send` runs at `HIGHEST` with
`ignore_cancelled`, so other plugins read a sent packet as the server's version before it is carried
to the client's, as ViaVersion's encoder sits below the server's own.

`protocol/base.py` `BaseProtocol` runs first on every received packet. On
`RequestNetworkSettings` (193) it reads the client's protocol off the first four bytes, installs a
`Translator` each way on the `Connection`, and writes the server's protocol number over the
client's; `Login` (1) gets the same rewrite, since BDS checks it again. Each connection gets
`_pipeline.Translator`s of its own, never shared or cached, since a translator keeps the blocks its
client was sent. A client on the server's own number, or one the engine does not carry, gets neither
pipeline nor rewrite: the server takes or refuses it itself. Where the two numbers name one wire
shape, as 26.45 and 26.40-26.44 do, the pipeline translates nothing and the rewrite is the whole of
the work. The blocked version gate runs on `PlayerLoginEvent`.

`connection.py` keys connections by the peer's address string, so a NetherNet peer (empty hostname)
is never tracked, and pending connections are capped at `MAX_PENDING_CONNECTIONS`.

Per packet, `EndweavePlugin._translate` looks the id up in the translator's `actions`:

- **absent:** leave the event alone. Do not assign the payload back: Endstone treats a new payload as
  a changed packet and rebuilds the frame.
- **`Action.CANCEL`:** cancel the event.
- **`Action.TRANSLATE`:** call `translate(packet_id, payload)`. `None` means a transform refused it,
  and the event is cancelled. `TranslationError` (with `packet_id` and `stage`) means it failed to
  decode, had bytes left over, or did not read back; the event is cancelled and the player kicked.

### Two version registries

- `protocol/version.py` is ViaVersion's `ProtocolVersion`: every Bedrock protocol endweave can
  name, with the Minecraft versions each covers. `/endweave list` and `block-versions` read it, and
  the README table mirrors it.
- `protocol/version.h` `ProtocolVersions::SUPPORTED_VERSIONS` is what the engine translates: 2168,
  2193, 2225 and 2259, a sorted line that `step(from, to)` routes along one hop at a time, so there
  is no path search. `WIRE_IDENTICAL` routes 2169 (26.45) as 2168, and `handler.h` static-asserts that
  claim against the schema, so a version that stops being identical fails the build.
- `getProtocolVersion` also routes a number one past a listed one as that one, unchecked, since
  Bedrock adds one for a release after its last preview (2192 to 2193 for 26.50) or for a hotfix,
  and the packets have mostly stayed the same. `BaseProtocol` warns the first time it sees each such
  client number, and `on_enable` warns for the server's. Once the release ships, give its number a
  `WIRE_IDENTICAL` entry or a `SUPPORTED_VERSIONS` one.

### The engine

`protocol/handler.h` turns a runtime (from, to, packet id) into a typed call and does the whole
mapping at compile time. `getTranslator(from, to)` folds the two runtime versions into template
arguments through `ProtocolVersions::visit` and returns a `Translator` over `kHandlers<From, To>`,
a `constexpr` array of `PacketHandler` indexed by id.

| header | holds | says |
| --- | --- | --- |
| `protocol/transform.h` | `Transformer<FromType, ToType>` | how a shape change is carried across one hop |
| `protocol/transform.h` | `memberwise_complete_v<FromType, ToType>` | the destination names every member the source does, so the copy writes itself |
| `protocol/rewrite.h` | `Rewriter<From, To, Id>` | this packet needs a value fixed that the wire diff cannot see |
| `protocol/context.h` | `Context<To>` | what a transform is handed: the cancel flag and the object to fill |
| `protocol/encoding.h` | `same_encoding_v<T, A, B>` | two protocols write `T` with one serializer |
| `rewriter/enum.h` | `EnumPolicy<E>` | what an enum value the destination cannot encode is sent as instead |

## What endweave takes from ViaVersion, and what it does not

[ViaVersion](https://github.com/ViaVersion/ViaVersion) (forward protocols) and
[ViaBackwards](https://github.com/ViaVersion/ViaBackwards) (backward protocols) register handlers by
hand at runtime; endweave derives them from bedrock-protocol's schema at compile time. That single
difference reaches everything above the transforms: there is no `Protocol` class, no registration
call, no `ProtocolPipeline`, no `ProtocolManager` and no path-finding. Do not add any of them for
the sake of the resemblance. The guarantees in **The handler layer** are the goal, and several of
them are only reachable without that structure.

Upstream stays valuable for three things.

- **Translation semantics.** ViaVersion and ViaBackwards encode years of per-packet knowledge: which
  field moved where, what a field with no source should default to, which rewrite is load-bearing
  and which is cosmetic. That is the part to read before writing a `Transformer`.
- **Vocabulary.** Where a type has a real counterpart it keeps upstream's name, so a reader can find
  the class it came from. See the correspondence map, and note that some names are ViaVersion's
  while the behaviour is Velocity's.
- **Problem decomposition.** Per-packet handlers, per-version-pair tables, connection-scoped
  resolution, and translate / passthrough / cancel as the three outcomes.

### Rules

1. **Keep upstream's name where a counterpart exists, and only then.** A type that corresponds to a
   ViaVersion or Velocity one takes its name and carries a single `@see` line (a `See Also:` block
   in a Python docstring). A type with no counterpart gets the name that describes it and no `@see`
   at all; do not invent a correspondence to justify a name.

2. **Derive, do not register.** Anything that can be computed from the schema must be, and a helper
   that exists to do the computing needs no upstream precedent. `should_translate_v`,
   `should_cancel_v`, `packet_of_t` and `ProtocolVersions::visit` have no ViaVersion counterpart and
   are the point. What still needs justifying is the opposite: a hand-maintained list, a runtime
   registration, or a lookup that could have been a compile-time one.

3. **A mistake that compiles is a design bug.** ViaVersion cannot tell you at build time that a
   packet was forgotten, because registration is a runtime call. Here it can, and the missing
   `Transformer` build failure is what the schema-derived design buys. Weigh a change by what it
   still catches.

4. **No API/Impl interface split.** ViaVersion splits core types into an interface (`api/`) and an
   `Impl` (`common/`). endweave has no third-party API surface, so each is one concrete class, and
   the `@see` names both halves.

5. **Leave out what only Java Edition needs.** The `State` machine (Bedrock has one flat id space),
   per-version `PacketType` enums and name-based auto-mapping (Bedrock ids are stable), the sound
   half of `MappingData`, the rewriter hierarchy, `Type<T>`, and the platform-split config options.
   Block states, items, biomes and actor types are the exception: every version renumbers blocks
   and adds items, biomes and actors, so `protocol/mapping.h` has `MappingDataBase` for one hop and
   `MappingData` across hops, with `getNewBlockStateId`, `getNewItemName`, `getNewBiomeId` and
   `getNewEntityName` (see **Block states**, **Items**, **Biomes** and **Actor types**). Of
   `PacketWrapper`, only the cancel half exists, as `Context`; the buffer half has no place because
   the schema derives the codec. Of `UserConnection`, there is no `StorableObject` store: the pipeline
   `Translator` owns the state a rewriter keeps across packets, `BlockConnectionStorage`,
   `ItemRegistryStorage` and `DimensionDataStorage`, together the `Storages`, and `handle` hands a
   rewriter the ones its `rewrite` takes, by type, as `UserConnection#get` does.

Upstream lives under `com.viaversion.viaversion` (api in the `api/` module, impls in `common/`)
and `com.viaversion.viabackwards`.

## The handler layer

- **A handler is generated, not registered.** `handle<From, To, Id>` decodes
  `packet_of_t<From, Id>` with `decode_<From, T>`, applies the `Rewriter`, walks the transforms, and
  encodes the result with `encode_<To>`.
  `handlerFor` returns its address where the packet needs work, `&detail::cancel` where it is
  dropped, and `nullptr` where nothing happens; `makeHandlers` lays those out by id. This is the
  whole of what ViaVersion does with `registerClientbound` calls in a protocol constructor.
- **A missing `Transformer` is a build error, and that is the release gate.** `_pipeline.cpp`
  includes `handler.h`, and `getTranslator` instantiates `kHandlers` for every supported pair, so a
  reshaped packet with no transform stops the build. Do not add an escape hatch that lets an
  unported packet fall through to passthrough: the silence is the failure this design exists to
  prevent.
- **Serializer identity is the wire diff.** bedrock-protocol gives each set of members one type and
  each distinct encoding of it one `Serializer<T, N>`, named for the first protocol N that writes it,
  which every other protocol that writes it alike inherits empty. Two protocols therefore encode a
  type alike when they reach the same `serialize` and `deserialize`, which is `same_encoding_v`
  (`protocol/encoding.h`). The same type no longer means the same bytes: a packet can keep its type
  and change its encoding. `encodes_alike_v` is one type at both ends written by one serializer, and
  `should_translate_v` is true when `From != To`, the packet is modelled at every version on the
  path, and either a `Rewriter` applies, or the packet does not encode alike, or it carries a block
  id.
- **A packet of one type that encodes two ways needs no `Transformer`.** It is decoded at `From` and
  encoded at `To`, which `chain` already allows, and the codec carries its renumbered enums and its
  layout across. It cannot carry an enum value `To` has no number or name for, which the enum gate
  catches (see **Enums**).
- **A packet the destination does not have is cancelled, never forwarded.** `should_cancel_v` is
  `has_packet_v<From, Id>` with a gap anywhere on the path. That covers a newer client sending
  something an older server never knew and a newer server sending something an older client cannot
  parse. Forwarding an id the peer does not know desynchronises or disconnects it.
- **Cancellation reaches only as far as the schema does.** `has_packet_v` means "bedrock-protocol
  models this", not "this exists on the wire", so an id modelled at neither end passes through.
  `SetPlayerFurnaceOptions` (351) is modelled from 2193 on, so 2193 towards 2168 cancels it.
- **Null means passthrough, and the caller sees it before building anything.** `Translator::get(id)`
  answers without a reader or writer, and the binding publishes the non-null entries as `actions`,
  so a passthrough packet never crosses into C++. Keep the id lookup free of buffers.
- **Passthrough is the null handler, not a return value.** A handler that runs either succeeds or
  carries an `error_code`, so it returns `std::expected<void, std::error_code>`. Cancel is a
  handler too, and `getAction` recognises it by address. Do not add a result enum.
- **Every translated packet is checked twice.** `decode_` rejects leftover source bytes
  (`trailing bytes`), since a schema that models part of a packet still deserializes, and `handle`
  reads its own output back with `decode_<To, T>`, since the serializer and deserializer are
  generated apart. bedrock-protocol's `Errc` reaches the caller as an `error_code` of the
  `CodecErrorCategory`.
- **Resolve once per version pair, never per packet.** `Translator` is the analogue of Velocity's
  `ProtocolRegistry`, and the plugin caches one per pair. Per packet it is a dict lookup in Python
  and an indexed load in C++.
- **`kHandlers` must keep static storage.** `Translator` holds a `std::span` into it. Build the
  array inline in the constructor call instead and the span points at a temporary.
- **One handler per endpoint pair, a chain of transforms inside it.** `chain` walks the versions
  between the two ends one hop at a time: decode once at `From`, hand the struct through
  `Transformer<packet_of_t<Cur, Id>, packet_of_t<next, Id>>` for each hop that reshapes, encode once
  at `To`. There is no intermediate serialization. `Transformer` stays keyed on adjacent versions, so
  adding a version costs its neighbours' transforms and nothing quadratic.
- **A hop whose type did not change is skipped, not transformed.** `chain` passes the struct straight
  on when both sides are one type, so it needs no `Transformer<T, T>`. Do not add one: it would
  collide with the container partial specializations in `transform.h`.
- **A client already on the server's protocol is left alone.** `should_translate_v` is false when
  `From == To`, and `BaseProtocol` installs nothing for a client announcing the server's own number.
  A client whose different number names the same wire shape gets a pipeline with empty `actions`, so
  no packet of its own crosses into C++ either. The guard is load-bearing because a `Rewriter` can
  force translation on its own.
- **Ids 200-299 are skipped** as the vendor extension range, off `MinecraftPacketIds`'
  `TitleSpecificPacketsStart` / `TitleSpecificPacketsEnd` rather than literals.

## `Rewriter`: work that the wire diff cannot see

Some packets need attention whether or not their shape moved: a checksum the other side cannot
reproduce, an enumerator carried as a bare integer. That is a semantic change, not a shape change,
and it is not `Transformer`'s job.

- **Keyed on the pair, applied once to the source.** `Rewriter<From, To, Id>::rewrite(packet_of_t<From,
  Id> &)` runs before the chain and writes `To`'s values into the `From` struct. Once rather than per
  hop, because a value both ends share may be missing from a version in between.
- **It forces translation.** A `Rewriter` makes `should_translate_v` true even when both ends are one
  type, and the packet is then re-encoded as is. Everything on the chain must carry the rewritten
  field across untouched, which is what a transform does with a field it does not reshape.
- **Pair-agnostic rewriters are partial specializations over `From` and `To`,** in
  `protocols/rewriters.h`: `StartGamePacket`'s block registry checksum, which is zeroed because no
  translation reproduces it, and its definitions of the block types the client lacks, which are left
  out; the experiments a hop names, turned on in `StartGamePacket` and `ResourcePackStackPacket`;
  the keys and the heartbeat `LevelSoundEvent` actor data carries untyped (see **Enums**); the
  containers a `ContainerRegistryCleanup` names that the client has no name for, which are left out;
  the actor types and mob effects the client lacks (see **Actor types** and **Mob effects**); and the
  block states the schema cannot type (see **Block states**). A rewriter for one pair goes in that
  pair's directory.
- **One that parses bytes the schema leaves opaque returns `std::expected<void, std::error_code>`,**
  and `handle` fails the packet on an error, as it does a decode error. The rest return `void`.
- **One that drops the packet takes `Context<packet_of_t<From, Id>> &` in the packet's place,**
  reaches the packet through `ctx.out()` and calls `ctx.cancel()`, as a transform does. `handle`
  then encodes nothing, and `translate` returns `None`.
- **One that keeps state across packets takes the storages it needs after the packet,** any of
  `Storages` in any order: the `BlockConnectionStorage &` for the blocks the client was sent, the
  `ItemRegistryStorage &` for the items it lacks, the `DimensionDataStorage &` for how far each
  dimension reaches. `handle` reads them off the signature.
  One that gives the packet's block ids itself sets `static constexpr bool rewrites_block_ids = true`,
  so `handle` skips `rewriteBlockIds` for it.

## Enums

Every enum is one type at every protocol endweave supports, valued by the library: a member's number
at the newest protocol that has it. The codec maps each value to each protocol's numbers and names,
so a value is carried across by decoding it at `From` and encoding it at `To`, and encoding one `To`
cannot number or name fails the packet and kicks the player.

- **A value the destination cannot encode stops the build until an `EnumPolicy` says what it
  becomes.** `handle` static-asserts `carries_enums_v` over the two packets: for every enum both
  hold, every value `From` can encode `To` must encode too, or the enum has an `EnumPolicy<E>` in
  `protocols/enums.h`. Its `apply` gives the value to send instead, or none to drop the packet, and
  the gate checks that `To` can encode every value a policy sends. A protocol encodes a value when it
  numbers it and, where a field at that protocol codes the enum by name (`enum_names_<V, E>()` is
  not empty), names it. An enum only the source packet holds is the transform's that drops its
  field, as `NoiseAlignmentType`, which 2168 has no form of, is.
- **The policy runs before encode, and only where it can matter.** `EnumRewriter<From,
  To>::rewriteEnums` walks the packet carried to `To` as `rewriteBlockIds` does, through only the
  enums that lose a value from `From` to `To`, and sends each value `To` cannot encode as its policy
  says. A packet that reaches no such enum is never walked. A map key sent as a fallback the map
  already holds keeps the entry that held it.
- **A policy is pair-agnostic and says what the value is, not which protocol lacks it.** A
  `ContainerType` the destination lacks drops the packet, an `ActorType` lands on `Undefined`, a
  `MapDecoration` marker borrows the closest-looking one. Add one only for an enum the gate stops on,
  with an `// ENDWEAVE:` note. A transform or rewriter that knows better for one field, as the
  2225 to 2193 skin does for a tint whose piece 2193 cannot name, does it before the walk.
- **A protocol's numbers and names are bedrock-protocol's `enum_*_<V>`:** `enum_integer_<V>`,
  `enum_cast_<V, E>`, `enum_contains_<V>` and `enum_values_<V, E>` for every reflected enum, typed by
  a field or not, and `enum_name_<V>` and the name forms for every enum some field codes by name,
  which answer names only at a protocol where a field does. Spell them through `bp::`, and never
  read bedrock-protocol's `detail` tables.
- **An enum carried untyped is a `Rewriter`'s.** Actor data carries its keys and its heartbeat
  `LevelSoundEvent` as integers in the sender's numbers, which the gate cannot see. The actor
  rewriters read them through `From`'s numbers and write `To`'s, leave out a key `To` has no number
  for, and land a sound it lacks on `Undefined`, where `numbers_apart_v` says the two differ.

## Block states

Every version renumbers some block states, so every hop carries the block types whose states
change across it. A block's network id is BDS's `Block::computeRawSerializationIdHashForNetwork`:
FNV-1a over its name and states written as little-endian NBT. `protocol/block.h` computes it the
same way, so a hop is stated as readable rules and the ids follow from them.

- **The rules are generated C++, committed.** `protocols/v<from>_to_v<to>/mappings.h` is the hop's
  `Mappings` specialisation, one section per kind as ViaVersion's mapping file has: `block_states`
  lists one `BlockStateUpdate` per block type that changes: every value of each of its states, then
  the name it takes (`rename`), the states it gains (`add`) and the ones it loses (`remove`), each in
  SNBT, which `protocol/tag_parser.h` reads. The records are `static constexpr` data with no code to
  build them, which keeps the translation unit quick to compile. It is `// clang-format off`, and it
  is never edited by hand. `MappingDataBase<From, To>` (`protocol/mapping.h`) reads the hop's
  sections, hashing every state of its `block_states` once, and
  `MappingData<From, To>::getNewBlockStateId` looks ids up hop by hop; a block no hop changes keeps
  its id, which is what an add-on block needs.
- **`block_connections.h` is generated for a hop that gives blocks states**, as ViaVersion's
  `blockConnections.nbt`: the hop's `BlockConnections` specialisation, whose `profiles` hold a
  `BlockData` for every block the older version can send, as the newer version has it, with what BDS
  reads off a block when it works out a neighbour's connections: its `BlockConnectionRuleComponent`
  and connection id, flame odds, redstone components and virtuals, and the faces it gives full
  support on. A profile is one block type's states that share all of these, so a type where one
  depends on a state, such as a stair's facing, gets a profile for each. ViaVersion's profiles hold
  each connection type's faces worked out already; these hold BDS's facts, which the handlers read
  as BDS does.
- **`data/` holds each version's block data, committed**, laid out as ViaVersion's Mappings repo
  lays out its own. `data/v<protocol>.json` is the fields endweave reads from one version's
  bedrock-dumper `block_types.json` and `block_palette.json`, one entry per line, sorted, each state
  a JSON value (bool for a `ByteTag`, number for an `IntTag`, string for a `StringTag`) and each
  field left out at its default, then the item names from its `items.json`, each biome's name and
  id from its `biomes.json`, the actor identifiers from its `entity_identifiers.json`, and the aux
  values `creative_items.json` gives each item whose aux value names a potion.
  `uv run tools/import_bedrock_data.py <bedrock-data-<version>> <protocol>`
  writes it. Import from bedrock-data dumped with every experiment on, since a server may run any of
  them. `data/fallbacks/v<from>_to_v<to>.json` is written by hand: `block_types` names the fallback
  for each block type the `to` version lacks, `biomes` for each biome, `entities` for each actor
  type, `experiments` the experiments `to` gates behind what `from` ships as base game, and
  `mob_effects` the id of each mob effect `to` lacks, by name. `data/` stays out of the sdist and
  the wheel.
- **`uv run tools/generate_mappings.py` writes each hop's `mappings.h` and `block_connections.h` from
  `data/`.** The script mirrors
  BDS's classes and methods (`Block`, `CompoundTag`, `NbtIo`, `StringByteOutput`) and checks its hash
  against every id in the data. Going up, a block gains the states the newer version added, at that
  version's default, and loses the ones it removed. Going down, it loses what the older version
  lacks, and a block type the older version lacks is renamed to its fallback, which should keep the
  block's shape so the client's movement prediction agrees with the server. A state whose values
  change stops the generator rather than being guessed.
- **`rewriter/block.h` is `BlockRewriter`.** `rewriteBlockIds` finds every block id by its type,
  `bp::BlockRuntimeId`, which bedrock-protocol gives every member BDS types `BlockRuntimeId`, and
  `should_translate_v` covers every packet that carries one. `SerializedNetworkItemInstanceDescriptor`
  is the one member BDS types `int32_t`, and the walker finds it by name. The surface blocks of a
  biome definition, which BDS types `unsigned int` (a capped surface's floor, ceiling, sea,
  foundation and beach, and a noise gradient's non-replaceable blocks), are rewritten by name in the
  `BiomeDefinitionList` rewriter (`rewriter/biome.h`).
- **Ids the schema cannot type are `Rewriter`s** in `rewriter/block.h`: the particle `LevelEvent`s,
  the block sound events, and the sub-chunks in `LevelChunkPacket` and `SubChunkPacket`. Actor data
  keys 16 and 23, and `Variant` on a falling block, go through `BlockRewriter::rewriteActorData` from
  the actor rewriters in `protocols/rewriters.h`.
- **`protocol/chunk.h` holds chunks as ViaVersion does.** `DataPalette` is one block layer, BDS's
  `SubChunkStorage<Block>`: `idAt` and `setIdAt` by `SubChunk::index`, `idByIndex`, `replaceIds` and
  `forEachMatchingCoordinate`. `SubChunk` is ViaVersion's `ChunkSection` and gives a layer's palette
  through `palette(layer)`, and `Chunk` is the sub-chunks of a column that one packet carries. A
  palette keeps its packed indices as they were read until a block in it is set, so a hop that only
  renumbers rewrites the palette and copies the rest. `PaletteType`, `SubChunkType` (formats 8 and
  9) and `ChunkType` read and write them as the network carries them, as ViaVersion's `Type`s do.
  The biomes after the sub-chunks are read only where a hop renumbers them (see **Biomes**); they,
  border blocks and block actors are otherwise copied as they are.
- **States BDS works out from neighbouring blocks are `ConnectionData<From, To>`**
  (`protocol/block_connection.h`), shaped as ViaVersion's. A hop that adds them lists its handlers in
  a `ConnectionHandlers` specialisation (`protocols/v<from>_to_v<to>/connection_data.h`), as
  ViaVersion's `ConnectionData#init` lists the ones it runs. Each handler's `init(add)` registers the
  blocks it handles in the connection handler map once, `connects(id)` asks the map, and
  `connect(pos, id, blocks)` hands the block to its handler, whose `connect` reads neighbours through
  `blocks(pos)`, ViaVersion's `UserBlockData`, and gives the id they make it.
  `getBlockConnectionData(id)` gives a block's `BlockData` from the hop's `profiles`, and a
  handler's `ConnectedBlockStates` holds the id each of its blocks takes for every way of setting the
  states, ViaVersion's `blockStates` and `connectedBlockStates`. Each handler is BDS's rule as
  written. `BlockRewriter::handleChunks` takes a packet's chunks a hop at a time: it renumbers the
  palettes with `replaceIds`, then `connectBlocks` gives every block the hop connects the id its
  neighbours make it, reading the sub-chunks in the same packet, then the blocks the client was sent
  before. A neighbour in neither counts as air. `protocols/v2168_to_v2193/connection_data.h` has
  `StairConnectionHandler` (BDS's `CornerConnectionCallback`, `minecraft:corner`) and
  `StandardConnectionHandler` (BDS's `StandardConnectionCallback`, `minecraft:connection_*` on
  fences, panes, bars and tripwire). `protocols/v2193_to_v2225/connection_data.h` has
  `ChorusPlantConnectionHandler` and `FireConnectionHandler` (BDS's two
  `FunctionConnectionCallback`s) and `RedstoneConnectionHandler` (BDS's `RedStoneWireBlock`,
  `redstone_*`). `protocols/v2225_to_v2259/connection_data.h` has `RepeaterConnectionHandler`
  (BDS's `RepeaterBlock::isLocked`, a repeater's `locked`); the scaffolding's `bottom` that 2259
  adds is still sent at its default.
- **`BlockConnectionStorage` keeps the blocks a client was sent**, by sub-chunk, as the client has
  them, for a translator whose chain adds connection states; other translators keep nothing. Each
  pipeline `Translator` owns one, and `handle` passes it to the rewriters that take it. Chunk packets
  fill it, `UpdateBlock`, `UpdateBlockSynced` and `UpdateSubChunkBlocks` give a block in layer 0 the
  states its kept neighbours make it and record the result, `NetworkChunkPublisherUpdate` drops the
  columns the client lets go of, and `ChangeDimension` drops everything.
- **The storage knows which sub-chunks a client is sent.** A `LevelChunkPacket` with a request limit
  has the client ask for that many sub-chunks up from the bottom of the dimension, and one without
  carries them itself. The bottom is the dimension's `DimensionData` (`rewriter/dimension.h`, ViaVersion's
  `DimensionData`): the overworld, the nether and the end as the client has them built in, and every
  dimension a `DimensionDataPacket` defines, by its dimension type. A chunk in a dimension neither
  gives counts every sub-chunk as one the client is still to be sent. The
  client has every sub-chunk above those as air and is never sent it, so `loadChunk` keeps the
  chunk's top, and a block stored above it is kept on air, as ViaVersion's `store` keeps one in a
  section it lacks. Below the top, a sub-chunk the storage lacks is one the client is still to be sent.
- **A block sent before its sub-chunk is sent again after it.** BDS sends the block changes of a
  chunk that just loaded around its `LevelChunkPacket`, before the client has asked for the
  sub-chunks, so such a block is connected with no neighbours. The client lays it over the sub-chunk that comes
  later, so the storage notes it, and storing that sub-chunk queues it to be sent again as unsent.
- **A sub-chunk reshapes the kept blocks along its border.** One connected before its neighbour
  sub-chunk arrived read that neighbour as air, so `BlockRewriter::updateChunkSectionNeighbours`
  (ViaVersion's `NeighbourUpdater#updateChunkSectionNeighbours`) works out again the
  border blocks of the kept sub-chunks beside each stored one, skipping any whose palette holds no
  block a hop connects, and queues those that change.
- **A changed block reconnects the kept blocks around it.** `BlockRewriter::update` works
  out again every kept block in the 3×3×3 around a block those three packets change, since redstone
  reads the wire a block up or down on each side, past ViaVersion's six faces. The server sends
  nothing for a block whose states change that way, so the storage keeps it as unsent, and
  `Translator.take_scheduled_packets()` hands over an `UpdateBlock` for each. The plugin's
  `_schedule_send` sends them every tick and lets their send event through untranslated: ViaVersion writes such packets
  below its encoder, but one sent from inside Endstone's send event goes out ahead of the packet in
  hand, and before Endstone 0.11.14 it overwrites the buffer a broadcast reuses for the next player.
- **The client cache is turned off.** The server's blob ids hash the sub-chunks it serializes, so
  they stop naming what the client is sent once a palette is rewritten. `ClientCacheStatus` is
  rewritten to off for every pair.

## Items

The server's `ItemRegistryPacket` gives every item its numeric id, so ids need no mapping; a client
older than the server is just not offered the items its version lacks.

- **A hop whose `from` has items its `to` lacks lists them in `items`** in its `mappings.h`, sorted,
  from the item names in `data/`. `MappingDataBase` searches them, and
  `MappingData<From, To>::getNewItemName` reads them hop by hop, as ViaVersion's
  `MappingData#getNewItemId` does, returning none for a missing item.
- **The registry keeps every item**, so a stack of one the client lacks still resolves, and the
  `ItemRegistryPacket` rewriter notes their ids in the translator's `ItemRegistryStorage`. The
  `CreativeContent` rewriter leaves those items out, and any group they leave empty, and the
  `CraftingData` rewriter the recipes and mixes that take or make one (`rewriter/item.h`). MOT
  does the same; ViaBackwards instead shows a fallback item, which needs the real one restored on
  the way back. An unlocking requirement that names one among other ingredients only loses that
  one.
- **A potion is an aux value**, on `minecraft:potion`, `splash_potion` and `lingering_potion` and
  one past it on a tipped `minecraft:arrow`. A hop whose `to` lacks potions lists each item and aux
  value that carries one in `potions`, sorted, and `MappingData<From, To>::getNewPotionAux` returns
  none for them. The `ItemRegistryPacket` rewriter notes the ids of the items that carry one, and
  the `CreativeContent` and `CraftingData` rewriters leave a potion the client lacks out as they do a
  missing item; every tipped arrow recipe's unlocking requirement lists every lingering potion. A
  stack that carries one is left as it is, as a missing item's is.

## Biomes

Chunks carry biomes by numeric id, which the client resolves against the biomes built into its
version, so a biome its version lacks is shown as a fallback.

- **A hop whose `to` lacks or renumbers any of `from`'s biomes lists them in `biomes`** in its
  `mappings.h`: each one's id, the biome it is renamed to where `to` lacks it, and the id it takes.
  The generator fails on a biome with no fallback and on a fallback for a biome `to` has.
  `MappingData<From, To>::getNewBiomeId` reads them hop by hop, and `getNewBiomeName` returns none
  for a missing biome.
- **A chunk's biomes are renumbered with `getNewBiomeId`** in the `LevelChunkPacket` rewriter, where
  a hop renumbers any. After its sub-chunks, none in sub-chunk request mode, the payload holds a
  biome storage for each sub-chunk of the dimension, from the bottom, the count `DimensionData`
  gives; each is a `DataPalette` of biome ids that `PaletteType` reads, where an empty one is the
  same as the one below it (BDS writes `0xFF`). A chunk of a dimension the client has no definition
  for keeps its biomes. `SubChunkPacket` carries none.
- **A 2225 biome update is dropped for 2193.** `is_client_biome_update` marks a `LevelChunkPacket`
  that only updates the biomes of a chunk the client has; an older client would read it as the
  whole chunk.
- **The `BiomeDefinitionList` rewriter leaves out the definitions of the biomes the client lacks**
  (`rewriter/biome.h`), as shawtymarco/go-multiversion does. The string list is sent whole, so the
  definitions left keep every index into it.

## Actor types

`AddActorPacket` names an actor type by its identifier, which the client resolves against the
actor definitions built into its version, so a type its version lacks is shown as a fallback.

- **A hop whose `to` lacks any of `from`'s actor types pairs each with its fallback in `entities`**
  in its `mappings.h`, sorted. The generator fails on a type with no fallback, on a fallback `to`
  lacks too and on a fallback for a type `to` has. `MappingData<From, To>::getNewEntityName` reads
  them hop by hop and returns the name unchanged for a type no hop maps, such as an add-on's.
- **The `AddActor` rewriter spawns such a type as its fallback** (`protocols/rewriters.h`), as
  ViaBackwards' `mapEntityTypeWithData` does, and clears its synced properties, whose indices name
  the replaced type's. The `AvailableActorIDList` rewriter leaves the type out, the
  `SyncActorProperty` rewriter cancels its property definitions, and the `LevelSoundEvent` rewriter
  plays its sounds as the fallback's. ViaBackwards' name tag is left out: Bedrock's is the actor's
  custom name, which the server owns.
- **A thrown item's sounds are the projectile's own at 2259** (`rewriter/sound.h`). Toward an older
  client its throw is the player's again, and its landing the event that client has for it breaking.

## Mob effects

`MobEffectPacket` names an effect by its id, which the client resolves against the effects built
into its version. No dump has the effect registry, so the fallbacks file names the ones a hop's `to`
lacks.

- **A hop whose `to` lacks mob effects lists their ids in `mob_effects`** in its `mappings.h`.
  `MappingData<From, To>::getNewMobEffectId` reads them hop by hop and returns none for a missing
  effect.
- **The `MobEffect` rewriter cancels a packet that names one** (`protocols/rewriters.h`), as
  ViaBackwards cancels `UPDATE_MOB_EFFECT`, and the actor data rewriters leave it out of
  `VisibleMobEffects`, which packs up to eight effect ids seven bits apiece.

## Transformers

`Transformer` is the analogue of ViaVersion's `ValueTransformer`, in the shape of `std::formatter`:
a trait declared undefined in `protocol/transform.h` and specialized per source/destination pair
that changes shape. That header also holds the `ew::transform_to` / `ew::transform_into` /
`ew::transform_members` call surface and the `std::optional` / `std::vector` / `std::map` /
`std::variant` specializations.

- **The context is the first parameter, and the destination lives in it.**
  `Transformer<From, To>::transform(Context<To> &ctx, From &&from)` returns `void` and fills
  `ctx.out()`. `ctx.with(child)` makes the context a nested field writes through, so the cancel
  reaches every level. `Context<To>` is a concrete type inside a specialization, which is what keeps
  the body out of line in the `.cpp`.
- **A packet the destination cannot express is dropped through the context.** `ctx.cancel()` sets
  the flag and the transform returns immediately; whatever it wrote is never read. `chain` stops at
  the hop that cancelled, `handle` skips the encode, and `translate` returns `None`. A refusal is a
  deliberate drop, not an error. The live cases are an inventory action or container type the other
  version has no name for, a `ServerboundPackSettingChangePacket` whose 2193 value is a list of
  strings, which 2168 has no arm for, and the data store packets between 2225 and 2259, which name
  a variable where the other names a store, a property and a path.
  @see ViaVersion `PacketWrapper#cancel`.
- **Most pairs write themselves.** Where both types have the same `struct_name` and every member of
  the destination is filled by a same-named member of the source, `memberwise_complete_v` holds and
  the generic `Transformer` copies member by member, transforming the members whose types differ.
  Matching members alone are not enough: `NormalTransactionData` and `InventoryMismatchData` look
  alike. A hand-written body can call `ew::transform_members` for the bulk and then write only what
  differs.
- **Never hand-write a pair the generic one covers.** Before declaring a specialization,
  static-assert `!memberwise_complete_v<From, To>`; if it holds, the body is a copy the compiler
  already writes. After a schema change, re-probe every existing pair and delete the ones that became
  complete, along with any module left empty (its header, `.cpp`, `CMakeLists.txt` line and
  `transform.h` include). A variant-carrying pair qualifies too, provided the alternatives line up by
  index.
- **A variant keeps its index.** It is the discriminant BDS writes, so alternatives are matched by
  index, never by shape.
- **One directory per hop and direction,** `protocols/v<from>_to_v<to>/`, one module per subsystem
  (`inventory`, `chunk`, `sound`, ...). Each module's header declares the specializations and its
  `.cpp` defines them; the `.cpp` is listed in that directory's `CMakeLists.txt`, and the header in
  its `transform.h`, which `handler.h` includes. The bodies compile in parallel, and editing one
  recompiles one file rather than every table.
- **`Transformable<From, To>` is the availability test,** and it asks whether a call to
  `Transformer<From, To>::transform` is well-formed with a `Context<To>` and returns `void`, not
  whether the specialization exists.
- **A transform consumes its source.** It takes an rvalue reference and moves every field that owns
  storage. A `const` source is a compile error rather than a copy.
- **In a hand-written body, assign every field explicitly, in declaration order,** through
  `auto &to = ctx.out();`. Only a field whose shape actually changed carries logic.
- **A member whose type did not change is moved, and one whose type did is transformed** through
  `ew::transform_into(ctx, std::move(from.slots), to.slots)`, or `ew::transform_to<Dest>(ctx,
  std::move(x))` where there is no destination to fill. The `std::move` is not optional.
- **An enum is never transformed.** It is one type at every protocol endweave supports, and the
  codec renumbers it; a value the destination lacks is its `EnumPolicy`'s (see **Enums**).
- **Establish what changed by static-asserting `is_same_v` on every field pair,** not by reading the
  two structs side by side. A versioned type can be nested where the packet's own name gives no sign.
  A field whose type stayed can still encode two ways, which is the codec's, and the gate's where an
  enum is involved.
- **A field can migrate into a nested type rather than be renamed.** A name that vanishes from the
  top level is worth hunting for one level down before treating it as dropped.
- **A field with no source is invented, and says so** in an `// ENDWEAVE:` note. Each of these is a
  candidate for `ctx.cancel()` instead; none should be quietly widened into looking faithful.

## Correspondence map

| endweave | ViaVersion (api / common), unless noted |
| --- | --- |
| `plugin.py` `EndweavePlugin` | platform plugin, `ViaDecodeHandler` / `ViaEncodeHandler` |
| `connection.py` `Connection` | `UserConnection` + `UserConnectionImpl`, with `ProtocolInfo` folded in |
| `connection.py` `ConnectionManager` | `ConnectionManager` + `ConnectionManagerImpl` |
| `protocol/base.py` `BaseProtocol` | `InitialBaseProtocol`, `ServerboundBaseProtocol1_7`, `ClientboundBaseProtocol1_7` |
| `protocol/version.py` `ProtocolVersion` | `ProtocolVersion` |
| `config.py`, `commands.py`, `debug.py`, `update.py` | `Config` / `ConfigurationProvider`, `ViaCommandHandler`, `DebugHandler`, `UpdateUtil` |
| `protocol/context.h` `Context` | `PacketWrapper` |
| `protocol/transform.h` `Transformer` | `ValueTransformer` |
| `protocol/rewrite.h` `Rewriter` | none by name; the job is ViaVersion's per-packet `PacketHandler` lambda |
| `protocol/mapping.h` `MappingDataBase`, `MappingData` | `MappingDataBase`, `MappingData` |
| `rewriter/block.h` `BlockRewriter` | `BlockRewriter` |
| `protocol/block_connection.h` `BlockConnectionStorage` | `BlockConnectionStorage`, read as `PacketBlockConnectionProvider` reads it |
| `protocol/chunk.h` `Chunk`, `SubChunk`, `DataPalette` | `Chunk`, `ChunkSection`, `DataPalette` |
| `rewriter/dimension.h` `DimensionData`, `DimensionDataStorage` | `DimensionData`, `EntityTracker#dimensionData` |
| `protocol/rewrite.h` `Storages` | `UserConnection#get` |
| `protocol/chunk.h` `ChunkType`, `SubChunkType`, `PaletteType` | `ChunkType1_18`, `ChunkSectionType1_18`, `PaletteType1_18` |
| `rewriter/block.h` `BlockRewriter::handleChunks` | `BlockRewriter#handleChunk` |
| `protocol/block_connection.h` `ConnectionData`, `ConnectionHandlers` | `ConnectionData`, its `connectionHandlerMap` and `init` |
| `protocol/block_connection.h` `BlockData`, `ConnectedBlockStates` | `BlockData`, a handler's `blockStates` and `connectedBlockStates` |
| `protocols/v<from>_to_v<to>/block_connections.h` `BlockConnections` | `blockConnections.nbt`, its `profiles` |
| `rewriter/block.h` `BlockRewriter::update`, `connectBlocks`, `updateChunkSectionNeighbours` | `ConnectionData#update`, `#connectBlocks`, `NeighbourUpdater#updateChunkSectionNeighbours` |
| `plugin.py` `_schedule_send` | `PacketWrapper#scheduleSend` |
| `protocols/v2168_to_v2193/connection_data.h` `StairConnectionHandler` | `StairConnectionHandler` |
| `protocols/v2168_to_v2193/connection_data.h` `StandardConnectionHandler` | `AbstractFenceConnectionHandler` and its subclasses |
| `protocols/v2193_to_v2225/connection_data.h` `ChorusPlantConnectionHandler`, `FireConnectionHandler`, `RedstoneConnectionHandler` | the handlers of the same names |
| `data/v<protocol>.json`, `data/fallbacks/v<from>_to_v<to>.json` | Mappings repo `mappings/mapping-<version>.json`, `mappings/diff/` |
| `tools/import_bedrock_data.py`, `tools/generate_mappings.py` | Mappings repo `MappingsGenerator`, `MappingsOptimizer` |
| `protocols/v<from>_to_v<to>/mappings.h` `Mappings` | Mappings repo `mappings-<from>to<to>.nbt`, its `blockstates`, `items` and `entities` sections |
| `rewriter/item.h` `ItemRewriter` | `ItemRewriter` |
| `protocol/handler.h` `PacketHandler` | `PacketHandler` (`api/protocol/remapper/`) |
| `protocol/handler.h` `Translator` | `Protocol` by role, Velocity `ProtocolRegistry` by behaviour |
| `protocol/handler.h` `getTranslator` | Velocity `StateRegistry.PacketRegistry#getProtocolRegistry` |
| `protocol/version.h` `ProtocolVersions` | Velocity `ProtocolVersion#SUPPORTED_VERSIONS` / `#getProtocolVersion(int)` |

## Sources of truth

1. **bedrock-protocol**, for anything the codec reads or writes. A wrong wire format is fixed there,
   not worked around here.
2. **EndstoneMC/protocol-docs**, one branch per BDS release, for what changed between versions.
3. **ViaVersion / ViaBackwards**, for translation semantics and names.
4. **gophertunnel**, CloudburstMC/Protocol and pmmp, for cross-checking field names only. They are
   reverse-engineered and have been wrong about wire formats before.

## Building and testing

Requires Python 3.11+, [uv](https://docs.astral.sh/uv/) and a C++23 compiler. scikit-build-core
drives CMake (3.28+) and nanobind; bedrock-protocol is fetched as the release pinned by
`BEDROCK_PROTOCOL_VERSION` in `CMakeLists.txt`. The standard library only has to agree with itself,
so the compiler's default is used and linked statically.

```shell
uv sync --extra dev                                    # build the engine and install everything
uv run pytest                                          # tests
uv run ruff check src tests && uv run ruff format --check src tests
uv run mypy src/endweave/ --strict                     # CI type-checks src only
uvx cibuildwheel --platform linux                      # the manylinux wheels CI tests and releases publish
```

- **Rebuild the engine after editing C++** with
  `env -u VIRTUAL_ENV uv sync --extra dev --reinstall-package endstone-endweave`. The distribution
  is `endstone-endweave`; `--reinstall-package endweave` matches nothing, exits 0, and leaves the
  old `_pipeline.abi3.so` in place. Check its mtime (`endweave._pipeline.__file__`) before trusting a
  result. A bare `cmake --build` of `build/<wheel tag>` fails: that tree belongs to
  scikit-build-core's isolated environment.
- **Building against a local bedrock-protocol checkout** is the `BEDROCK_PROTOCOL_SOURCE_DIR` cache
  variable, passed through scikit-build-core as
  `-C cmake.define.BEDROCK_PROTOCOL_SOURCE_DIR=<absolute path>`.
- **`_pipeline.pyi` is generated** by `nanobind_add_stub` from the built module and committed.
  stubgen leaves `TranslationError` out, so `_pipeline.pat` supplies it. Keep the stub in step with
  the bindings.
- **A green build is the translation gate** (see **The handler layer**); the tests cover the plugin,
  the base protocol, the version registry and the engine's Python surface. `tests/` mirrors
  `src/endweave/`: add a case to the file that owns the subject, or start one.
- **Releases** run the `Release` workflow by hand with a version. It stamps `## [Unreleased]` in
  `CHANGELOG.md`, tags, and publishes the sdist and wheels to PyPI. It calls `build.yml`, which lints and builds them with
  cibuildwheel (a cp311 and a cp312 abi3 wheel, manylinux_2_28 and win_amd64) and tests each
  wheel on the runner, since endstone does not install in the manylinux container. A dry run builds
  and tests them without publishing.

## Code Style

### C++

- C++23, clang-format (see `.clang-format`). Classes/enums `CamelCase`, methods `camelBack`,
  private members `lower_case_` (trailing underscore), locals/params `lower_case`, compile-time
  predicates as `snake_case_v` variable templates.
- **A move is fine, a copy is not.** Packets are moved through the chain, never copied, and the
  budget is one move for the whole walk however many versions it crosses: the base case's
  `ctx.out() = std::move(from)`.
- **Simple over clever, and nothing speculative.** No metaprogramming that today's version set does
  not exercise, and no helper that exists only to name two lines.
- **Comments: write almost none.** A doc comment is one short line of what the thing is, and only
  where the name does not say it. Beyond that, two kinds: a single `@see ViaVersion Foo#bar.` on a
  type or method with an upstream counterpart, and an `// ENDWEAVE:` note where a conversion is
  lossy, invented or refused. No rationale, no `@param` or `@return` blocks.
- Per-module files include the one bedrock-protocol module they need, `<bedrock/protocol/<module>.h>`.
  `protocol/handler.h` is the exception and takes the `<bedrock/protocol.hpp>` umbrella, since it
  reaches every module.
- `namespace bp = bedrock::protocol;`, declared after the includes and above `namespace endweave`.
  Versioned types are spelled through it, `bp::StartGamePacket_<2193>`. `namespace ew = endweave;`
  follows the same placement, but only in a `.cpp`, never a header.

### Python

- ruff with a 120-character line (`I`, `E`, `F`, `W`), and mypy `--strict` over `src/endweave/`.
- A module docstring says what the module ports and what it leaves out, with a `See Also:` block of
  the upstream classes. Function docstrings are Google style (`Args:`, `Returns:`, `Raises:`);
  properties and methods whose name says it all get none.

### Prose

- CHANGELOG.md strictly follows [Keep a Changelog 1.1.0](https://keepachangelog.com/en/1.1.0/):
  - Write for server admins, not machines.
  - Every version gets an entry, latest first, with its release date and a reference-style link at
    the bottom.
  - Group changes by type: Added, Changed, Deprecated, Removed, Fixed, Security.
  - Include only what a server admin sees, such as which clients can join, config keys and fixes.
    Omit internal implementation details: refactors, engine plumbing, build and tooling changes.
  - One short sentence per entry: state what changed, not why or how. The why and how belong in the
    commit message.
  - Append the issue number when a fix closes an issue, e.g. `(#55)`.
  - Do not list fixes for bugs introduced by unreleased work.
  - Do not add caveats that read as restrictions.
  - Prefix breaking changes with `**BREAKING**:` in the Changed or Removed section.
  - Plain declarative sentences. No em-dash pivots, mirrored clauses or other rhetorical flourishes.
- No double dashes (`--`) in user-facing prose.
- No `Co-Authored-By` trailer on commits.
