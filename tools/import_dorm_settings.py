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


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path, help="Cabbird root with game and launcher closed")
    parser.add_argument("--apply", action="store_true")
    args = parser.parse_args()
    try:
        print(migrate(args.root, args.apply))
    except (OSError, ValueError) as error:
        parser.error(str(error))
