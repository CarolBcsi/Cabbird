"""Populate Mizuki's feature components from verified local projections."""
from datetime import date
from html import unescape
from pathlib import Path
import json
import re
from urllib.parse import urlencode
from weekly import SERVERS

FEATURES = {'projects', 'diary', 'albums', 'friends', 'devices', 'timeline'}
TOOLS = Path(__file__).with_name('tools.json')
# Each entry refers to the corresponding route in the native tool navigation.
HINTS = {
    '日课与体力': ('计算恢复时间，安排今天的体力消耗。', 199003),
    '探索手册': ('按地区查找探索目标与相关资料。', 500065),
    '互动地图': ('筛选地图点位，保留已经完成的标记。', 500111),
    '捡蛋路线': ('挑选蛋与区域，安排一趟收集路线。', 500297),
    '灵粹与体力': ('从目标掉落量反算周回次数和体力。', 10001),
    '骑乘比较': ('比较不同坐骑的移动能力。', 500001),
    '六维试算与反查': ('用已知的属性或资质推算另一项。', 500002),
    '孵化试算': ('选蛋，查看孵出目标奇波的机会。', 500258),
    '捕获试算': ('改变捕获条件，比较成功的机会。', 500005),
    '概率手册': ('查阅概率条件与计算依据。', 500083),
    '奇波养成': ('整理奇波成长所需的资源。', 500039),
    '繁育与因子': ('比较双亲与因子，规划繁育目标。', 500354),
    '奇波对决': ('选择出战奇波，比较对手与克制关系。', 500231),
    '对决手册': ('查看对决中的能力与搭配。', 500550),
    '自由配队': ('搭配三名角色和各自携带的奇波。', 102001),
    '印记与克制': ('查找属性相克与印记组合。', 107002),
    '治疗量对比': ('比较不同属性和技能下的治疗效果。', 101008),
    '伤害试算': ('调整攻击、暴击与敌方条件，计算伤害。', 107001),
    '连招模拟': ('按先后顺序放入动作，核对命中和总伤害。', 101003),
    '实测对照': ('对照实测值，查找试算偏差。', 108002),
    '养成清单': ('选择养成目标，核对材料还差多少。', 109001),
    '经验结晶': ('估算升到目标等级要用的结晶。', 10047),
    '灵子对比': ('比较灵子属性和突破效果。', 10078),
    '自动配装': ('按目标属性挑选可用的装备组合。', 1461711),
    '锻造品级': ('按锻造次数查看目标品级的获取机会。', 1460611),
    '微粒换算': ('扣除预留量后，换算可用的微粒。', 1467211),
    '升级': ('查找各阶段升级的条件和消耗。', 10170),
    '农园名册': ('按工种和家园资质筛选适合的奇波。', 500817),
    '家园排班': ('把奇波分到工位，检查空缺和重复。', 500206),
    '派驻': ('按工种查找适合当前岗位的伙伴。', 500139),
    '家园交易': ('核对本服行情，比较出售收益。', 500470),
    '商店限购': ('查看限购数量，规划购买顺序。', 199008),
    '制作备料': ('从成品反查每种原料要准备多少。', 500052),
    '多单备料': ('合并多份订单，列出共用材料。', 500369),
    '科技路线': ('从目标科技查看前置条件。', 500576),
    '观测预算': ('从已有资源估算还能观测多少次。', 104001),
    '观测模拟': ('调整起始抽数和预算，比较不同目标。', 101010),
    '抽卡复盘': ('查看个人观测记录和五星间隔。', 101014),
    '开局取舍': ('按已有角色和目标比较开局选择。', 103002),
    '多语名称': ('查找角色、奇波等条目的多语名称。', 199001),
    '角色分榜': ('按场景比较不同资料中的角色评价。', 111001),
    '自定义排行': ('按自己的偏好排列角色。', 108003),
    '港澳台手册': ('核对该地区版本的名称和活动资料。', 109002),
    '开服与设备': ('查看开服信息和运行设备要求。', 199002),
}


def miniature(key):
    return '/game/portraits/' + str(key) + '.webp'


def projects(stamp, valid):
    tools = json.loads(TOOLS.read_text('utf8'))
    if len(tools) != len(HINTS) or {row[0] for row in tools} != set(HINTS):
        raise ValueError('Update tool descriptions together with native routes')
    categories = {'探索':'web','家园':'web','奇波':'mobile','战斗':'desktop','养成':'desktop',
                  '观测':'other','资料':'other'}
    result = []
    for i, (title, group, path) in enumerate(tools):
        text, art = HINTS[title]
        if not path.startswith('/atlas?book='):
            raise ValueError('Unexpected tool destination')
        image = miniature(art) if str(art) in valid else ''
        result.append(dict(id='tool-'+str(i),title=title, description=text, image=image,
                           category=categories[group],techStack=[group], status='completed',
                           visitUrl=path, startDate=stamp, featured=False))
    return result


MOVIE = re.compile(
    r'^- (\d{4}-\d\d-\d\d|发布日期未提供) · ([^\n\[]+) \[([^\n]*?)\]\('
    r'(https://(?:www\.youtube\.com/watch\?v=([A-Za-z0-9_-]{11})|'
    r'www\.bilibili\.com/video/(BV[a-zA-Z0-9]{10})/|www\.taptap\.cn/moment/(\d{1,22})))\)$', re.M)


def movie_id(match):
    return match[5] or match[6] or 'tap-'+match[7]


def movie_links(text, region):
    def internal(match):
        return match[0].replace(match[4], '/news?region='+region+'#film-'+movie_id(match))
    return MOVIE.sub(internal,text).replace('以下链接在视频平台播放。','点击标题打开对应影像。部分视频须在原平台播放。')


def archive(snapshots):
    result = {}
    for region, snapshot in snapshots.items():
        result[region] = [
            dict(id=movie_id(m), day=m[1] if m[1][0].isdigit() else '', by=unescape(m[2]), title=unescape(m[3]))
            for m in MOVIE.finditer(snapshot['news'][0])
        ]
        if len(result[region]) != snapshot['news'][3]:
            raise ValueError('Check official video archive '+region)
    return result


def dimensions(file):
    # Supply the actual intrinsic size for the original lazy Mizuki images.
    # Reserving the space keeps the same photo under the pointer on Back.
    b = file.read_bytes()[:30]
    def le(i, length):
        return int.from_bytes(b[i:i+length], 'little')
    if b[12:16] == b'VP8X':
        w, h = le(24,3)+1, le(27,3)+1
    elif b[12:16] == b'VP8 ' and b[23:26] == b'\x9d\x01\x2a':
        w, h = le(26,2) & 16383, le(28,2) & 16383
    elif b[12:16] == b'VP8L' and b[20] == 47:
        w, h = (le(21,4) & 16383)+1, ((le(21,4) >> 14) & 16383)+1
    else:
        raise ValueError('Check WebP '+file.name)
    if not (0 < w <= 16384 and 0 < h <= 16384):
        raise ValueError('Check dimensions '+file.name)
    return w, h


def bulletins(snapshots):
    rows = []
    types = {'cn':'education', 'jp':'work', 'global':'project'}
    movies = archive(snapshots)
    for region, snapshot in snapshots.items():
        parts = re.split(r'^### ', snapshot['news'][0], flags=re.M)
        for i, item in enumerate(movies[region]):
            if not item['day']:
                continue
            stamp = date.fromisoformat(item['day']).isoformat()
            ident = item['id']
            rows.append(dict(id=f'{region}-video-{i}',title=item['title'],description=item['by'],
                             type=types[region],startDate=stamp,endDate=stamp,
                             links=[dict(type='website',name='查看影像',url=f'/news?region={region}#film-{ident}'),
                                    dict(type='website',name='当期归档',url=f'/posts/news-{region}/')]))
        for index, item in enumerate(parts[1:]):
            title, _, body = item.partition('\n')
            m = re.search(r'^(\d{4}-\d{2}-\d{2}) · ([^\n]+)', body, re.M)
            if not m:
                continue
            start = date.fromisoformat(m[1]).isoformat()
            rows.append(dict(id=f'{region}-{index}',title=unescape(title),
                             description=unescape(m[2]), type=types[region],startDate=start,
                             endDate=start, location=SERVERS[region],
                             links=[dict(type='website',name='阅读当期资讯',url=f'/posts/news-{region}/')]))
    return sorted(rows, key=lambda x:x['startDate'], reverse=True)


def configure(theme, snapshots, write, git):
    game = theme/'public/game'
    source = json.loads((game/'portraits/sources.json').read_text('utf8'))
    names = json.loads((game/'names-zh-CN.json').read_text('utf8'))
    stamp = max(r['end'] for r in snapshots.values())

    def patch(filename, updates):
        data = git('show','HEAD:'+filename)
        for before, after in updates:
            if before not in data:
                raise ValueError('Recheck '+filename+' '+before)
            data = data.replace(before, after)
        write(theme/filename, data+'\n')

    def replace(name, variable, value):
        path = 'src/data/'+name+'.ts'
        old = git('show','HEAD:'+path)
        match = re.search(r'const '+variable+r': [^\n]+? = ([\[{]\n[\s\S]+?\n[\]}]);',old)
        if not match: raise ValueError('Check theme declaration '+name)
        data = old[:match.start(1)]+json.dumps(value,ensure_ascii=False)+old[match.end(1):]
        if name=='devices':
            data = data.replace('description: string;', 'description: string;\n\tfamilyJa?: string;\n\tfamilyTw?: string;',1)
        write(theme/path,data+'\n')

    groups = {'herol':'角色','pet':'奇波','equipmentitem':'装备',
              'soulessenceb':'灵子','soulessencegacham':'灵子'}
    books = {'角色':'hero','奇波':'kibo','装备':'gear','灵子':'anima'}
    albums = {k:[] for k in books}
    for key,url in source.items():
        folder = url.split('/')[-2]
        if not key.isdecimal() or key not in names or folder not in groups: continue
        if not (game/'portraits'/(key+'.webp')).is_file(): continue
        group = groups[folder]
        albums[group].append(dict(src=miniature(key),title=names[key],alt=names[key],id=key,
                                  tags=[group],date=stamp))
    for group,photos in albums.items():
        if not photos: raise ValueError('No game images for '+group)
        album = dict(title=group+'图集',mode='external',tags=[group],date=stamp,
                     cover=photos[0]['src'],description=f'{len(photos)} 张游戏图像',photos=photos)
        write(theme/'public/images/albums'/books[group]/'info.json',json.dumps(album,ensure_ascii=False))

    # Use exactly the same slot and set identities as the loadout calculator.
    # A new, not-yet-mapped item stays reachable in the gallery.
    rules = json.loads((game/'rulebook.json').read_text('utf8'))
    slots = {1:'武器', 2:'上衣', 3:'下装', 4:'耳饰', 5:'戒指'}

    def equipment(photo):
        key = photo['id']
        link='/atlas?'+urlencode(dict(book='gear',entry=key))+'#entries'
        slot = slots.get(rules.get('gear',{}).get(key),'装备')
        group = rules.get('gearSets',{}).get(key)
        family = rules.get('gearFamilies',{}).get(str(group)) if group else None
        item = dict(name=photo['title'],link=link,image=photo['src'],specs=slot,description='属性与配装')
        if isinstance(family,list) and len(family)>=3 and family[0]:
            item.update(description=family[0],familyJa=family[1],familyTw=family[2])
        return item

    replace('devices','devicesData',{'装备':[equipment(p) for p in albums['装备']]})
    replace('projects','projectsData',projects(stamp,source))
    replace('timeline','timelineData',bulletins(snapshots))
    write(game/'films.json',json.dumps(archive(snapshots),ensure_ascii=False))
    diary=[]
    for region,s in snapshots.items():
        diary.append(dict(id=len(diary)+1,location=SERVERS[region],date=s['end'],
                          content=f"{SERVERS[region]} · {s['start']} 至 {s['end']}，{s['reports']} 份日报记录了 {s['pulls']} 抽，其中五星 {s['ssr']} 次。",
                          tags=[SERVERS[region],'抽卡周报']))
        for pool in s['pools']:
            text=f"{pool['name']} · {pool['reports']} 份日报，{pool['pulls']} 抽中四星 {pool['rarity'][-2]} 次、五星 {pool['rarity'][-1]} 次。"
            diary.append(dict(id=len(diary)+1,location=SERVERS[region],date=pool['last'],
                              content=text,tags=[SERVERS[region],pool['name']]))
    replace('diary','diaryData',diary)
    topics = [('角色','hero',107001,'属性、技能与突破'),('奇波','kibo',500002,'分布、成长与工种'),
              ('灵子','anima',10001,'效果与养成素材'),('装备','gear',1467211,'属性与配装'),
              ('队伍','team',108001,'队员与奇波搭配'),('配装','build',102001,'装备选择与培养'),
              ('攻略','guides',500258,'各阶段玩法与机制'),('成就','achieve',500001,'分组查找与完成标记'),
              ('兑换码','codes',199003,'分服核对与复制'),('互动地图','map',500065,'区域筛选与点位标记'),
              ('家园派驻','work',500297,'按工种选择伙伴'),('交易','trade',500206,'分服行情与买卖')]
    replace('friends','friendsData',[
        dict(id=i+1,title=t,imgurl=miniature(k) if str(k) in source else '/game/pet.webp',
             desc=info,siteurl='/atlas?book='+b,tags=[['图鉴','图鉴','图鉴','图鉴','培养','培养','探索','探索','探索','探索','家园','家园'][i]])
        for i,(t,b,k,info) in enumerate(topics)])
    write(theme/'src/content/spec/friends.md','[浏览全部资料](/atlas?book=all) · [工具目录](/projects/)\n')
    sizes = {p['src']:dimensions(game/'portraits'/(p['id']+'.webp')) for rows in albums.values() for p in rows}
    # At narrow widths the album caption overlaps the back link's hit area.
    patch('src/pages/albums/[id]/index.astro', [
        ('absolute top-4 left-4 inline-flex', 'absolute top-4 left-4 z-10 inline-flex')])
    patch('src/components/features/albums/PhotoCard.astro', [
        ('as PhotoCardProps;', 'as PhotoCardProps;\nconst sizes: Record<string,number[]> = '+
          json.dumps(sizes)+';\nconst [width,height]=sizes[src]||[];'),
        ('<img\n', '<img width={width} height={height}\n'),
        ('<div\n\t\tdata-fancybox=', '<button type="button" aria-label={"放大 · "+alt}\n\t\tdata-fancybox='),
        ('class="block rounded-xl','data-caption={alt}\n\t\tclass="block w-full rounded-xl'),
        ('\t</div>\n</div>', """    </button>
    <a href={'/atlas?book='+albumId+'&entry='+src.split('/').pop()?.split('.')[0]+'#entries'}
       class="link-lg block text-center font-bold text-(--primary) py-2">{alt} ›</a>
</div>""")])
    # Keep the theme timeline, but allow long regional headlines and tags
    # to wrap inside the middle column when one or both sidebars are open.
    patch('src/components/features/archive/ArchivePanel.svelte', [
        ('card-base px-8 py-6','card-base px-4 sm:px-8 py-6'),
        ('w-[15%] md:w-[10%] transition','w-12 shrink-0 transition'),
        ('w-[15%] md:w-[10%]','w-7 sm:w-10 shrink-0'),
        ('w-[70%] md:w-[80%] transition','flex-1 transition'),
        ('group btn-plain block! h-10','group btn-plain block!'),
        ('flex flex-row justify-start items-center h-full','flex flex-row justify-start items-center min-h-11'),
        ('relative dash-line h-full flex','relative dash-line self-stretch flex'),
        ('w-[70%] md:max-w-[65%] md:w-[65%]','flex-1 min-w-0 py-2'),
        ('text-75 pr-8 whitespace-nowrap text-ellipsis overflow-hidden','text-75 pr-2 text-balance wrap-anywhere'),
        ('hidden md:block md:w-[15%]','hidden lg:block lg:w-1/4 py-2'),
        ('whitespace-nowrap text-ellipsis overflow-hidden text-30','wrap-anywhere text-50'),
    ])
    patch('src/pages/friends.astro',[('getShuffledFriendsList','getFriendsList')])
    patch('src/pages/projects.astro',[('No matching projects','没有符合条件的工具')])
    # Mizuki's projects FilterTabs keeps the original DeviceCards mounted, so
    # filtering does not discard the user's edition, focus or Lucian view.
    devices = 'src/pages/devices.astro'
    page = git('show','HEAD:'+devices)

    def section(start, end):
        left = page.index(start)
        return page[left:page.index(end,left)]

    patch(devices, [
        ('import DeviceCard', 'import { FilterTabs } from "@components/atoms/filter-tabs";\nimport DeviceCard'),
        ('const brands = Object.keys(devices);',"""const equipment = Object.values(devices).flat();
const filterTabs = [
    { value: "all", label: i18n(I18nKey.friendsFilterAll), icon: "material-symbols:apps", count: equipment.length },
    ...Array.from(new Set(equipment.map(d => d.specs))).map(slot => ({
        value: slot, label: slot, count: equipment.filter(d => d.specs === slot).length
    }))
];"""),
        (section('<!-- 过滤按钮 -->','<!-- 设备列表 -->'),
         '<div class="mb-6"><FilterTabs tabs={filterTabs} dataAttr="gear" /></div>\n'),
        (section('brands.length > 0', '.map((device, index)'), 'equipment'),
        (section('<!-- 隐藏数据用于客户端渲染 -->', '</div>'), ''),
        ('/js/devices-page-handler.js','/js/filter-tabs-handler.js'),
        (section('.filter-container {','/* 设备卡片动画效果 */'),''),
    ])
    for area,card in [('projects','Project'),('devices','Device'),('friends','Friend'),('timeline','Timeline')]:
        operations = [('target="_blank"','target="_self"')]
        if area=='devices':
            operations.extend([
                ('href={device.link}','href={device.link} data-gear={device.specs}'),
                ('{device.description}', '<span data-ja={device.familyJa} data-tw={device.familyTw}>{device.description}</span>'),
                ('${index * 100}ms','${Math.min(index, 8) * 100}ms'),
                ('text-lg font-bold','text-lg wrap-anywhere text-balance font-bold'),
                ('p-1.5 rounded-full','max-sm:hidden pointer-coarse:hidden p-1.5 rounded-full'),
                ('gap-2 px-3 py-1','gap-2 px-3 py-1 max-sm:gap-1 max-sm:px-2 whitespace-nowrap'),
                ('border-dashed opacity-0','border-dashed opacity-0 max-sm:opacity-100 pointer-coarse:opacity-100 group-focus-visible:opacity-100'),
            ])
        if area=='friends':
            operations.extend([('new URL(friend.siteurl).hostname', 'friend.tags.join(" · ")'),
                               ('data-url={friend.siteurl}','data-url={new URL(friend.siteurl, Astro.site).href}')])
        if area=='projects':
            operations.append(('w-full h-full object-cover','w-full h-full object-contain'))
        if area=='timeline':
            operations.extend([('month: "short",','month: "short", day: "numeric", timeZone: "UTC",'),
                               ('{dateRange}','{formatDate(item.startDate)}'),('{duration}',"{item.id.includes('-video-') ? '影像' : '公告'}"),('item.location && (','false && (')])
        patch(f'src/components/features/{area}/{card}Card.astro',operations)
    patch('src/pages/timeline.astro',[('"education", "work", "project", "achievement"','"education", "work", "project"')])
    strings = dict(projects='工具目录',projectsSubtitle='按玩法筛选，进入对应的试算、地图或清单',
        projectsWeb='探索与家园',projectsMobile='奇波',projectsDesktop='战斗与养成',projectsOther='观测与资料',
        projectsCompleted='可使用',projectsVisit='打开工具',devices='装备图鉴',devicesSubtitle='选择装备，查看属性与资料',
        diary='观测日记',diarySubtitle='各服一周内的公开观测记录，按最后记录日期排列',
        albums='游戏图集',albumsSubtitle='角色、奇波、灵子与装备',
        friends='攻略目录',friendsSubtitle='按主题查找资料和工具',friendsSearchPlaceholder='搜索名称或用途',
        friendsNoResults='没有找到对应的资料',friendsVisit='查阅',timeline='公告时间线',
        timelineSubtitle='按发布日和服区查看归档，活动时间请看各服公告',timelineEducation='国服',
        timelineWork='日服',timelineProject='国际服')
    file = 'src/i18n/languages/zh_CN.ts'
    language = git('show','HEAD:'+file)
    for key,value in strings.items():
        language,n = re.subn(r'(\[Key\.'+key+r'\]:\s*)"[^"]*"',r'\1"'+value+'"',language)
        if n!=1: raise ValueError('Missing theme key '+key)
    write(theme/file,language+'\n')
