"""Publish only the localized game labels needed to identify comparison groups."""
from pathlib import Path
import argparse
import json
import os
from rulebook import atomic, build as extract_rules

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
