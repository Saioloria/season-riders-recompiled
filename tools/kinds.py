"""Writes runtime/kinds.h: what the textures of the world are made of, by the fingerprint of the original."""
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
GAMES = "autumn", "winter", "spring", "summer"
SKIP = re.compile("billboard|trunk_end|redbark|new_1_timber|stonebridge|stonehouse_walls|^stonewall|layer_6|particle|collision|decal|^(gui|system|item|icon|dialogicon|debug|mr|garnok|horse|x13)", re.IGNORECASE)
ITEMS = (
    ("ITEM", "^(Item_.*|4_0_apple|apple|Herb_.*|horse_shoe)$"),
    ("COURSE", "^(horsejumps_.*|Checkpoint_.*|Arrow_(Inside|Outside|Dressage_Track))$"),
)
PEOPLE = "(Alex|Anne|barbie|boy|Buck|Coyote|Doctor|Dummy|Emma|Farmer|Fisherman|Fripp|Gamekeeper|Generic|Girl|Goon|Herman|Hermit|James|Janitor|jessica|Katja|Kevin|Linda|Lisa|ManBat|MrSands|pierre|player|Rodent|Sabine|Shopkeeper|snowmen|stallpiga|Teacher)"
KINDS = (
    ("SWAMP", "^(Bark_Marshes|Marshes_tree|Marshes_Stk_1)$"),
    ("HORSE", f"^(?!{PEOPLE})[A-Za-z_()]+body(-1| )?$"),
    ("FACE", r"^(Face_(A_)?\d+|(?!snowmen|Dummy)[A-Za-z]+_?(face|head)(Ride|_?\d+)?|Head[A-Za-z]+_Makeup_01)$"),
    ("LEAF", "^(Birch_Leafs_.*|birch_Tree_A2|Bush_.*|Detail_Bush_01|Fern_.*|Heath_Leaf_.*|Heath_Tree_.*|Highland_Pine_.*|Leaf_Branches_.*|Oak_Tree_A|pinetree_0.*|Tree_A_01_Leaves|Tree_[BD]_Branch|Tree_C_01_Leaf|Tree_Leaf_.*|TreeLeaf_New.*|WoodsFoliage.*|Big_Reed.*)$"),
    ("PLANT", "^(Grass_Detail.*|Detail_Flower_.*|SpringFlower)$"),
    ("TRUNK", "^(birch_Tree_A3?|Tree_[AC]_01_Trunk)$"),
    ("LAMP", "^(VilliageBlackLamp|StableHouse_Lamp)$"),
    ("WINDOW", "^(Buildings_Window01|2_3_window11|metal_light)$"),
    ("WATER", "^(extra_water|2_3_water|Water|Water1_Blue|WaterInMotion1.*|WaterTile|SkyCloudsWater)$"),
    ("GRASS", "^(base_grass.*|VegGrass_.*|2_3_grass|ScareCrowHill_GroundGrass|extra_rocky_grass)$"),
    ("SAND", "^(extra_sand.*|Beach|VegBeach_01)$"),
    ("PAVING", "^(extra_cobble_stone.*|extra_road_stone|layer_6_extra_road|VegRoad_01|Road_asphalt_01|StableHouse_Stone.*|.*stonewall.*|Stone_wall01|stonebridge|stonehouse_walls.*)$"),
    ("EARTH", "^(base_mud|VegMud_.*|extra_mud_.*|extra_road.*|Mud_Desert.*|SCH_HoleMud|dirt_.*|ScareCrowHill_Path)$"),
    ("ROCK", "^(base_rock|extra_rock.*|extra_dg_rock|VegRock_01|Stone_.*|stones|Heath_Stone_.*|2_4_woods_Stone_.*|ScareCrowHill_Rocks|StableHouse_StoneFormation.*)$"),
    ("PLANK", "^(1_2_wood0[45]|Buildings_Wood01|ScareCrowHill_Wood|StableHouse_WoodPlank01|1_3_Library_wood07)$"),
    ("BARK", "^(.*bark.*|.*trunk.*)$"),
    ("WOOD", "^(.*_wood.*|.*timber.*|.*plank.*)$"),
)


def kind_of(name):
    known = ITEMS if SKIP.search(name) else ITEMS + KINDS
    return next((kind for kind, pattern in known if re.match(pattern, name, re.IGNORECASE)), None)


def main():
    found = {}
    for game in GAMES:
        for line in (ROOT / "orig" / game / "textures.names").read_text(encoding="utf-8").splitlines():
            key, _, rest = line.partition(" ")
            kind = kind_of(rest.split("\t")[0]) if len(key) == 16 else None
            if kind:
                found.setdefault(key, kind)
    lines = [f"    {{0x{key}ull, KIND_{kind}}}," for key, kind in sorted(found.items())]
    text = "#ifndef SR_KINDS_H\n#define SR_KINDS_H\n\n#include <stdint.h>\n\n#include \"packs.h\"\n\nstatic const struct {\n    uint64_t key;\n    uint8_t kind;\n} known_kinds[] = {\n" + "\n".join(lines) + "\n};\n\n#endif\n"
    (ROOT / "runtime" / "kinds.h").write_text(text, encoding="utf-8")
    for kind, _ in ITEMS + KINDS:
        print(f"{kind}: {sum(value == kind for value in found.values())}")


if __name__ == "__main__":
    main()
