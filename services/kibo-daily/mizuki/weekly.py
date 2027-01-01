"""Read only the public, unfiltered weekly draw summary. Never infer dates from IDs."""
from datetime import date
from html import unescape
from urllib.parse import parse_qs, urlsplit
import re

SERVERS = {'jp':'日服','cn':'国服','global':'国际服'}

def plain(source):
    return ' '.join(unescape(re.sub('<[^>]+>', ' ',source)).split())

def weekly(source, server):
    data = source.split('<main',1)[1].split('</main>',1)[0]
    region = SERVERS[server]
    text = plain(data).replace(',', '')
    match = re.search(region+r' 抽卡统计 (\d{4}-\d\d-\d\d) 至 (\d{4}-\d\d-\d\d)',text)
    if not match: raise ValueError('Wrong region or missing date')
    start,end = match.groups()
    if (date.fromisoformat(end)-date.fromisoformat(start)).days!=6:
        raise ValueError('Expected seven days')
    scope = '全部类型 · 全部物品 '+start+' 至 '+end
    if scope+' 暂无可公开的抽卡记录' in text and '公开抽数' not in text:
        return start,end,0,0,0,{}
    totals = re.search(r'全部类型 · 全部物品 '+start+' 至 '+end+r' 公开抽数 (\d+) (?:≥ )?(\d+) 份日报 SSR 占比 [\d.]+% (\d+) / (\d+)', text)
    if not totals: raise ValueError('Missing unfiltered public totals')
    total,reports,ssr,den = map(int,totals.groups())
    if not reports or not total or total!=den: raise ValueError('Missing denominator')
    pools={}
    for entry in re.findall(r'<article>(.*?)</article>',data,re.S):
        link=re.search(r'<a href="(/draws\?[^"]+)"',entry)
        if not link: continue
        query=parse_qs(urlsplit(unescape(link[1])).query,strict_parsing=True)
        if 'pool' not in query: continue
        for field,value in dict(region=server,day=end,period='7',source='12').items():
            if query.get(field)!=[value]: raise ValueError('Wrong scope')
        key=tuple(int(query[field][0]) for field in ('type','pool'))
        if key in pools or min(key)<=0: raise ValueError('Invalid or duplicate pool')
        detail=re.fullmatch(r'(.+?) › (\d+) 抽 · (?:≥ )?(\d+) 份日报 SSR (\d+) · [\d.]+% (.*)',plain(entry).replace(',',''))
        if not detail: raise ValueError('Invalid pool summary')
        name,n,count,gold,period=detail.groups()
        if not re.fullmatch(r'[\w ·・：『』「」ⅠⅡⅢ—-]{1,90}',name): raise ValueError('Check pool label')
        if not 0<int(count)<=int(n) or not 0<=int(gold)<=int(n) or not int(n): raise ValueError('Bad pool counts')
        dates=re.match(r'(活动期|本次公开记录) (\d{4}-\d\d-\d\d) – (\d{4}-\d\d-\d\d)',period)
        span='活动期尚未核实'
        if dates:
            if date.fromisoformat(dates[2])>date.fromisoformat(dates[3]): raise ValueError('Reversed dates')
            span=('活动期' if dates[1]=='活动期' else '这周有记录的日期范围')+'为 '+dates[2]+' 至 '+dates[3]
        pools[key]=(name,int(n),int(count),int(gold),span)
    if sum(x[1] for x in pools.values())!=total or sum(x[3] for x in pools.values())!=ssr:
        raise ValueError('Inconsistent totals')
    return start,end,total,reports,ssr,pools
