"""Fetch public pages for themed articles only. No plugin secrets or private API."""
from concurrent.futures import ThreadPoolExecutor
from datetime import datetime, timezone
from hashlib import sha256
from pathlib import Path
from tempfile import TemporaryDirectory
from urllib.parse import urlsplit
import argparse
import json
import os
import re
import subprocess
from weekly import SERVERS, weekly
from press import news

SITE='https://kibo-daily-preview.go.altare.global'
CDN='https://webstatic.manjuu.com/web/static/azurpromilia.manjuu.com/assets/'
JP='https://azurpromilia.jp/world-note/'
ART={
    'valley.webp': JP+'sprout-valley-scenery.webp',
    'wolf.webp': JP+'wolf-god.webp',
    'chiyo.jpg': CDN+'chiyo-spirit-bg-BUp_-7XW.jpg',
    'harbor.webp': JP+'fishing-pier.webp',
    'city.webp': JP+'fleece-city-scenery.webp',
    'field.webp': JP+'nono-wriggle.webp',
    'hero.webp':'https://promilia.ennead.cc/images/ui/texture/herol/tex_icon_hero_l_104001.webp',
    'pet.webp':'https://promilia.ennead.cc/images/ui/atlas/mainuiicon/tex_mainui_icon_pet.webp',
    'ui-tex_mainui_icon_bag.webp': 'https://promilia.ennead.cc/images/ui/atlas/mainuiicon/tex_mainui_icon_bag.webp',
    'ui-tex_mainui_icon_herolist.webp': 'https://promilia.ennead.cc/images/ui/atlas/mainuiicon/tex_mainui_icon_herolist.webp',
    'ui-tex_mainui_icon_home.webp': 'https://promilia.ennead.cc/images/ui/atlas/mainuiicon/tex_mainui_icon_home.webp',
    'ui-tex_mainui_icon_homecenter.webp': 'https://promilia.ennead.cc/images/ui/atlas/mainuiicon/tex_mainui_icon_homecenter.webp',
    'ui-tex_mainui_icon_map.webp': 'https://promilia.ennead.cc/images/ui/atlas/mainuiicon/tex_mainui_icon_map.webp',
    'ui-tex_mainui_icon_soulessence.webp': 'https://promilia.ennead.cc/images/ui/atlas/mainuiicon/tex_mainui_icon_soulessence.webp',
    'ui-tex_mainui_icon_team.webp': 'https://promilia.ennead.cc/images/ui/atlas/mainuiicon/tex_mainui_icon_team.webp',
    'ui-tex_pet_icon_dna.webp': 'https://promilia.ennead.cc/images/ui/atlas/petinfo/tex_pet_icon_dna.webp',
    'ui-tex_icon_currency_home_01.webp': 'https://promilia.ennead.cc/images/ui/icon/currency/tex_icon_currency_home_01.webp',
    'ui-tex_icon_equipment_item_weapon_4_1.webp': 'https://promilia.ennead.cc/images/ui/icon/equipmentitem/tex_icon_equipment_item_weapon_4_1.webp',
    'ui-tex_icon_homebuilding_armorcraftingbench_l2.webp': 'https://promilia.ennead.cc/images/ui/icon/homebuilding/tex_icon_homebuilding_armorcraftingbench_l2.webp',
    'ui-tex_icon_homebuilding_yuansujitan.webp': 'https://promilia.ennead.cc/images/ui/icon/homebuilding/tex_icon_homebuilding_yuansujitan.webp',
    'ui-tex_icon_item_expitemhero04.webp': 'https://promilia.ennead.cc/images/ui/icon/item/tex_icon_item_expitemhero04.webp',
    'ui-tex_icon_item_gift_4_100.webp': 'https://promilia.ennead.cc/images/ui/icon/item/tex_icon_item_gift_4_100.webp',
    'ui-tex_icon_item_hp_01.webp': 'https://promilia.ennead.cc/images/ui/icon/item/tex_icon_item_hp_01.webp',
    'ui-tex_icon_petegg_feng03.webp': 'https://promilia.ennead.cc/images/ui/icon/petegg/tex_icon_petegg_feng03.webp',
    'ui-tex_icon_readings_charlulu03.webp': 'https://promilia.ennead.cc/images/ui/icon/readings/tex_icon_readings_charlulu03.webp'
}

def download(url,limit=6_000_000):
    parts=urlsplit(url)
    if (parts.scheme!='https' and (parts.scheme!='http' or parts.hostname not in ('localhost','127.0.0.1'))) or parts.username or parts.password:
        raise ValueError('Invalid source')
    # Use the system CA store on Windows. Redirects cannot go to plain HTTP.
    return subprocess.check_output(['curl.exe' if os.name=='nt' else 'curl',
       '-fsSL','--compressed','--proto-redir','=https','--max-redirs','2',
       '--connect-timeout','8','--max-time','46','--max-filesize',str(limit),
       '--retry','2','--retry-delay','2','--retry-all-errors',url],stderr=subprocess.PIPE,timeout=145)

def verified_image(name,data):
    if not 60<len(data)<=6_000_000: raise ValueError('Unexpected art size')
    if name.endswith('.png') and (data[:8] != b'\x89PNG\r\n\x1a\n' or data[12:16] != b'IHDR'):
        raise ValueError('Invalid PNG')
    if name.endswith('.webp') and (data[:4]!=b'RIFF' or data[8:12]!=b'WEBP'):
        raise ValueError('Wrong image type')
    if name.endswith('.jpg') and not (data[:3]==b'\xff\xd8\xff' and data[-2:]==b'\xff\xd9'):
        raise ValueError('Invalid jpg')

def art(dest):
    dest.mkdir(exist_ok=True,parents=True)
    def fetch(pair):
        name,url=pair
        try:
            path=dest/name
            data=path.read_bytes() if path.exists() else download(url)
            verified_image(name,data)
            if not path.exists():
                path.with_suffix('.part').write_bytes(data)
                path.with_suffix('.part').replace(path)
            return name,{'url':url,'sha256':sha256(data).hexdigest(),'size':len(data)}
        except (OSError,subprocess.SubprocessError,ValueError) as exc:
            print('Art unavailable:',name,type(exc).__name__,flush=True)
            return name,{}
    with ThreadPoolExecutor(3) as group:
        items={k:v for k,v in group.map(fetch,ART.items()) if v}
    if not {'valley.webp','wolf.webp','chiyo.jpg'}<=items.keys():
        raise ValueError('Missing official banner')
    (dest/'manifest.json').write_text(json.dumps(items,indent=2),encoding='utf8')
    print('Verified game art:',len(items),flush=True)

def retained(path, region):
    """Only reuse an already reconciled public week, always with its own dates."""
    try:
        from datetime import date
        b = path.read_bytes()
        if not 100 < len(b) < 2_000_000:
            return False
        if sha256(b).hexdigest() != path.with_suffix('.sha256').read_text('ascii').strip():
            return False
        item = json.loads(b)
        first, last = (date.fromisoformat(item[k]) for k in ('start','end'))
        age = (datetime.now(timezone.utc).date() - last).days
        return (item['region']==region and (last-first).days==6 and 0<=age<=14 and
                sum(p['pulls'] for p in item['pools'])==item['pulls'] and
                sum(p['rarity'][4] for p in item['pools'])==item['ssr'] and
                all(p['pulls']==sum(p['rarity']) and 0<p['reports']<=p['pulls'] for p in item['pools']) and
                len(item['news'])==4 and bool(item['news'][0]))
    except (OSError, KeyError, IndexError, ValueError, TypeError):
        return False


def get_public(dest,origin=SITE,load=download,edition=False,reuse=False):
    """Atomic per region. A bad feed does not erase a good release."""
    dest.mkdir(exist_ok=True,parents=True)
    def update(code):
        with TemporaryDirectory(dir=dest) as tmp:
            d=Path(tmp)
            raw={}
            q='?region='+code+'&period=7&lang=zh-CN'
            for name,path in [('draws','/draws'+q),('news','/news'+q),('api','/v2/stats?region='+code+'&source=12&period=7')]:
                if (edition or origin.rstrip('/')==SITE) and name!='api':
                    path=f'/v3/edition/{code}/{name}'
                raw[name]=load(origin+path)
            start,end,n,count,five,pools=weekly(raw['draws'].decode(),code)
            article=news(raw['news'].decode(),code)
            api=json.loads(raw['api'])
            key=api.get('region'),api.get('source'),api.get('period'),api.get('day')
            if key!=(code,12,7,end): raise ValueError('API window mismatch')
            total=api['total']
            if (total['pulls'],total.get('sourceReports',total['reports']),total['rarity'][4])!=(n,count,five):
                raise ValueError('Public totals mismatch')
            grouped={(p['type'],p['pool']):p for p in api['pools']}
            if grouped.keys()!=pools.keys() or len(grouped)!=len(api['pools']):
                raise ValueError('Unexpected pool keys')
            for pair,(_,pulls,seen,ssr,_) in pools.items():
                p=grouped[pair]
                if (pulls,seen,ssr)!=(p['pulls'],p.get('sourceReports',p['reports']),p['rarity'][4]):
                    raise ValueError('Pool totals mismatch')
                if any(not isinstance(v,int) or v<0 for v in p['rarity']) or sum(p['rarity'])!=pulls:
                    raise ValueError('Wrong star counts')
            cache=dest/(code+'.json')
            before=json.loads(cache.read_text('utf8')) if cache.exists() else {}
            if before.get('end','')>end: raise ValueError('Stale region snapshot')
            snapshot={'start':start,'end':end,'region':code,'pulls':n,'reports':count,
                      'byDayReports':total['reports'],'lowerBound':total.get('sourceReportsLowerBound',total.get('reportsLowerBound',False) if 'sourceReports' not in total else False),
                      'ssr':five,'news':article,'pools':[{'type':a,'id':b,'name':pools[(a,b)][0],
                        'range':pools[(a,b)][4],'rarity':g['rarity'],'pulls':g['pulls'],'reports':g.get('sourceReports',g['reports']),
                        'byDayReports':g['reports'],'lowerBound':g.get('sourceReportsLowerBound',g.get('reportsLowerBound',False) if 'sourceReports' not in g else False),
                        'first':g['firstObserved'],'last':g['lastObserved']} for (a,b),g in grouped.items()]}
            packed=json.dumps(snapshot,ensure_ascii=False,sort_keys=True)
            if retained(cache,code) and packed==cache.read_text('utf8'): return (code,'unchanged')
            (d/'valid').write_text(packed,encoding='utf8')
            (d/'valid').replace(cache)
            (d/'digest').write_text(sha256(cache.read_bytes()).hexdigest(),encoding='ascii')
            (d/'digest').replace(cache.with_suffix('.sha256'))
            return (code,end,n,count,five,len(pools))
    with ThreadPoolExecutor(3) as group:
        jobs={code:group.submit(update,code) for code in SERVERS}
        failed=[]
        for code,job in jobs.items():
            try: print(job.result(),flush=True)
            except (OSError,ValueError,KeyError,IndexError,TypeError,subprocess.SubprocessError) as exc:
                previous=dest/(code+'.json')
                if reuse and retained(previous,code):
                    until=json.loads(previous.read_bytes())['end']
                    print(f'::warning::{code} feed failed, using the verified edition ending {until}',flush=True)
                    continue
                detail=('curl exit '+str(exc.returncode) if isinstance(exc,subprocess.CalledProcessError)
                        else str(exc)[:120] if isinstance(exc,ValueError) else type(exc).__name__)
                print(code,'unavailable:',detail,flush=True)
                failed.append(code)
        if failed: raise ValueError('Recheck '+','.join(failed))

if __name__=='__main__':
    cli=argparse.ArgumentParser()
    cli.add_argument('mode',choices=['art','public'])
    cli.add_argument('dir',type=Path)
    cli.add_argument('--origin',default=SITE)
    cli.add_argument('--edition',action='store_true')
    cli.add_argument('--reuse',action='store_true')
    opts=cli.parse_args()
    if opts.mode=='art': art(opts.dir)
    else: get_public(opts.dir,opts.origin.rstrip('/'),edition=opts.edition,reuse=opts.reuse)
