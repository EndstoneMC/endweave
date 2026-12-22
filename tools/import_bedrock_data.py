# /// script
# requires-python = ">=3.12"
# ///
"""Writes data/v<protocol>.json from one version's bedrock-data.

Keeps the fields endweave reads from blocks/, for each block type and for each of its permutations,
one entry per line and sorted, with each state as a JSON value: a bool for a ByteTag, a number for an
IntTag and a string for a StringTag. Fields at their default are left out. From items/ it keeps the
item names, from biomes/ each biome's name and id, and from entities/ the actor identifiers. From
creative_items.json it keeps the aux values of each item whose aux value names a potion, which must
cover every potion brewing_mixes.json brews.

Usage: uv run tools/import_bedrock_data.py <bedrock-data folder> <protocol>
"""

import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

BLOCK_TYPE_FIELDS = {
    "material_type": None,
    "signal_source": False,
    "consumer_component": False,
    "tags": [],
}
BLOCK_FIELDS = {
    "flame_odds": 0,
    "connection_rule": None,
    "connection_id": None,
    "full_support_faces": 0,
    "redstone": None,
    "redstone_producer": None,
    "should_connect_to_redstone": [False] * 5,
}


def pick(entry: dict, fields: dict) -> dict:
    return {key: entry[key] for key, default in fields.items() if key in entry and entry[key] != default}


def load(path: Path) -> dict:
    return json.loads(path.read_text(encoding="utf-8"))


def definitions(folder: Path, family: str, key: str) -> list[dict]:
    return [load(path)[key] for path in sorted((folder / family).glob("*.json"))]


# BDS's PotionItem, SplashPotionItem, LingeringPotionItem and ArrowItem's tipped arrows.
POTION_ITEMS = ("minecraft:arrow", "minecraft:lingering_potion", "minecraft:potion", "minecraft:splash_potion")


def potions(folder: Path) -> dict[str, list[int]]:
    aux_values: dict[str, set[int]] = {name: set() for name in POTION_ITEMS}
    for groups in load(folder / "creative_items.json")["creative_items"].values():
        for group in groups:
            for stack in group["items"]:
                if stack["item"] in aux_values:
                    aux_values[stack["item"]].add(stack.get("data", 0))
    for mix in load(folder / "brewing_mixes.json")["brewing_mixes"]["potion_mixes"]:
        for potion in (mix["from"], mix["to"]):
            data = potion.get("data", 0)
            if potion["item"] in aux_values and data not in aux_values[potion["item"]]:
                sys.exit(f"{potion['item']} {data} is brewed but not in creative_items.json")
    return {name: sorted(values) for name, values in aux_values.items()}


def main() -> None:
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    folder, protocol = Path(sys.argv[1]), int(sys.argv[2])
    version = load(folder / "manifest.json")["game"]["version"]

    types = []
    blocks = []
    for block in definitions(folder, "blocks", "block"):
        permutations = block["permutations"]
        default_state_id = next(p["network_id"] for p in permutations if p["states"] == block["default_state"])
        types.append(
            {"name": block["identifier"], "default_state_id": default_state_id} | pick(block, BLOCK_TYPE_FIELDS)
        )
        for permutation in permutations:
            blocks.append(
                {"name": block["identifier"], "states": permutation["states"], "id": permutation["network_id"]}
                | pick(block | permutation, BLOCK_FIELDS)
            )
    types.sort(key=lambda entry: entry["name"])
    blocks.sort(key=lambda entry: (entry["name"], sorted(entry["states"].items())))

    item_names = sorted(item["identifier"] for item in definitions(folder, "items", "item"))
    biomes = sorted(
        ({"name": biome["identifier"], "id": biome["id"]} for biome in definitions(folder, "biomes", "biome")),
        key=lambda b: b["name"],
    )
    entity_names = sorted(entity["identifier"] for entity in definitions(folder, "entities", "entity"))

    def rows(entries: list) -> str:
        return ",\n".join(f"    {json.dumps(entry)}" for entry in entries)

    potion_rows = ",\n".join(f"    {json.dumps(name)}: {json.dumps(aux)}" for name, aux in potions(folder).items())

    path = ROOT / "data" / f"v{protocol}.json"
    path.parent.mkdir(exist_ok=True)
    path.write_text(
        f'{{\n  "version": "{version}",\n'
        f'  "block_types": [\n{rows(types)}\n  ],\n'
        f'  "blocks": [\n{rows(blocks)}\n  ],\n'
        f'  "items": [\n{rows(item_names)}\n  ],\n'
        f'  "biomes": [\n{rows(biomes)}\n  ],\n'
        f'  "entities": [\n{rows(entity_names)}\n  ],\n'
        f'  "potions": {{\n{potion_rows}\n  }}\n}}\n',
        encoding="utf-8",
        newline="\n",
    )
    print(
        f"{path.relative_to(ROOT)}: {len(types)} block types, {len(blocks)} blocks, {len(item_names)} items, "
        f"{len(biomes)} biomes"
    )


if __name__ == "__main__":
    main()
