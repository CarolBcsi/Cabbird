"""Offline Windows import of legacy appearance display preferences, never account state."""
import argparse
import json
import os
from pathlib import Path
import stat
import tempfile

NAME = "config-special-dorm-outfit-settings.json"
LIMIT = 1024 * 1024
PRIMARY = "cabbird.appearance-tools"
LEGACY = {
    "cabbird.special-dorm-outfit": NAME,
    "cabbird.dorm-outfit": "config-dorm-outfit-settings.json",
    "cabbird.model-swap": "config-model-swap-categories-settings.json",
    "cabbird.parts-hide": "config-parts-hide-settings.json",
}


def check(condition):
    if not condition:
        raise ValueError("Unsupported appearance settings; original retained")


def unique(pairs):
    obj = dict(pairs)
    check(len(obj) == len(pairs))
    return obj


def validate(raw, owner="cabbird.special-dorm-outfit"):
    check(len(raw) <= LIMIT + 256)
    doc = json.loads(raw.decode("utf-8"), object_pairs_hook=unique)
    check(isinstance(doc, dict) and type(doc.get("schemaVersion")) is int
          and doc["schemaVersion"] == 2 and set(doc) == {"schemaVersion", "data"})
    data = doc.get("data")
    check(len(json.dumps(data, ensure_ascii=False, separators=(",", ":")).encode()) <= 64 * 1024)
    check(isinstance(data, dict))
    if owner == "cabbird.dorm-outfit":
        check(set(data) == {"enabled", "heroes"} and type(data["enabled"]) is bool)
        heroes = data["heroes"]
        check(isinstance(heroes, list) and len(heroes) <= 256)
        check(all(type(n) is int and -(2**31) <= n < 2**31 for n in heroes))
    elif owner == "cabbird.model-swap":
        check(set(data) == {"enabled", "sourceCategory", "sourceUnit", "targetUnit"})
        check(type(data["enabled"]) is bool)
        for key in ("sourceCategory", "sourceUnit", "targetUnit"):
            check(type(data[key]) is int and 0 <= data[key] < 2**31)
        check(data["sourceCategory"] <= 3)
    elif owner == "cabbird.parts-hide":
        check(set(data) <= {"profiles", "uvIslands", "categoryFilter"})
        check(type(data.get("uvIslands", False)) is bool)
        category = data.get("categoryFilter", -1)
        check(type(category) is int and -1 <= category <= 2)
        check(isinstance(data.get("profiles"), dict))
        for profile in data["profiles"].values():
            check(isinstance(profile, dict) and set(profile) == {"groups"})
            check(isinstance(profile["groups"], dict))
            check(all(type(flag) is bool for flag in profile["groups"].values()))
    else:
        check(owner == "cabbird.special-dorm-outfit")
        validate_special(data)


def validate_special(data):
    flags = {"enabled", "interfaceModels", "inertiaEnabled"}
    check(isinstance(data, dict) and data.keys() == flags | {"looks"})
    check(all(type(data[k]) is bool for k in flags))
    check(isinstance(data["looks"], dict))
    for look in data["looks"].values():
        check(isinstance(look, dict))
        for key, value in look.items():
            if key == "opacity":
                check(isinstance(value, list) and len(value) in (4, 5))
                check(all(type(n) in (int, float) and 0 <= n <= 100 for n in value))
            else:
                check(key in ("enabled", "skinTone", "shoes", "kimono") and type(value) is bool)


def exists(path):
    try:
        info = path.lstat()
    except FileNotFoundError:
        return False
    if info.st_file_attributes & stat.FILE_ATTRIBUTE_REPARSE_POINT:
        raise ValueError(f"Refusing reparse point: {path}")
    return True


def migrate(root, apply=False, owner="cabbird.special-dorm-outfit"):
    if os.name != "nt":
        raise OSError("Windows required for non-replacing rename")
    root = Path(os.path.abspath(root))
    base = root / "config" / "plugins"
    for folder in (*reversed(base.parents), base):
        if not exists(folder) or not folder.is_dir():
            raise ValueError(f"Missing configuration directory: {folder}")
    old = base / owner / LEGACY[owner]
    new = base / PRIMARY / LEGACY[owner]
    if not exists(old.parent) or not exists(old):
        return "No legacy settings"
    if exists(new.parent) and exists(new):
        return "Destination exists; no changes"
    with old.open("rb") as source:
        raw = source.read(LIMIT + 257)
    validate(raw, owner)
    if not apply:
        return "Valid legacy settings; dry run"
    new.parent.mkdir(exist_ok=True)
    exists(new.parent)
    with tempfile.NamedTemporaryFile(dir=new.parent, delete=False) as output:
        temp = Path(output.name)
        try:
            output.write(raw)
            output.flush()
            os.fsync(output.fileno())
            output.close()
            temp.rename(new)
        finally:
            output.close()
            temp.unlink(missing_ok=True)
    return "Imported appearance settings; original retained"


APPEARANCE_IDS = (PRIMARY, *LEGACY)


def inspect_settings(root):
    # Scan owners even when the old plugin is no longer installed. Validate
    # every candidate before any writes; a retry never overwrites a prior file.
    return {owner: migrate(root, owner=owner) for owner in LEGACY}


def inspect_packages(root):
    """Identify packages by manifest, including copies under renamed directories."""
    folder = Path(os.path.abspath(root)) / "plugins"
    for parent in (*reversed(folder.parents), folder):
        if not exists(parent) or not parent.is_dir():
            raise ValueError(f"Missing plugin directory: {parent}")
    found = {}
    for package in folder.iterdir():
        if not exists(package) or not package.is_dir():
            continue
        manifest = package / "manifest.json"
        if not exists(manifest):
            continue
        with manifest.open("rb") as stream:
            raw = stream.read(LIMIT + 1)
        if len(raw) > LIMIT:
            raise ValueError(f"Oversized manifest: {manifest}")
        doc = json.loads(raw.decode("utf-8-sig"), object_pairs_hook=unique)
        if not isinstance(doc, dict):
            raise ValueError(f"Invalid manifest: {manifest}")
        identity = doc.get("id")
        if identity not in APPEARANCE_IDS:
            continue
        if identity in found:
            raise ValueError(f"Duplicate {identity}: {found[identity][0]} and {package.name}")
        if identity == PRIMARY:
            entry = package / "plugin.dll"
            if doc.get("entry") != entry.name or not exists(entry) or not entry.is_file() or not entry.stat().st_size:
                raise ValueError(f"Missing or invalid appearance entry: {package.name}")
        found[identity] = (package.name, doc.get("version"))
    return found


def check_target(found):
    combined = found.get("cabbird.appearance-tools")
    if not combined or combined[1] != "1.3.0":
        raise ValueError("Expected Appearance Tools 1.3.0; no settings changed")
    present = sorted(set(LEGACY) & found.keys())
    if present:
        raise ValueError(f"Legacy and combined packages coexist ({', '.join(present)}); no settings changed")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path, help="Cabbird root with game and launcher closed")
    parser.add_argument("--apply", action="store_true")
    args = parser.parse_args()
    try:
        found = inspect_packages(args.root)
        for identity in APPEARANCE_IDS:
            name, version = found.get(identity, ("not installed", ""))
            print(f"{identity}: {name} {version}".rstrip())
        for owner, status in inspect_settings(args.root).items():
            print(f"{owner}: {status}")
        check_target(found)
        if args.apply:
            for owner in LEGACY:
                print(f"{owner}: {migrate(args.root, True, owner)}")
    except (OSError, ValueError) as error:
        parser.error(str(error))
