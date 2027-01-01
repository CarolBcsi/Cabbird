from datetime import date
import re
from weekly import plain

def safe(text):
    # Use plain text with all Markdown punctuation encoded, never import upstream HTML.
    return ''.join(c if c.isalnum() or c.isspace() or ord(c)>127 else f'&#{ord(c)};' for c in plain(text))

def fact(fragment):
    text=plain(fragment)
    if re.search(r'[:：]\d$|[（(]UTC[+-]?\d*$|、$', text):
        return '原公告摘要不完整，具体时间或条件待核实。'
    return safe(fragment)

def news(source,region):
    body=source.split('<main',1)[1].split('</main>',1)[0]
    notices=[]
    films=[]
    seen=set()
    dates=[]
    for kind,key,block in re.findall(r'id="(notice|film)-([\w-]+)"><header>(.*?)</section>',body,re.S):
        if (kind,key) in seen: raise ValueError('Repeated record')
        seen.add((kind,key))
        title=safe(re.search(r'<h3[^>]*>(.*?)</h3>',block,re.S)[1])
        stamp=re.search(r'<time>([^<]+)</time>',block)
        published=date.fromisoformat(stamp[1]) if stamp else '发布日期未提供'
        if stamp:dates.append(published)
        credit=re.search(r'<small class=source-credit>(.*?)</small>',block)
        by=safe(credit[1]) if credit else ''
        if kind=='notice':
            if not key.startswith(region+'-'): raise ValueError('Mismatched announcement')
            label=safe(re.search(r'<span>(.*?)</span>',block)[1])
            entry=f'### {title}\n\n{published} · {label} · {by}'
            for notes in re.findall('<div class=news-desk>(.*?)</div>',block,re.S):
                for para in re.findall('<p>(.*?)</p>',notes,re.S):
                    entry+='\n\n'+safe(para)
            for term,desc in re.findall('<dt>(.*?)</dt><dd>(.*?)</dd>',block,re.S):
                items=[fact(line) for line in re.findall('<span>(.*?)</span>',desc,re.S)]
                if items:entry+='\n\n'+safe(term)+'\n\n'+'\n'.join('- '+line for line in items)
            notices.append(entry)
        else:
            target=('https://www.taptap.cn/moment/'+key[4:] if re.fullmatch(r'tap-[0-9]+',key)
                    else 'https://www.bilibili.com/video/'+key+'/' if re.fullmatch(r'BV[A-Za-z0-9]{10}',key)
                    else 'https://www.youtube.com/watch?v='+key if re.fullmatch(r'[A-Za-z0-9_-]{11}',key) else None)
            if not target or target not in block: raise ValueError('Check video source')
            films.append(f'- {published} · {by} [{title}]({target})')
    if len(notices)!=body.count('class="headline') or len(films)!=body.count('class="reel"') or not dates:
        raise ValueError(f'Check {region} archive: {len(notices)}, {len(films)}')
    text='日期为发布日。活动时间按各服原公告所列时区显示。'
    if notices:text+='\n\n## 公告与活动\n\n'+'\n\n'.join(notices)
    if films:text+='\n\n## 官方影像\n\n以下链接在视频平台播放。\n\n'+'\n'.join(films)
    return text,max(dates).isoformat(),len(notices),len(films)
