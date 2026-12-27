"""Copy the five standalone plugins' preferences into Appearance Suite on Windows."""
import argparse
import json
import os
from pathlib import Path
import stat
import tempfile

NAME = "config-special-dorm-outfit-settings.json"
LIMIT = 1024 * 1024
SUITE = "carolbicsi.appearance-suite"
PRIMARY = "cabbird.appearance-tools"
PRIMARY_NAME = "config-appearance-settings-v1.json"
LEGACY = {
    PRIMARY: PRIMARY_NAME,
    "cabbird.special-dorm-outfit": NAME,
    "cabbird.dorm-outfit": "config-dorm-outfit-settings.json",
    "cabbird.model-swap": "config-model-swap-categories-settings.json",
    "cabbird.parts-hide": "config-parts-hide-settings.json",
}
APPEARANCE_IDS = (SUITE, *LEGACY)


def check(condition):
    if not condition:
        raise ValueError("Unsupported appearance settings; original retained")


def unique(pairs):
    obj = dict(pairs)
    check(len(obj) == len(pairs))
    return obj


def validate(raw, owner="cabbird.special-dorm-outfit"):
    check(len(raw) <= LIMIT + 256)
    doc = json.loads(raw.decode("utf-8-sig"), object_pairs_hook=unique)
    check(isinstance(doc, dict) and type(doc.get("schemaVersion")) is int
          and set(doc) == {"schemaVersion", "data"})
    data = doc["data"]
    check(isinstance(data, dict))
    size = len(json.dumps(data, ensure_ascii=False, separators=(",", ":"), allow_nan=False).encode())
    if owner == PRIMARY:
        check(size <= LIMIT)
        validate_primary(data, doc["schemaVersion"])
        return
    # The four ConfigStore readers accept a smaller document than the host.
    check(doc["schemaVersion"] == 2 and size <= 64 * 1024)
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


def validate_primary(data, version):
    # Match appearance_settings.hpp::Decode. Leave old slots and records intact
    # for the native version conversion, and never follow the file preference.
    check(version in (1, 2, 3) and set(data) == {"values", "records", "file"})
    check(isinstance(data["file"], str) and 0 < len(data["file"].encode()) < 128
          and "\0" not in data["file"])
    check(isinstance(data["records"], str) and len(data["records"].encode()) <= 524288)
    values = data["values"]
    check(isinstance(values, list) and len(values) == (10 if version == 2 else 11))
    limits = [(0, 1)] * len(values)
    limits[5] = (1, 100)
    if version == 1:
        limits[6:9] = [(0, 6)] * 3
    else:
        limits[6:8] = [(1, 12), (0, 6)]
    for value, (low, high) in zip(values, limits):
        check(type(value) is int and low <= value <= high)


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


def config_directory_exists(folder):
    if not exists(folder):
        return False
    if not folder.is_dir():
        raise ValueError(f"Not a configuration directory: {folder}")
    return True


def config_base(root):
    if os.name != "nt":
        raise OSError("Windows required for non-replacing rename")
    root = Path(os.path.abspath(root))
    base = root / "config" / "plugins"
    for folder in (*reversed(base.parents), base):
        if not config_directory_exists(folder):
            if folder in (base.parent, base):
                break  # A clean install has no configuration tree yet.
            raise ValueError(f"Missing configuration directory: {folder}")
    return base


def prepare_settings(root, source_root=None, owners=None):
    """Validate all inputs before publishing any of the exact bytes checked."""
    base = config_base(root)
    source = config_base(source_root) if source_root is not None else base
    target = base / SUITE
    if owners is None:
        owners = LEGACY
    has_destination = config_directory_exists(target)
    statuses, pending = {}, {}
    for owner in owners:
        name = LEGACY[owner]
        old, new = source / owner / name, target / name
        if not config_directory_exists(old.parent) or not exists(old):
            statuses[owner] = "No legacy settings"
            continue
        if has_destination and exists(new):
            if not new.is_file():
                raise ValueError(f"Not a settings file: {new}")
            statuses[owner] = "Destination exists; no changes"
            continue
        with old.open("rb") as stream:
            raw = stream.read(LIMIT + 257)
        try:
            validate(raw, owner)
        except ValueError as error:
            raise ValueError(f"{owner}: {error}") from error
        statuses[owner] = "Valid legacy settings; dry run"
        pending[owner] = (new, raw)
    return statuses, pending


def publish(new, raw):
    new.parent.mkdir(parents=True, exist_ok=True)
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


def migrate(root, apply=False, owner="cabbird.special-dorm-outfit"):
    if apply:
        check_target(inspect_packages(root))
    statuses, pending = prepare_settings(root, owners=(owner,))
    if apply and owner in pending:
        return publish(*pending[owner])
    return statuses[owner]


def inspect_settings(root, source_root=None):
    return prepare_settings(root, source_root)[0]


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
        entry = package / "plugin.dll"
        if doc.get("entry") != entry.name or not exists(entry) or not entry.is_file() or not entry.stat().st_size:
            raise ValueError(f"Missing or invalid appearance entry: {package.name}")
        found[identity] = (package.name, doc.get("version"), doc.get("conflicts"))
    return found


def check_target(found):
    combined = found.get(SUITE)
    if not combined or combined[1] not in ("1.3.0", "1.3.1", "1.3.2", "1.4.0"):
        raise ValueError("Expected Appearance Suite 1.3.0, 1.3.1, 1.3.2 or 1.4.0. No settings changed")
    conflicts = combined[2] if len(combined) > 2 else None
    if (not isinstance(conflicts, list) or len(conflicts) != len(LEGACY)
            or any(owner not in conflicts for owner in LEGACY)):
        raise ValueError("Appearance Suite conflicts must list all five original IDs exactly once; no settings changed")
    missing = [owner for owner in LEGACY if owner not in found]
    if missing and combined[1] not in ("1.3.2", "1.4.0"):
        raise ValueError(f"Missing standalone packages: {', '.join(missing)}; no settings changed")
    # Older combined drafts used the standalone main ID with version 1.3.0.
    if PRIMARY in found and found[PRIMARY][1] != "1.1.3":
        raise ValueError("Expected standalone Appearance Tools 1.1.3; no settings changed")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path, help="Cabbird root with Appearance Suite installed; close game and launcher")
    parser.add_argument("--source-root", type=Path,
                        help="Read the five original config domains from another Cabbird root (default: same root)")
    parser.add_argument("--apply", action="store_true", help="Create missing files only; default is a dry run")
    args = parser.parse_args()
    try:
        found = inspect_packages(args.root)
        for identity in APPEARANCE_IDS:
            name, version, _ = found.get(identity, ("not installed", "", None))
            print(f"{identity}: {name} {version}".rstrip())
        statuses, pending = prepare_settings(args.root, args.source_root)
        for owner, status in statuses.items():
            if not args.apply or owner not in pending:
                print(f"{owner}: {status}")
        check_target(found)
        if args.apply:
            for owner, (new, raw) in pending.items():
                print(f"{owner}: {publish(new, raw)}")
    except (OSError, ValueError) as error:
        parser.error(str(error))
