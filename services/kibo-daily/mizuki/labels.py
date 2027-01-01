"""Publish only the localized game labels needed to identify comparison groups."""
from pathlib import Path
import argparse
import json
import os
from rulebook import atomic, build as extract_rules

def traditional_names(doc, entries):
    """Join by publisher keys, not row order or automatic transliteration."""
    library = doc['library']
    index = library['wiki'][1]
    game = library['game'][0]
    # Some public item keys are the original Simplified name. Do not
    # assign a translation where one title resolves to multiple entries.
    origin = {}
    localized = {}
    for ident, key, *_ in game[3]:
        origin.setdefault(key, set()).add(str(ident))
    for key, value, *_ in index[3] or []:
        if isinstance(value, str) and 0 < len(value) < 100:
            localized.setdefault(key, set()).add(value)
    for key, choices in localized.items():
        ids = origin.get(key, set())
        if len(choices) == len(ids) == 1:
            ident = next(iter(ids))
            if entries.get(ident) == key:
                entries[ident] = next(iter(choices))
    for ident, name, *_ in index[4] or []:
        if str(ident) in entries and isinstance(name, str) and 0 < len(name) < 100:
            entries[str(ident)] = name
    # The factor pages key entries by family, without game IDs. Match
    # exact names in BOTH current editions. Never join by list position.
    families = {row[1] for row in library['wiki'][0][2] or []}
    localized = {row[1] for row in index[2] or []}
    keys = str.maketrans('奋发胆识厉专动稳无节俭开协调从队温坚韧挠爱乐义风运飓应亲辉丰恋机炽阳华过热锐当顽强斗导体静胜实谨兴洒脱骁壮朴执随势闲战认灵险捣气满难响双领范则扎聪贯阴鲁冲后遗惧虚张声',
                         '奮發膽識厲專動穩無節儉開協調從隊溫堅韌撓愛樂義風運颶應親輝豐戀機熾陽華過熱銳當頑強鬥導體靜勝實謹興灑脫驍壯樸執隨勢閒戰認靈險搗氣滿難響雙領範則紮聰貫陰魯衝後遺懼虛張聲')
    variants = {'实干家': '實幹家', '干脆利落': '乾脆俐落'}
    grades = {'': '', '普通': '普通', '优良': '優良', '卓越': '卓越'}
    for ident, name, *_ in game[2]:
        family, dot, grade = name.partition('·')
        label = variants.get(family, family.translate(keys))
        if family in families and label in localized and grade in grades and entries.get(str(ident)) == name:
            entries[str(ident)] = label + dot + grades[grade]
    # Keep the matching current name as an additional condition when
    # the localized wiki and the game catalog are on different updates.
    sources = doc['cast']['sources']
    for base, locale in [(4, 5), (8, 9)]:
        if len(sources) <= locale or not sources[base] or not sources[locale]:
            continue
        names = dict(sources[locale][1])
        for ident, source in sources[base][1]:
            target = names.get(ident)
            if target and target[0] and entries.get(str(ident)) == source[0]:
                entries[str(ident)] = target[0]


def build(doc,base):
    for lang,j in [('zh-CN',0),('zh-TW',0),('ja-JP',1),('en-US',0)]:
        code='jp' if j else 'cn'
        entries={}
        def apply(rows,card=False):
            for row in rows:
                ident,name=row[:2]
                if card:name=name[0]
                if type(ident) is int and ident>0 and type(name) is str and 0<len(name)<100:
                    entries[str(ident)]=name
        for group in doc['library']['game'][j]:apply(group)
        apply(doc['cast'][code][1],True)
        apply(doc['pets'][code][1])
        for hero, record in doc['cast'][code][1]:
            if hero >= 100000:
                apply(record[7])
        if lang=='zh-TW':
            apply(dict(doc['pets']['articles']).get(2,[]))
            traditional_names(doc, entries)
        if lang=='en-US':
            for group in doc['library']['guide'][0]:apply(group or [])
            apply(doc['pets']['global'][1])
            import re
            seeds=Path(__file__).resolve().parent.parent/'web/atlas_heroes_data.hpp'
            for ident,title in re.findall(r'\{(\d+),"[^"]*","[^"]*","([^"]+)",',seeds.read_text(encoding='utf8')):
                entries[ident]=title
        if len(entries)<100:raise ValueError('incomplete public catalog')
        base.mkdir(exist_ok=True,parents=True)
        path=base/('names-'+lang+'.json')
        tmp=path.with_suffix('.tmp')
        tmp.write_text(json.dumps(entries,ensure_ascii=False,separators=(',',':')),encoding='utf8')
        os.replace(tmp,path)
    atomic(base/"rulebook.json",extract_rules(doc))

if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('catalog',type=Path)
    p.add_argument('dest',type=Path)
    a=p.parse_args()
    build(json.loads(a.catalog.read_text(encoding='utf8')),a.dest)
