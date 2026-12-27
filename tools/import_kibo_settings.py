"""Import Kibo Release and Home Inventory preferences into Kibo Release Suite on Windows."""

import argparse
import json
from pathlib import Path

if __package__:
    from . import import_legacy_settings as legacy
else:
    import import_legacy_settings as legacy

SUITE = "carolbicsi.kibo-release-suite"
RELEASE = "cabbird.kibo-release"
HOME = "carolbicsi.home-inventory"
FILE = "config-settings.json"
FLAGS = set("""
    exemptByKeyword protectStarters protectEggExclusive protectMinGrade protectSOrAbove
    protectSSDim protectDoubleS protectGoldGenes protectLaborTop protectLaborScore
    protectLaborScore80 protectMatchedLv3Talent limitMatchedTalent protectMountSpeed
    protectMountCoefficient protectFastestPerMount keepOnePerSpecies protectAptitudeThreshold
    protectSelectedTalents safetyOnly
""".split())
RANGES = {
    "minGradeRank": (1, 9), "minNonInnateGoldGenes": (1, 50), "laborTopN": (1, 50),
    "minLaborScore": (1, 999), "matchedTalentLaborTopN": (1, 50),
    "minMountSpeedCoeff": (100, 20000), "minMountSpeed": (1, 20000),
    "minAptitudeRank": (1, 9), "minSelectedTalentLevel": (1, 3),
}
ID_LISTS = {"protectedPetIds", "whitelistSpeciesIds", "protectedTalentIds"}
TEXT_LISTS = {"exemptBoxes", "exemptKeywords"}


def read_preferences(path):
    doc = legacy.read_json(path)
    legacy.require(doc.keys() == {"schemaVersion", "data"} and legacy.integer(doc["schemaVersion"], 1, 1)
                   and isinstance(doc["data"], dict), path.parent.name)
    data = doc["data"]
    fields = {"autoRefresh", "refreshSeconds", "lockDelayMs", "nameLanguage",
              "tierFilter", "lockFilter", "search", "release"}
    legacy.require(data.keys() <= fields and isinstance(data.get("release"), dict), path.parent.name)
    for key, low, high in (("refreshSeconds", 5, 300), ("lockDelayMs", 300, 10000),
                           ("tierFilter", -1, 4), ("lockFilter", 0, 2)):
        legacy.require(key not in data or legacy.integer(data[key], low, high), key)
    legacy.require(type(data.get("autoRefresh", False)) is bool, "autoRefresh")
    legacy.require(data.get("nameLanguage", "auto") in ("auto", "game", "zh-CN", "zh-TW"), "nameLanguage")
    search = data.get("search", "")
    legacy.require(legacy.string(search, 252) and len(search) <= 63, "search")
    for key, value in data["release"].items():
        if key in FLAGS:
            legacy.require(type(value) is bool, key)
        elif key in RANGES:
            legacy.require(legacy.integer(value, *RANGES[key]), key)
        elif key in ID_LISTS:
            legacy.require(isinstance(value, list) and all(legacy.integer(v, 1, 2147483647) for v in value), key)
        elif key in TEXT_LISTS:
            legacy.require(isinstance(value, list) and all(isinstance(v, str) and "\0" not in v for v in value), key)
        else:
            raise ValueError(f"Unknown rule {key!r} in {path.parent.name}; original retained")
    return data


def combine(primary, home):
    # Exact house names override keywords. Switching modes implicitly would lose protection.
    prefs = {**home, **primary}
    rules = home.get("release", {}).copy()
    release = primary.get("release", {})
    if home and primary and bool(rules.get("exemptBoxes")) != bool(release.get("exemptBoxes")):
        raise ValueError("Different house protection modes; review names and keywords before importing")
    for key, value in release.items():
        if key not in rules:
            rules[key] = value
        elif key in ID_LISTS | TEXT_LISTS:
            rules[key] = list(dict.fromkeys(value + rules[key]))
        elif key in FLAGS:
            rules[key] = value or rules[key]
        elif key in ("laborTopN", "matchedTalentLaborTopN"):
            rules[key] = max(value, rules[key])
        else:
            rules[key] = min(value, rules[key])
    # These were unconditional home checks, even if the release UI allowed them to be disabled.
    if home:
        rules.update(strictHome=True, protectMinGrade=True, protectMountCoefficient=True,
                     protectGoldGenes=True, protectLaborTop=True, protectEggExclusive=True)
        if "minMountSpeed" not in release:
            rules["protectMountSpeed"] = False
    prefs["release"] = rules
    return prefs


def prepare(root, source_root=None):
    base = legacy.config_base(root)
    source = legacy.config_base(source_root) if source_root else base
    target = base / SUITE / FILE
    if legacy.has_file(target):
        return "Existing suite settings retained", None
    folder = base.parent.parent / "plugins" / "KiboReleaseSuite"
    legacy.require(legacy.config_directory_exists(folder.parent) and legacy.config_directory_exists(folder)
                   and legacy.has_file(folder / "manifest.json") and legacy.has_file(folder / "plugin.dll")
                   and (folder / "plugin.dll").stat().st_size, "KiboReleaseSuite package")
    manifest = legacy.read_json(folder / "manifest.json")
    legacy.require(manifest.get("id") == SUITE and manifest.get("version") == "1.0.0"
                   and manifest.get("entry") == "plugin.dll", "KiboReleaseSuite 1.0.0")
    primary = source / RELEASE / FILE
    home = source / HOME / FILE
    if not legacy.has_file(home):
        home = source / "cabbird.home-inventory" / FILE
    first = read_preferences(primary) if legacy.has_file(primary) else {}
    second = read_preferences(home) if legacy.has_file(home) else {}
    if not first and not second:
        return "No legacy settings found", None
    data = combine(first, second)
    raw = json.dumps({"schemaVersion": 1, "data": data}, ensure_ascii=False, separators=(",", ":")).encode()
    legacy.require(len(raw) <= legacy.LIMIT, "combined size")
    return "Validated preferences for Kibo Release Suite", (target, raw + b"\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path, help="Cabbird root with Kibo Release Suite installed")
    parser.add_argument("--source-root", type=Path, help="Read the two original configurations from another root")
    parser.add_argument("--apply", action="store_true", help="Create missing settings only while Cabbird is closed")
    args = parser.parse_args()
    try:
        status, pending = prepare(args.root, args.source_root)
        if pending and args.apply:
            legacy.publish(*pending)
            status = "Imported Kibo preferences; originals retained"
        elif pending:
            status += " (dry run)"
        print(status)
    except (OSError, ValueError, RecursionError) as error:
        parser.error(str(error))
