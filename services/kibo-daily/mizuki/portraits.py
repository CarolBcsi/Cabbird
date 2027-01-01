"""Cache the existing atlas's game UI assets for offline private cards.

Inputs are public atlas projections only. Preheating is independent of
a player's saved characters and is never triggered by a private request.
"""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from time import sleep
from sync import download, verified_image
import argparse
import json
import re

BASE = 'https://promilia.ennead.cc/images/ui/'


def inventory(doc):
    items = {}
    rows = (Path(__file__).resolve().parent.parent / 'web/atlas_heroes_data.hpp').read_text(encoding='utf8')
    for key, art, icon in re.findall(r'[{]([0-9]+),"[^"]*","[^"]*","[^"]*","[^"]*","([0-9_]+)",(true|false)[}]', rows):
        number = int(key)
        source = ('texture/herol/tex_icon_hero_l_grade_' if number in (199001, 199002)
                  else 'texture/herol/tex_icon_hero_l_' if number >= 100000
                  else 'icon/soulessenceb/tex_icon_soulessenceb_' if icon == 'true'
                  else 'texture/soulessence/soulessencegacham/tex_icon_soulessence_gacha_')
        items[number] = BASE + source + art + '.webp'
    for row in doc['library']['game'][0][4]:
        if re.fullmatch(r'/images/ui/icon/equipmentitem/[a-zA-Z0-9_]+[.]webp', row[3] or ''):
            items[row[0]] = BASE + row[3].split('/images/ui/')[1]
    for key, _ in doc['pets']['cn'][1]:
        if type(key) is int and 100000 <= key <= 999999 and key not in items:
            items[key] = BASE + 'icon/pet/tex_icon_pet_' + str(key) + '.webp'
    return items


def cache(doc, dest, force=False):
    dest.mkdir(exist_ok=True, parents=True)
    index = dest / 'sources.json'
    previous = json.loads(index.read_text('utf8')) if index.is_file() else {}
    items = inventory(doc)

    def fetch(entry):
        key, url = entry
        path = dest / (str(key) + '.webp')
        try:
            if not force and path.is_file() and previous.get(str(key), url) == url:
                verified_image(path.name, path.read_bytes())
                return key, url
            sleep(.35)
            raw = download(url, limit=2_000_000)
            verified_image(path.name, raw)
            tmp = path.with_suffix('.part')
            tmp.write_bytes(raw)
            tmp.replace(path)
            return key, url
        except Exception:
            return key, previous.get(str(key))

    with ThreadPoolExecutor(max_workers=3) as group:
        loaded = {}
        for i, (key, url) in enumerate(group.map(fetch, items.items()), 1):
            if url:
                loaded[key] = url
            if i % 50 == 0:
                print(i, '/', len(items), 'verified', len(loaded), flush=True)
    stage = index.with_suffix('.part')
    stage.write_text(json.dumps(loaded, sort_keys=True), encoding='utf8')
    stage.replace(index)
    print('Game portraits', len(loaded), '/', len(items), 'missing', sorted(items.keys()-loaded.keys())[:15])


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('catalog', type=Path)
    parser.add_argument('dest', type=Path)
    parser.add_argument('--force', action='store_true')
    args = parser.parse_args()
    cache(json.loads(args.catalog.read_bytes()), args.dest, args.force)
