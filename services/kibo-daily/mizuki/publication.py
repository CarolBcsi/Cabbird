"""Materialize a reproducible public reference and the pinned game artwork.

No local player data or deployment credentials are accepted here. The
running service will promote a newer reference only as a complete set.
"""
from argparse import ArgumentParser
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
from pathlib import Path
import re
from time import sleep
from portraits import BASE
from rulebook import atomic, versioned
from sync import ART, download, verified_image

CONTENT = Path(__file__).resolve().with_name('content')
LANGS = ['zh-CN', 'zh-TW', 'ja-JP', 'en-US']


def entries(name):
    def keys(pairs):
        return {int(k) if k.isdigit() else k: v for k, v in pairs}
    for line in (CONTENT / (name+'.jsonl')).read_text('utf8').splitlines():
        yield json.loads(line, object_pairs_hook=keys)


def reference(game):
    game.mkdir(exist_ok=True, parents=True)
    labels = {lang: {} for lang in LANGS}
    for key, *values in entries('names'):
        if type(key) is not int or key < 1 or len(values) != len(LANGS):
            raise ValueError('Unexpected game identifier')
        for lang, label in zip(LANGS, values):
            if label is not None:
                if not isinstance(label, str) or not label or key in labels[lang]:
                    raise ValueError('Ambiguous label')
                labels[lang][key] = label
    for lang, names in labels.items():
        atomic(game / ('names-'+lang+'.json'), names)
    encounters={'stage':{},'enemy':{}}
    for group, ident, row in entries('encounters'):
        if (group not in encounters or type(ident) is not int or ident<1 or
            ident in encounters[group] or len(row)!=(7 if group=='stage' else 4) or not row[3]):
            raise ValueError('Invalid public stage')
        encounters[group][ident]=row
    atomic(game/'encounters.json',encounters)
    rules = {}
    for group, ident, data in entries('comparison'):
        table = rules.setdefault(group, {})
        if int(ident) in table:
            raise ValueError('Duplicate comparison')
        table[int(ident)] = data
    # Optional illustration and equipment facts have no effect on scores
    # or on the rules revision. They are read only on a detailed preview.
    profiles = {}
    for kind, ident, data in entries('sheets'):
        table = profiles.setdefault(kind, {})
        if type(ident) is not int or ident < 0 or ident in table:
            raise ValueError('Unexpected panel key')
        table[ident] = data
    profiles['talentLevels'] = {key: value[2] for key, value in rules['talents'].items()}
    profiles['factorRanks'] = {key: value[0] for key, value in rules['factors'].items()}
    atomic(game / 'sheets.json', profiles)
    versioned(rules)
    atomic(game / 'rulebook.json', rules)
    print('Published comparison', rules['revision'], *(len(x) for x in labels.values()), flush=True)


def pictures(game, store):
    store.mkdir(exist_ok=True, parents=True)
    portraits = game / 'portraits'
    portraits.mkdir(exist_ok=True, parents=True)
    listing = {}
    tasks = []
    for key, path, digest in entries('portraits'):
        if type(key) is not int or key < 1 or key in listing or not re.fullmatch(r'[a-zA-Z0-9_/]+\.webp', path):
            raise ValueError('Unexpected game art key')
        listing[key] = BASE + path
        tasks.append((portraits/(str(key)+'.webp'), BASE + path, digest))
    # BSCommon sprites, original transparent PNGs from the public game
    # wiki. Pin both paths and bytes, with no remote URL in a private view.
    for key, url, digest in entries('attributes'):
        if (type(key) is not int or not 8100000 < key < 8101000 or key in listing or
                not re.fullmatch(r'https://patchwiki[.]biligame[.]com/images/ap/[0-9a-f]/[0-9a-f]{2}/[a-z0-9]+[.]png',url)):
            raise ValueError('Invalid game attribute')
        tasks.append((portraits/(str(key)+'.png'),url,digest))
    covers = {}
    for name, digest in entries('covers'):
        covers[name] = dict(sha256=digest, url=ART[name])
        tasks.append((game/name, ART[name], digest))
    if set(covers) != set(ART):
        raise ValueError('Missing game cover')

    def fetch(item):
        path, url, digest = item
        if not re.fullmatch('[a-f0-9]{64}', digest):
            raise ValueError('Unexpected game art fingerprint')
        cached = store/digest
        for source in (path, cached, None):
            if source is None:
                sleep(.3)
                raw = download(url)
            elif source.is_file() and not source.is_symlink():
                raw = source.read_bytes()
            else:
                continue
            if sha256(raw).hexdigest() == digest:
                verified_image(path.name, raw)
                if source != path:
                    path.write_bytes(raw)
                if source != cached:
                    cached.write_bytes(raw)
                return
        raise ValueError('Check updated game artwork '+path.name)
    with ThreadPoolExecutor(4) as executor:
        jobs = [(task[0].name, executor.submit(fetch, task)) for task in tasks]
        missed = []
        for pos, (name, future) in enumerate(jobs, 1):
            try:
                future.result()
            except Exception as err:
                missed.append((name, type(err).__name__))
            if not pos % 100:
                print('Checked', pos, 'of', len(jobs), flush=True)
    if missed:
        raise ValueError(('Art update needs review', len(missed), missed[:5]))
    for name, meta in covers.items():
        meta['size'] = (game/name).stat().st_size
    atomic(game/'manifest.json', covers)
    atomic(portraits/'sources.json', listing)
    print('Verified', len(tasks), 'game images')


if __name__ == '__main__':
    cli = ArgumentParser()
    cli.add_argument('publication', type=Path)
    cli.add_argument('store', type=Path)
    args = cli.parse_args()
    reference(args.publication/'game')
    pictures(args.publication/'game', args.store)
