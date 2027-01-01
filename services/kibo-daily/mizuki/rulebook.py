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


def memory_recipes(doc):
    """Use agreed production recipes, never infer a cost from drop counts."""
    volumes = doc.get("lifeGuide", [])
    if len(volumes) != 2:
        return {}
    def known(volume):
        result = {}
        for key, output, seconds, costs, choices, extra, variations in volume[4]:
            if key[0] != 6 or key[1] not in (1810001, 1810002, 1810003):
                continue
            if choices or extra or variations or not costs or key[1] in result:
                result[key[1]] = None
                continue
            if not all(type(v) is int and v > 0 for v in (output, seconds)):
                continue
            parts = dict(costs)
            if len(costs) != len(parts) or not all(
                    type(i) is int and 0 < i < 2**31 and type(n) is int and 0 < n <= 100000
                    for i, n in parts.items()):
                continue
            result[key[1]] = dict(output=output, seconds=seconds, costs=sorted(parts.items()))
        return result
    cn, jp = map(known, volumes)
    return {k: v for k, v in cn.items() if v and jp.get(k) == v}


# Source pairs are exact keys from two localized catalogue views. A
# 15-point flat stat and 15% must never be merged into one comparison.
GEAR_NAMES = (
    ('Attack', '攻撃'), ('CRIT DMG', '会心ダメージ'), ('CRIT Rate', '会心率'),
    ('EX CRIT Rate', 'EX会心率'), ('EX Power', 'EX強度'),
    ('Energy Recovery Amp', 'エネルギー回復増幅'),
)
ELEMENTS = ('Non-elemental', 'Fire', 'Wind', 'Earth', 'Wood', 'Ice', 'Water', 'Lightning', 'Light', 'Dark')
GEAR_NAMES += tuple((key + ' DMG Amp', jp + '属性ダメージ増幅')
                    for key, jp in zip(ELEMENTS, '無火風地木氷水雷光闇'))


GEAR_NAMES += (('HP', 'HP'), ('DEF', '防御'), ('Break Value', 'ブレイク値'),
               ('Cooldown Reduction', 'クールタイム短縮'), ('Healing Bonus Up', '回復効果増加'))


def paired_weapon(left, right):
    import re
    a, b = (v.split(' · ') for v in (left, right))
    if not a or len(a) != len(b):
        return []
    result = []
    for one, two in zip(a, b):
        label, _, value = one.rpartition(' ')
        other, _, check = two.rpartition(' ')
        if (label, other) not in GEAR_NAMES or value != check:
            return []
        if re.fullmatch(r'[1-9]\d{0,2},\d{3}', value):
            value = value.replace(',', '')
        if not re.fullmatch(r'\d{1,6}(?:\.\d{1,4})?%?', value):
            return []
        result.append([GEAR_NAMES.index((label, other)), value])
    return result


def fitting(doc, profiles):
    """Keep factual catalogue rows apart from a player's measured panel."""
    weapons, armor, sets, families = {}, {}, {}, {}
    first, second = doc['library']['guide']
    # Set ids are independent of translated names. No inference from icons or
    # digit prefixes. A missing match does not establish an empty set.
    cngear, jpgear = ({r[0]: r for r in game[4]} for game in doc['library']['game'])
    by_family = {}
    for key, row in cngear.items():
        peer = jpgear.get(key)
        if (not peer or key not in profiles['gear'] or row[7:9] != peer[7:9] or
                not isinstance(row[7], int) or row[7] < 0 or row[8] not in (2, 3, 4, 5)):
            continue
        family = row[7]
        if family and (not row[2] or not peer[2]):
            continue
        sets[key] = family
        if family:
            by_family.setdefault(family, set()).add((row[2], peer[2]))
    families = {k: list(next(iter(v))) for k, v in by_family.items() if len(v) == 1}
    sets = {k: v for k, v in sets.items() if v == 0 or v in families}
    # Traditional wiki supplies a localized "slot ・ family" value by id.
    traditional = {}
    for row in doc['library']['wiki'][1][4] or []:
        family = sets.get(row[0])
        if family and isinstance(row[2], str) and '・' in row[2]:
            label = row[2].rpartition('・')[-1].strip()
            if 0 < len(label) <= 32:
                traditional.setdefault(family, set()).add(label)
    for key, labels in traditional.items():
        if len(labels) == 1:
            families[key].append(next(iter(labels)))
    jp = {r[0]: r for r in second[4] or []}
    for r in first[4] or []:
        key = r[0]
        if key in jp and key in profiles['gear']:
            facts = paired_weapon(r[5], jp[key][5])
            if facts:
                (weapons if profiles['gear'][key] == 1 else armor)[key] = facts
    cast = [dict(doc['cast'][k][1]) for k in ('cn', 'jp')]
    cn, jp = doc['battles']
    roles, partners, spirits = {}, {}, {}
    for group, mapping in [(4, roles), (5, partners)]:
        other = dict(jp[group])
        for ident, row in cn[group]:
            if row == other.get(ident):
                job, weapon, cost, elements, tags, _ = row
                mapping[ident] = dict(job=job, weapon=weapon, cost=cost, elements=elements, roles=tags)
    jobs = dict(jp[6])
    for ident, job in cn[6]:
        if jobs.get(ident) != job:
            continue
        data = dict(job=job)
        spirits[ident] = data
        source, other = (v.get(ident) for v in cast)
        if not source or not other or len(source[7]) != 1 or len(other[7]) != 1:
            continue
        original, localized = source[7][0], other[7][0]
        # Display documented levels; a live star is not an array index.
        if (original[0] == localized[0] and original[3] == localized[3] and original[3]
                and len(original[3]) <= 10 and all(isinstance(x, str) and 0 < len(x) < 60 for x in original[3])):
            data.update(attribute=[original[2], localized[2]], levels=original[3])
    return dict(weaponValues=weapons, armorValues=armor, gearSets=sets, gearFamilies=families,
                actorInfo=roles, petInfo=partners, animaInfo=spirits)


def comparison_notes(data, factors, talents):
    """Index only effects read from the public guides; no inferred uptime."""
    notes = {}
    for slot, catalog in ((2, factors), (1, talents)):
        ja = {r[0]: r for r in data[1][slot]}
        for row in data[0][slot]:
            ident = row[0]
            if ident not in catalog or ident not in ja:
                continue
            jp = ja[ident]
            cn = row[5].strip()
            if not cn or not jp[5].strip() or max(len(cn), len(jp[5])) > 500:
                continue
            note = dict(text=[cn, jp[5].strip()])
            if slot == 2:
                flags = {
                    'self': ('自身',), 'ally': ('友方',), 'partner': ('搭档',),
                    'target': ('敌方',), 'boss': ('首领',),
                    'weather': ('天气',), 'skill': ('施放', '释放', '奇波技能', '奇波特技'),
                    'mark': ('获得印记',), 'chance': ('概率',),
                    'exclusive': ('不可叠加', '不能叠加', '无法叠加', '不重复生效'),
                    'condition': ('生命值达', '生命值高于', '生命值低于', '持续', '每秒', '层'),
                    'tradeoff': ('自身移动速度降低', '防御力降低', '特技伤害降低', '自身攻击力降低'),
                }
                note['flags'] = [k for k, words in flags.items() if any(w in cn for w in words)]
                if '敌方' in cn and 'tradeoff' in note['flags'] and '自身' not in cn:
                    note['flags'].remove('tradeoff')
                if any(element+'属性' in cn for element in '火水冰雷风地木光暗'):
                    note['flags'].append('element')
            else:
                # A job can serve different facilities with non-interchangeable goals.
                note['career'], note['job'] = row[7], row[8]
                goals = [('satiety', ('饱腹',)), ('hatch', ('孵化时间',)),
                         ('grow', ('成熟所需时间',)), ('interval', ('间隔时间',)),
                         ('processing', ('加工所需时间',)), ('refund', ('返还',)),
                         ('product', ('产物', '翻倍', '双倍'))]
                for kind, tokens in goals:
                    if any(t in cn for t in tokens):
                        note['goal'] = kind
                        break
            notes[ident] = note
    # A translated name match alone is not enough. Count a family only
    # when both directories list all three distinct ranks of that effect.
    jp = {r[0]: r[1].split('・') for r in data[1][2]}
    groups = {}
    for ident, name, *_ in data[0][2]:
        if ident not in notes or ident not in jp or len(jp[ident]) != 2:
            continue
        parts = name.split('·')
        if len(parts) != 2 or parts[1] not in ('普通', '优良', '卓越'):
            continue
        groups.setdefault((parts[0], jp[ident][0]), []).append(
            (('普通', '优良', '卓越').index(parts[1])+1, ident))
    for family in groups.values():
        if sorted(n for n, _ in family) != [1, 2, 3] or len({jp[k][1] for _, k in family}) != 3:
            continue
        key = min(k for _, k in family)
        for level, ident in family:
            notes[ident].update(family=key, tier=level)
    return notes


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
    result = dict(pets=pets, factors=factors, talents=talents, eggs=eggs, weapons=weapons, souls=souls,
                  recipes=memory_recipes(doc), **panels(doc))
    result.update(fitting(doc, result))
    result['notes'] = comparison_notes(data, factors, talents)
    if len(pets) < 100 or len(eggs) < 20 or len(factors) < 100:
        raise ValueError('No established public reference')
    return versioned(result)


def versioned(result):
    # Live updates and the shipped catalog must derive identical cohort
    # keys from the same data, even across a restart or a failed refresh.
    pets, factors, talents, eggs, weapons, souls = (
        result[k] for k in ('pets', 'factors', 'talents', 'eggs', 'weapons', 'souls'))
    # Keep presentation-only changes (portraits, text, links) out of the
    # score versions. A changed factor family still rebuilds its cohort.
    def version(*parts):
        return hashlib.sha256(json.dumps(parts, sort_keys=True).encode()).hexdigest()[:16]

    traits = {k: [v.get('family'), v.get('tier')] for k, v in result['notes'].items()}
    matches = {k: [v['primary'], v['alternate'], v['equipment']] for k, v in result['heroes'].items()}
    result['versions'] = dict(
        pet=version(pets, factors, talents, eggs, traits),
        memory=version(matches, souls, result['gear']),
        hero=version(result['heroes'], result['gear'], weapons, souls, sorted(pets)))
    digest = hashlib.sha256(json.dumps(result, sort_keys=True).encode()).hexdigest()
    result['revision'] = digest[:16]
    return result


if __name__ == '__main__':
    import sys
    source, destination = map(Path, sys.argv[1:])
    rulebook = build(json.loads(source.read_bytes()))
    print({k: len(v) for k, v in rulebook.items() if isinstance(v, dict)})
    atomic(destination, rulebook)
