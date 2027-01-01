"""Build compact, language-independent comparison inputs from the website atlas.

Only confirmed public game-table facts are used. The two locale projections
are consistency checks on the same provider, never two independent votes.
"""
import hashlib
import json
from pathlib import Path

AXES = (
    ['生命', '攻击', '防御', '暴击率', '破韧值', '超限强度'],
    ['HP', '攻撃力', '防御力', '会心率', 'ブレイク値', 'EX強度'],
)


def atomic(file, value):
    text = json.dumps(value, ensure_ascii=False, separators=(',', ':'))
    temp = file.with_suffix('.part')
    temp.write_text(text, encoding='utf8')
    temp.replace(file)


def same(rows, fields):
    right = {row[0]: row for row in rows[1]}
    for row in rows[0]:
        if row[0] in right and all(row[i] == right[row[0]][i] for i in fields):
            yield row


def odds(value):
    entries = {}
    for pair in value.split('|'):
        key, weight = map(int, pair.split('#'))
        if key < 0 or weight <= 0 or key in entries:
            raise ValueError('Unsupported egg pool')
        entries[key] = weight
    return entries


def panels(doc):
    cast = [dict(doc['cast'][key][1]) for key in ('cn', 'jp')]
    gear = {row[0]: row[8] for row in same([game[4] for game in doc['library']['game']], [8])
            if 1 <= row[8] <= 5}
    plans = [dict(v[2]) for v in doc['growth']]
    heroes = {}
    teams = {}
    for rec in doc['tactics'][0][0]:
        if rec[:2] != [0, 'teams'] or len(rec[5]) != len(rec[6]):
            continue
        # Only the entries that unambiguously recommend a companion
        # for a single actor in that position are relevant here.
        for party, partners in zip(rec[5], rec[6]):
            if len(party) == 1 and partners:
                teams.setdefault(party[0], set()).update(about for about in partners if about > 0)
    for ident, left in cast[0].items():
        right = cast[1].get(ident)
        if not right or ident < 100000 or left[4] != right[4]:
            continue
        effects = {}
        localized = {s[0]: s for s in right[7]}
        for skill in left[7]:
            other = localized.get(skill[0])
            if other and len(skill[3]) == len(other[3]) and skill[3] == other[3] and len(skill[3]) > 1:
                effects[skill[0]] = len(skill[3])
        steps = {}
        public = {stage: items for _, stage, items in plans[1].get(ident, [])}
        for _, stage, items in plans[0].get(ident, []):
            if (public.get(stage) == items and len(items) == 5 and
                    [gear.get(e) for e in items] == [1, 2, 3, 4, 5]):
                steps[stage] = items
        heroes[ident] = dict(
            equipment=steps, skills=effects,
            primary=sorted(set(left[5]).intersection(right[5])),
            alternate=sorted(set(left[6]).intersection(right[6]) - set(left[5])),
            partners=sorted(teams.get(ident, [])))
    return dict(gear=gear, heroes=heroes)


def build(doc):
    pets = {}
    books = [dict(book[0]) for book in doc['growth']]
    for key, left in books[0].items():
        right = books[1].get(key)
        if not right or any(sorted(left[i]) != sorted(right[i]) for i in range(4)):
            continue
        priorities = [[AXES[j].index(x) for x in row[4] if x in AXES[j]]
                      for j, row in enumerate([left, right])]
        if priorities[0] != priorities[1] or len(priorities[0]) != len(left[4]):
            continue
        pets[key] = dict(core=priorities[0], recommended=left[0], innate=left[1],
                         flash=left[2], careers=left[3])
    data = doc['library']['game']
    factors = {row[0]: [row[6], row[9]] for row in same([r[2] for r in data], [6, 9])}
    talents = {row[0]: [row[7], row[8], row[6]] for row in same([r[1] for r in data], [6, 7, 8])}
    eggs = {}
    for row in same([r[1] for r in doc['library']['incubation']], range(1, 6)):
        try:
            possible = sorted(odds(row[3]))
            pools = [odds(s) for _, s in row[5]]
            if not pools or min(possible) < 1 or max(possible) > 12:
                continue
            # Multiple pools and fixed injections need separate conditions.
            # Never spread them uniformly or combine their denominators.
            weights = pools[0] if len(pools) == 1 and not row[4] else {}
            ids = set().union(*pools)
            if row[4]:
                ids.update(odds(row[4]))
            eggs[row[0]] = dict(affixes=possible, weights=weights, species=sorted(ids))
        except (TypeError, ValueError):
            continue
    names = {r[1]: r[0] for r in data[0][4]}
    setups = {}
    for record in doc['tactics'][0][0]:
        if record[:2] != [1, 'builds'] or len(record[5][0]) != 1:
            continue
        weapon = names.get(record[8][-1])
        if weapon:
            setups.setdefault(record[5][0][0], set()).add(weapon)
    weapons = {key: sorted(ids) for key, ids in setups.items()}
    # Keep the equipment index distinct from the soul essence index.
    souls = {k: info[4] for k, info in doc['cast']['cn'][1] if k < 100000}
    result = dict(pets=pets, factors=factors, talents=talents, eggs=eggs, weapons=weapons, souls=souls, **panels(doc))
    if len(pets) < 100 or len(eggs) < 20 or len(factors) < 100:
        raise ValueError('No established public reference')
    digest = hashlib.sha256(json.dumps(result, sort_keys=True).encode()).hexdigest()
    result['revision'] = digest[:16]
    return result


if __name__ == '__main__':
    import sys
    source, destination = map(Path, sys.argv[1:])
    rulebook = build(json.loads(source.read_bytes()))
    print({k: len(v) for k, v in rulebook.items() if isinstance(v, dict)})
    atomic(destination, rulebook)
