"""Offline Windows import of legacy dorm display preferences, never account state."""
import argparse
import json
import os
from pathlib import Path
import stat
import tempfile

NAME = "config-special-dorm-outfit-settings.json"
LIMIT = 1024 * 1024


def check(condition):
    if not condition:
        raise ValueError("Unsupported dorm settings; original retained")


def unique(pairs):
    obj = dict(pairs)
    check(len(obj) == len(pairs))
    return obj


def validate(raw):
    check(len(raw) <= LIMIT + 256)
    doc = json.loads(raw.decode("utf-8"), object_pairs_hook=unique)
    check(isinstance(doc, dict) and type(doc.get("schemaVersion")) is int
          and doc["schemaVersion"] == 2 and set(doc) == {"schemaVersion", "data"})
    data = doc.get("data")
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
    check(len(json.dumps(data, ensure_ascii=False, separators=(",", ":")).encode()) <= 64 * 1024)


def exists(path):
    try:
        info = path.lstat()
    except FileNotFoundError:
        return False
    if info.st_file_attributes & stat.FILE_ATTRIBUTE_REPARSE_POINT:
        raise ValueError(f"Refusing reparse point: {path}")
    return True


def migrate(root, apply=False):
    if os.name != "nt":
        raise OSError("Windows required for non-replacing rename")
    root = Path(os.path.abspath(root))
    base = root / "config" / "plugins"
    for folder in (*reversed(base.parents), base):
        if not exists(folder) or not folder.is_dir():
            raise ValueError(f"Missing configuration directory: {folder}")
    old = base / "cabbird.special-dorm-outfit" / NAME
    new = base / "cabbird.appearance-tools" / NAME
    if not exists(old.parent) or not exists(old):
        return "No legacy settings"
    if exists(new.parent) and exists(new):
        return "Destination exists; no changes"
    with old.open("rb") as source:
        raw = source.read(LIMIT + 257)
    validate(raw)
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
    return "Imported dorm settings; original retained"


APPEARANCE_IDS = (
    "cabbird.appearance-tools", "cabbird.special-dorm-outfit",
    "cabbird.dorm-outfit", "cabbird.model-swap", "cabbird.parts-hide",
)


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
        found[identity] = (package.name, doc.get("version"))
    return found


def check_target(found):
    combined = found.get("cabbird.appearance-tools")
    if not combined or combined[1] != "1.2.0+combined":
        raise ValueError("Expected Appearance Tools 1.2.0+combined; no settings changed")
    if "cabbird.special-dorm-outfit" in found:
        raise ValueError("Legacy and combined packages coexist; no settings changed")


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
        if args.apply:
            check_target(found)
        print(migrate(args.root, args.apply))
        if not args.apply:
            check_target(found)
    except (OSError, ValueError) as error:
        parser.error(str(error))
