"""Import legacy AutoMill and Capture preferences into an installed Cabbird package on Windows."""

import argparse
import json
from pathlib import Path

# Use the same reparse checks and non-replacing Windows rename as the appearance importer.
if __package__:
    from .import_dorm_settings import config_base, config_directory_exists, exists, publish
else:
    from import_dorm_settings import config_base, config_directory_exists, exists, publish

LIMIT = 64 * 1024


def require(ok, key):
    if not ok:
        raise ValueError(f"Invalid or unsupported setting {key!r}")


def unique(pairs):
    obj = dict(pairs)
    require(len(obj) == len(pairs), "duplicate key")
    return obj


def integer(value, low, high):
    return type(value) is int and low <= value <= high


def number(value, low, high):
    return type(value) in (int, float) and low <= value <= high


def array(value, limit, valid):
    return isinstance(value, list) and len(value) <= limit and all(map(valid, value))


def string(value, limit, minimum=0):
    return isinstance(value, str) and "\0" not in value and minimum <= len(value.encode()) <= limit


def validate(data, flags, integers, numbers, lists, strings=None):
    strings = strings or {}
    require(data.keys() == set(flags.split()) | integers.keys() | numbers.keys() | lists.keys() | strings.keys(),
            "field list")
    for key in flags.split():
        require(integer(data[key], 0, 1), key)
    for key, bounds in integers.items():
        require(integer(data[key], *bounds), key)
    for key, bounds in numbers.items():
        require(number(data[key], *bounds), key)
    for key, (limit, valid) in lists.items():
        require(array(data[key], limit, valid), key)
    for key, limit in strings.items():
        require(string(data[key], limit), key)


def mill(data):
    def item(crop):
        return integer(crop, 1, 99999999)

    def order(row):
        return (isinstance(row, dict) and row.keys() == {"crop", "units"} and
                item(row["crop"]) and integer(row["units"], 1, 100000))

    validate(data, "mode listMode autoCollect keepWatching", {"reserve": (0, 100000)},
             {"interval": (1, 30), "confirmWait": (2, 30)}, {"listed": (256, item), "queue": (256, order)})
    # Preferences only. Never synthesize a running mill or write a resume file.
    return data


def spot(row):
    return (isinstance(row, dict) and row.keys() == {"scene", "x", "y", "z"} and
            integer(row["scene"], 0, 2147483647) and
            all(number(row[axis], -1000000, 1000000) for axis in ("x", "y", "z")))


def capture(data):
    # Both historical builds used version 0.4.3. Their persisted field sets differ.
    classic = "craftBelow" in data
    flags = ("purpose weakenBoss allowUnknown skipAir skipBoss pointOnce livePoints killNonSpecial "
             "killDexFull mapUnfilled requireCatchable muteToasts killOthers killSkipUnfilled skipSpecial "
             "killOnFull resumeTimer routeLine routeTargets routeAction releaseWeak")
    integers = dict(mode=(0, 6), waitSeconds=(1, 30), ball=(0, 99999999), allowedBalls=(0, 1023),
                    killHits=(1, 64 if classic else 10), captureLimit=(0, 9999), respawnSeconds=(0, 7200),
                    spotSettleSeconds=(2, 60), spotRadius=(5, 500), routeMode=(0, 2), routeFamily=(-1, 100000),
                    routeElement=(0, 9), routeKinds=(1, 15))
    numbers = dict(radius=(5, 120), hpPercent=(5, 60), tpDelay=(0, 15), capDelay=(0, 60), killRadius=(5, 60))
    names = (40, lambda name: string(name, 64, 1))
    lists = dict(targets=names, killTargets=names, spots=(500, spot),
                 routeFamilies=(64, lambda family: integer(family, 0, 100000)))
    strings = {}
    if classic:
        flags += " hideDamageText craftAuto"
        numbers.update(spotLandSeconds=(0, 15), scanBudgetMs=(0.5, 10), scanGapSeconds=(0, 5))
        integers.update(craftItem=(1, 99999999), craftBelow=(1, 9999))
    else:
        flags += (" autoEnter autoRelease autoCraft idleMine verifyCapture spotBatch groupKill upkeepPreview "
                  "addToKill skipSpecialTypes")
        numbers.update(mapRadius=(5, 120), dexRadius=(5, 120), spotKillRadius=(5, 120), spotStagger=(0.1, 10))
        integers.update(idleMineReturn=(5, 120), releaseThreshold=(0, 600), craftThreshold=(0, 999999),
                        dexLimit=(1, 20), spotAttempts=(1, 100), craftCard=(-1, 9), specialMask=(0, 31),
                        mapWait=(1, 30), dexWait=(1, 30), spotKillHits=(1, 10), catalogPetId=(0, 2147483647))
        lists.update(waitPoints=(500, spot))
        strings.update(releaseCommand=512, craftCommand=512, releaseTalents=32, targetFilter=63,
                       routeFilter=63, ballList=512)
    validate(data, flags, integers, numbers, lists, strings)
    require(data["mode"] in ((0, 1, 2, 5, 6) if classic else (0, 1, 2, 4, 5, 6)), "mode")
    if classic:
        require(data["craftItem"] in (1000001, 1000002, 1000007), "craftItem")
    # The RouteCapture reader maps both old formats. Keep the same input as
    # an in-place azur.route-capture -> sakuya.route-capture directory rename.
    return data


PLUGINS = {
    "AutoMill": ("azur.auto-mill", "auto-mill-settings", "HomeAutomation",
                 "cabbird.home-automation", "home-automation-mill", mill),
    "Capture": ("azur.capture", "capture-settings", "RouteCapture",
                "sakuya.route-capture", "route-capture-settings", capture),
}


def read_json(path):
    with path.open("rb") as stream:
        raw = stream.read(LIMIT + 257)
    require(len(raw) <= LIMIT + 256, path.name)
    doc = json.loads(raw.decode("utf-8-sig"), object_pairs_hook=unique)
    require(isinstance(doc, dict), path.name)
    return doc


def has_file(path):
    if not config_directory_exists(path.parent) or not exists(path):
        return False
    require(path.is_file(), path.name)
    return True


def prepare(root, source_root=None, plugins=PLUGINS):
    base = config_base(root)
    source = config_base(source_root) if source_root is not None else base
    statuses, pending = {}, {}
    for name in plugins:
        old_id, old_key, package, owner, key, convert = PLUGINS[name]
        original = source / old_id / f"config-{old_key}.json"
        target = base / owner / f"config-{key}.json"
        if not has_file(original):
            statuses[name] = "No legacy settings"
            continue
        if has_file(target):
            statuses[name] = "Kept existing destination"
            continue
        if name == "AutoMill":
            resume = target.with_name("config-home-automation-mill-resume.json")
            if has_file(resume):
                state = read_json(resume).get("data")
                require(isinstance(state, dict) and integer(state.get("running"), 0, 1), resume.name)
                if state["running"]:
                    statuses[name] = "Kept pending mill run"
                    continue
        if name == "Capture" and any(has_file(folder / "azur.route-capture" / target.name)
                                     for folder in {source, base}):
            statuses[name] = "Kept separate RouteCapture settings for the documented ID rename"
            continue
        folder = base.parent.parent / "plugins" / package
        require(config_directory_exists(folder.parent) and config_directory_exists(folder), package)
        manifest = folder / "manifest.json"
        require(has_file(manifest), package)
        meta = read_json(manifest)
        require(meta.get("id") == owner and meta.get("entry") == "plugin.dll" and
                has_file(folder / "plugin.dll") and (folder / "plugin.dll").stat().st_size > 0, package)
        if name == "Capture":
            # Older builds can interpret a native per-run release as an external command.
            require(meta.get("version") in ("0.4.9", "0.4.10"), "RouteCapture 0.4.9 or 0.4.10 required")
        doc = read_json(original)
        require(doc.keys() == {"schemaVersion", "data"} and integer(doc["schemaVersion"], 2, 2)
                and isinstance(doc["data"], dict), original.name)
        data = convert(doc["data"])
        encoded = json.dumps(data, ensure_ascii=False, separators=(",", ":"), allow_nan=False).encode()
        require(len(encoded) <= LIMIT, original.name)
        pending[name] = target, b'{"schemaVersion":2,"data":' + encoded + b'}\n'
        statuses[name] = "Valid settings, dry run"
        if data.get("releaseCommand") or data.get("craftCommand"):
            statuses[name] += " (retains inactive external command preferences)"
    return statuses, pending


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path, help="Installed Cabbird root containing plugins and config")
    parser.add_argument("--source-root", type=Path, help="Read the old settings from another Cabbird root")
    parser.add_argument("--plugin", choices=PLUGINS, help="Import one plugin only (default both)")
    parser.add_argument("--apply", action="store_true", help="Create missing settings only while Cabbird is closed")
    args = parser.parse_args()
    try:
        statuses, pending = prepare(args.root, args.source_root, [args.plugin] if args.plugin else PLUGINS)
        for name, status in statuses.items():
            if args.apply and name in pending:
                publish(*pending[name])
                status = status.replace("Valid settings, dry run", "Imported, original retained")
            print(f"{name} {status}")
    except (OSError, ValueError, RecursionError) as error:
        parser.error(str(error))
