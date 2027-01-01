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


def encounter_names(source):
    """Key the independent public directories by family and ID.

    Several unrelated stages share a five-digit source key. The labels are
    for navigation only. They cannot award a score or change its grouping.
    """
    import re
    def read(suffix):
        path = Path(str(source) + suffix)
        if not 0 < path.stat().st_size < (128 if not suffix else 12)*1024*1024:
            raise ValueError('Unexpected public encounter input')
        return json.loads(path.read_bytes())
    def title(s):
        return type(s) is str and 0 < len(s.strip()) < 125 and not re.search(r'[\x00-\x1f<>]|://', s)
    def shelf(key):
        pages = read('.sources-archive-shelf-' + key + '.json')['pages']
        groups = {}
        for path, _, name, *_ in pages:
            if title(name) and path.startswith(key+'/'):
                groups.setdefault(path, set()).add(name.split(' · 难度 ')[0])
        return {k:next(iter(v)) for k,v in groups.items() if len(v)==1}
    book = read('')['journey']
    facts = read('.encounters.json')['parts']['@base']['asset']
    meta = facts['meta']
    if (meta['schema']!=1 or meta.get('channel','live') not in ('live','public') or
        any(meta.get(k) for k in ('test','preview','beta','isTest','isPreview','isBeta')) or
        not re.fullmatch(r'\d+(?:\.\d+){1,4}',meta['game'])):
        raise ValueError('Unknown encounter edition')
    rooms, enemies = shelf('dungeon'), shelf('enemy')
    if not (140<=len(rooms)<=1000 and 280<=len(enemies)<=4000):
        raise ValueError('Encounter records incomplete')
    # Join common headers across languages by their shared source key.
    stages,foes,aliases = {},{},{}
    def add(index, key, value):
        if title(value):
            index.setdefault(key,set()).add(value)
    def one(index,key):
        values=index.get(key,())
        return next(iter(values)) if len(values)==1 else None
    areas={word:n for n,aliases in enumerate((
        ('新芽山谷','芽吹の谷','Sprout Valley'), ('弗利斯','フリス','Fleece'),
        ('其他地区','其他地區','その他の地域','Other areas')),1) for word in aliases}
    links={}
    anchors={}
    sources={}
    for locale in range(4):
        for row in book[locale][1]:
            key,name,category,tier,*_=row
            add(stages,(locale,key),name)
            if locale==0:
                add(aliases,name,key)
            # The family, level, challenge number and complete enemy roster
            # must agree before resolving independently localized articles.
            digits=re.findall(r'\d+',tier)
            if digits and row[6] and row[6][0][0]=='@cost':
                group=areas.get(category.split(' · ')[-1]) if ' · ' in category else 0
                enemies_here=tuple(sorted((item[4],tuple(re.findall(r'\d+',item[2])),
                                           tuple(re.findall(r'\d+',item[0]))) for item in row[6] if item[3]==3))
                if enemies_here and group is not None:
                    signature=(group,tuple(digits),row[6][0][2],enemies_here)
                    add(links,(locale,signature),key)
                    if locale==0:
                        anchors[key]=signature
                        add(sources,(name,row[6][0][2]),key)
            for _,word,_,kind,pet in row[6]:
                if kind==3 and type(pet) is int and pet>0:
                    # Keep normal and ferocious variants separate.
                    variant=word.startswith(('凶化','Ferocious '))
                    add(foes,(locale,pet,variant),word)
    local_ids={}
    for (locale,pet,variant),names in foes.items():
        if locale==0 and len(names)==1:
            local_ids.setdefault(next(iter(names)),set()).add((pet,variant))
    tier_titles={}
    tiers=[]
    for directory in (17,18):
        tier={}
        for row in book[directory][1]:
            ref=row[0]
            if re.fullmatch(r'rank-\d+',ref):
                if ref in tier:raise ValueError('Duplicate stage tier')
                tier[ref]=(row[2],row[3],row[6][0][2])
                if directory==17 and title(row[1]):
                    tier_titles[ref]=row[1]
        tiers.append(tier)
    detail={int(k[5:]):v for k,v in tiers[0].items() if tiers[1].get(k)==v}
    family={'Commission':(1,'dungeon_entrust'),'Crisis Crusade':(2,'crisis'),'Material':(3,'material'),'Weekly Boss':(4,None)}
    result={'stage':{},'enemy':{}}
    for row in facts['enemies']:
        ident,english=row['id'],row['name']
        if not title(english) or type(ident) is not int or ident<=0 or ident in result['enemy']:
            raise ValueError('Ambiguous enemy')
        cn=enemies.get('enemy/'+str(ident))
        pet=one(local_ids,cn) or (None,None)
        result['enemy'][ident]=[cn,one(foes,(1,*pet)),one(foes,(2,*pet)),english]
    for row in facts['dungeons']:
        ident,english=row['id'],row['name']
        if not title(english) or type(ident) is not int or ident<=0 or ident in result['stage']:
            raise ValueError('Ambiguous dungeon')
        key=tier=None
        prefix,local=divmod(ident,100000)
        if row['family'] in family:
            expected,kind=family[row['family']]
            if prefix==expected:
                if kind in (None,'material'):
                    tier=detail.get(local)
                    if tier and tier[2]!='Lv'+str(row['level']):
                        tier=None
                native=rooms.get(f'dungeon/{kind}-{local}') if kind else tier and tier[0]
                if tier and tier[0]!=native:
                    native=tier=None
                key=one(aliases,native) or one(sources,(native,'Lv'+str(row['level'])))
        signature=anchors.get(key)
        keys=[key if one(stages,(i,key)) else one(links,(i,signature)) for i in range(3)]
        names=[one(stages,(i,k)) for i,k in enumerate(keys)]
        if tier and title(tier[1]):
            # The Japanese tier detail can use a different translation
            # from the generic overview. Match the destination we link to.
            ref='rank-'+str(local)
            names[2]=tier_titles.get(ref)
            names=[name+' '+tier[1] if name else None for name in names]
            keys=[ref if name else None for name in names]
        result['stage'][ident]=names+[english]+keys
    if not (168<=len(result['stage'])<=2000 and 280<=len(result['enemy'])<=4000):
        raise ValueError('Incomplete encounter index')
    return result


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
    try:
        atomic(a.dest/'encounters.json',encounter_names(a.catalog))
    except (OSError,ValueError,KeyError,IndexError,TypeError):
        # This optional directory refreshes independently from the main atlas.
        # A partial update must not disable the core ranking reference.
        print('Retaining previous encounter names')
