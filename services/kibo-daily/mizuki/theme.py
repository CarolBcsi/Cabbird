"""Prepare the pinned original Mizuki tree in a dedicated worktree.

Only game material and public summaries are allowed in this build. Database
credentials and account data are neither accepted nor used by the builder.
"""
from datetime import date
from pathlib import Path
import argparse
import json
import os
import re
import shutil
import subprocess
from hashlib import sha256
from urllib.parse import urlencode,urlsplit

from catalog_pages import FEATURES, configure, movie_links
from weekly import SERVERS
from sync import ART,verified_image

PIN='dbdd3eb039e5e92f9375f5f8f79c3589cdf6ca16'
APP=Path(__file__).resolve().parent

def write(path,data):
    path.parent.mkdir(exist_ok=True,parents=True)
    path.write_text(data,encoding='utf8',newline='\n')

def table(header,rows):
    return '\n'.join('| '+' | '.join(map(str,line))+' |' for line in [header,['---']*len(header),*rows])

def article(target,slug,title,summary,section,region,stamp,cover,body):
    if not re.fullmatch('[a-z0-9-]+',slug): raise ValueError('Invalid article slug')
    fields=dict(title=title,description=summary,category=section,tags=[region,section],
                image='/game/'+cover,draft=False)
    values='\n'.join(k+': '+json.dumps(v,ensure_ascii=False) for k,v in fields.items())
    write(target/(slug+'.md'),f'---\n{values}\npublished: {date.fromisoformat(stamp)}\n---\n\n{body}\n')

def link(name,url,icon=None,children=None):
    item={'name':name,'url':url}
    if icon: item['icon']='material-symbols:'+icon
    if children: item['children']=[link(*row) for row in children]
    return item

def articles(posts,snapshots):
    overview=[]
    films=[]
    for code in ('cn','jp','global'):
        r=snapshots[code]
        if r['region']!=code: raise ValueError('Wrong server')
        region=SERVERS[code]
        start,end=r['start'],r['end']
        overview.append([f'[{region}](/draws?region={code}&period=7)',start+' 至 '+end,r['reports'],r['pulls'],r['ssr']])
        news,stamp,count,videos=r['news']
        summary=f'{count} 条公告，{videos} 部影像。' if count else f'{videos} 部影像，暂无可核验的文字公告。'
        films.append(f'[{region}最新动态](/news?region={code}) · {summary} [阅读归档](/posts/news-{code}/)')
        art={'cn':'chiyo.webp','jp':'wolf.webp','global':'city.webp'}[code]
        article(posts,'news-'+code,region+' · 官方资讯',summary,'官方资讯',region,stamp,art,
                f'[查看活动与站内播放](/news?region={code})\n\n'+movie_links(news,code))
        rows=[]
        for pool in r['pools']:
            kind,pid=pool['type'],pool['id']
            n=pool['pulls']
            s=pool['rarity']
            name=pool['name']
            path=f'{code}-{end}-{kind}-{pid}'
            label=f'{name} · {region}'
            rows.append([f'[{name}](/posts/{path}/)',pool['reports'],n,s[-2],s[-1]])
            summary=f'本期 {n} 抽，四星 {s[-2]} 次，五星 {s[-1]} 次。'
            query=urlencode(dict(region=code,period=7,day=end,source=12,type=kind,pool=pid))
            body=(f'{region} · {start} 至 {end}　{pool["reports"]} 份日报\n\n'+
                  f'{pool["range"]}。这份汇总涵盖 {pool["first"]} 至 {pool["last"]} 的公开记录。\n\n'+
                  table(['星级','次数','占此池抽数'],[[i+1,v,f'{v*100/n:.2f}%'] for i,v in enumerate(s) if v])+
                  f'\n\n[查看时段、角色与五星间隔](/draws?{query}#draws)　[本服其他卡池](/posts/draws-{code}/)')
            article(posts,path,label,summary,'卡池明细',region,end,art,body)
        summary=f'{r["reports"]} 份日报 · {r["pulls"]} 抽 · 五星 {r["ssr"]} 次'
        body=(f'{start} 至 {end}。同一份日报可能记录多个卡池，分池份数不能相加。\n\n'+
              table(['卡池','日报','抽数','四星','五星'],rows)+
              f'\n\n[查看最新统计](/draws?region={code})　[试算限定观测预算](/atlas?region={code}&book=tools&calc=pull#budget)')
        article(posts,'draws-'+code,region+' · '+end+' 抽卡周报',summary,'抽卡',region,end,art,body)
    latest=max(r['end'] for r in snapshots.values())
    article(posts,'weekly','三服抽卡周报','各服独立统计，按卡池查看抽数、星级和公开样本。','抽卡','三服',latest,
            'chiyo.webp',table(['服区','统计日期','日报','抽数','五星'],overview)+'\n\n'+
            ' · '.join(f'[{SERVERS[c]}分池明细](/posts/draws-{c}/)' for c in snapshots)+
            '\n\n这里只统计自愿分享的抽数。样本构成不同，占比不能用来比较服务器的出货率。')
    article(posts,'news','官方资讯与影像','按服区阅读活动公告、版本预告和影像。','官方资讯','三服',
            max(r['news'][1] for r in snapshots.values()),'field.webp','\n\n'.join(films))

def attach_search(theme,write,git):
    """Keep the pinned search component and feed it our public destinations."""
    from catalog_pages import HINTS
    routes=[
        ['野外奇波','首轮、击败与再刷','/wild#view','捕捉','捕獲','刷新','野外'],
        ['孵化','奇波蛋、六维与天赋','/hatch#view','孵化统计','孵蛋','ふ化'],
        ['抽卡','卡池、五星间隔与结果','/draws#view','抽卡记录','卡池','观测','ガチャ'],
        ['记忆拆封','拆封结果与材料','/memory#view','記憶拆封','记忆','拆封'],
        ['欧非榜','同服同条件排名与本人查询','/rank#boards','排行榜','查榜','我的名次','歐非榜','ランキング'],
        ['封禁观察','本服社区报告','/notices#view','封号','封禁','封鎖'],
        ['官方资讯','活动与公告','/news#view','公告','活动','活動','お知らせ'],
    ]
    groups=[
        ('kibo','奇波','キボ'),('egg','奇波蛋','タマゴ'),('anima','灵子','靈子','アニマ'),
        ('hero','角色','キャラ','人物'),('gear','装备','装備','裝備','武器'),
        ('achieve','成就','実績'),('factor','因子','词条','詞條'),('vehicle','载具','乗り物','載具'),
        ('item','道具','材料','素材','アイテム'),('reading','书籍','書籍'),('talent','家园天赋','家園天賦','天赋'),
        ('codes','兑换码','兌換碼','ギフトコード'),('team','配队','配隊'),('build','配装','配裝'),
        ('guides','攻略','攻略目录'),('map','互动地图','地图','地圖','マップ'),('tools','工具','全部工具'),
        ('work','家园派驻','派驻','家园'),('trade','交易','行情'),('stage','关卡','關卡'),('enemy','敌人','敵人'),
    ]
    for key,name,*aliases in groups:
        routes.append([name,'攻略图鉴','/atlas?book='+key+'#view',name+'图鉴',*aliases])
    for title,category,path in json.loads((APP/'tools.json').read_text(encoding='utf8')):
        routes.append([title,HINTS.get(title,(category,))[0],path,category])
    # Titles match the existing localized tool actions in web/page.cpp.
    labels=json.loads((APP/'search-labels.json').read_text(encoding='utf8'))
    pages={
        '野外奇波':('首輪、擊敗與再刷','初回・討伐・再出現'),
        '孵化':('奇波蛋、六維與天賦','タマゴ・素質・特性'),
        '抽卡':('卡池、五星間隔與結果','開催期間・★5間隔・結果'),
        '记忆拆封':('拆封結果與材料','開封結果と素材'),
        '欧非榜':('同服同條件排名與本人查詢','同じサーバー・条件での順位と個人照会'),
        '封禁观察':('本服社群報告','このサーバーの報告'),
        '官方资讯':('活動與公告','イベント・お知らせ')
    }
    for row in routes:
        title,detail,path,*extra=row
        tw,ja=labels[title]
        if title in pages:
            dt,dj=pages[title]
        elif detail=='攻略图鉴':
            dt,dj=labels[detail]
        else:
            dt,dj=[a+' · '+b for a,b in zip(labels['工具'],labels[extra[0]])]
        row[3:3]=[tw,dt,ja,dj]
    rankings="""import {codes,label} from "./ranking/catalog.mjs";
import {aliases} from "./ranking/criteria.mjs";
console.log(JSON.stringify(codes.map(code=>[
 label("zh-CN",code),"欧非榜 · "+code,"/rank?code="+code+"#boards",
 label("zh-TW",code),"歐非榜 · "+code,label("ja-JP",code),"運ランキング · "+code,code,...aliases(code)
])));"""
    routes.extend(json.loads(subprocess.check_output(['node','--input-type=module','-e',rankings],cwd=APP)))
    if not all(all(isinstance(s,str) and s for s in r) and r[2].startswith('/') for r in routes):
        raise ValueError('Invalid public search destination')
    base=Path('src/components/organisms/navigation')
    write(theme/base/'game-search.json',json.dumps(routes,ensure_ascii=False,separators=(',',':')))
    write(theme/base/'discovery.ts',(APP/'discovery.ts').read_text(encoding='utf8'))
    source=git('show','HEAD:'+(base/'Search.svelte').as_posix())
    source=source.replace('import type { SearchResult }','import { searchGame } from "./discovery";\nimport type { SearchResult }')
    start=source.index('const fakeResult: SearchResult[]')
    source=source[:start]+source[source.index('\n];',start)+3:]
    start=source.index('const search = async')
    source=source[:start]+"""let requestNumber=0;
const search = async (keyword: string, isDesktop: boolean): Promise<void> => {
    const request=++requestNumber;
    if(!keyword.trim()){
        setPanelVisibility(false,isDesktop);
        result=[];
        return;
    }
    let direct:SearchResult[]=[],articles:SearchResult[]=[];
    const commit=()=>{
        if(request!==requestNumber||keyword!==(isDesktop?keywordDesktop:keywordMobile))return;
        const urls=new Set<string>();
        result=[...direct,...articles].filter(r=>{
            if(urls.has(r.url))return false;
            urls.add(r.url);
            return true;
        });
        setPanelVisibility(result.length>0,isDesktop);
    };
    searchGame(keyword,(rows)=>{direct=rows;commit();});
    if(import.meta.env.PROD && window.pagefind?.search){
        try{
            const response=await window.pagefind.search(keyword);
            articles=await Promise.all(response.results.map((item)=>item.data()));
            commit();
        }catch{ /* The same-origin game dictionary works without Pagefind. */ }
    }
};

"""+source[source.index('onMount(() => {',start):]
    # Search shortcuts even if Pagefind is slow or unavailable.
    source=source.replace('let initialized = $state(false);','let initialized = $state(true);')
    source=source.replace('import { searchGame }','import { searchGame, searchControls, rememberSearch }')
    source=source.replace('const cleanupCallbacks: (() => void)[] = [];',"""const cleanupCallbacks: (() => void)[] = [searchControls(
        ()=>{closeSearchPanel();isDesktopSearchExpanded=false;},
        (value,wide)=>{keywordDesktop=wide?value:"";keywordMobile=wide?"":value;}
    )];""")
    source=source.replace('blurTimer = setTimeout(() => {','blurTimer = setTimeout(() => {\n\t\tif (document.getElementById("search-panel")?.contains(document.activeElement))return;')
    source=source.replace('event.preventDefault();\n\tcloseSearchPanel();','event.preventDefault();\n\trememberSearch(result.find(item=>item.url===url)?.meta.title);\n\tcloseSearchPanel();')
    source=source.replace('bind:value={keywordMobile}', 'bind:value={keywordMobile} oninput={() => {keywordDesktop="";}} aria-label={i18n(I18nKey.search)}')
    source=source.replace('bind:value={keywordDesktop}', 'bind:value={keywordDesktop} oninput={() => {keywordMobile="";}} aria-label={i18n(I18nKey.search)}')
    source=source.replace('setPanelVisibility(result.length>0,isDesktop);','setPanelVisibility(result.length>0 && isDesktopSearchExpanded,isDesktop);')
    write(theme/base/'Search.svelte',source+'\n')

def prepare(theme,cache,origin):
    def git(*args):
        return subprocess.check_output(['git','-C',str(theme),*args]).decode('utf8').strip()
    if git('rev-parse','HEAD')!=PIN or git('branch','--show-current') or not (theme/'.git').is_file():
        raise ValueError('Use a separate detached worktree at '+PIN)
    if not urlsplit(origin).hostname or not origin.endswith('/') or urlsplit(origin).scheme not in ('http','https'):
        raise ValueError('Invalid site origin')
    marker=theme/'.mizuki-daily'
    if not marker.exists():
        if git('status','--porcelain','--','src','public'): raise ValueError('Worktree contains edits')
        write(marker,PIN)
    if marker.read_text('utf8')!=PIN: raise ValueError('Unexpected staging tree')
    snapshots={code:json.loads((cache/'public'/(code+'.json')).read_text('utf8')) for code in SERVERS}
    assets=json.loads((cache/'game/manifest.json').read_text('utf8'))
    for name,entry in assets.items():
        img=cache/'game'/name
        if name not in ART or ART[name]!=entry['url'] or entry['sha256']!=sha256(img.read_bytes()).hexdigest():
            raise ValueError('Art does not match its source manifest')
        verified_image(name,img.read_bytes())
    for name in ['field.webp','valley.webp','wolf.webp','city.webp','chiyo.jpg','hero.webp','pet.webp']:
        if name not in assets: raise ValueError('Missing game asset '+name)
    for part in ['src/content/posts','public/images','public/assets/music','public/pio','public/assets/anime',
                 'public/assets/desktop-banner','public/assets/mobile-banner','public/assets/projects']:
        source=theme/part
        target=theme/'.mizuki-examples'/part
        if source.exists() and not target.exists():
            target.parent.mkdir(parents=True,exist_ok=True)
            source.rename(target)
    game=theme/'public/game'
    game.mkdir(exist_ok=True)
    for source in [*(cache/'game').glob('names-*.json'),cache/'game/rulebook.json',cache/'game/encounters.json']:
        shutil.copyfile(source,game/source.name)
    shutil.copytree(cache/'game/portraits',game/'portraits',dirs_exist_ok=True)
    for name in assets: shutil.copyfile(cache/'game'/name,game/name)
    # Preserve the verified 4K original, but don't fetch it just to show a
    # post thumbnail or the wallpaper. Use Mizuki's pinned image pipeline.
    subprocess.run(['node','-e',"""
const sharp = require('sharp');
sharp('public/game/chiyo.jpg').resize({width:1920, withoutEnlargement:true})
    .webp({quality:88}).toFile('public/game/chiyo.webp')
    .catch(error=>{console.error(error);process.exitCode=1});
"""],cwd=theme,check=True)
    write(game/'art.json',json.dumps({entry['url']:'/game/'+('chiyo.webp' if name=='chiyo.jpg' else name)
                                     for name,entry in assets.items()},sort_keys=True))
    def config(name,obj):
        write(theme/'src/config/overrides'/(name+'.ts'),'export default '+json.dumps(obj,ensure_ascii=False,indent=2)+';\n')
    scenes={'desktop':['/game/wolf.webp','/game/chiyo.webp','/game/valley.webp'],
            'mobile':['/game/wolf.webp','/game/field.webp','/game/city.webp']}
    config('siteConfig',dict(title='蓝源日报',subtitle='蓝色星原：旅谣',lang='zh_CN',siteURL=origin,
        navbarTitle=dict(text='蓝源日报',icon='game/pet.webp',logo='game/pet.webp'),
        favicon=[{'src':'/game/pet.webp'}],
        featurePages={key:key in FEATURES for key in 'anime diary friends projects skills timeline albums devices aiTools'.split()},
        banner=dict(src=scenes,homeText=dict(title='蓝源日报',subtitle=['蓝色星原：旅谣','旅行者的奇波观察日记','野外发现、孵化与观测记录']))))
    config('fullscreenWallpaperConfig',dict(src=scenes))
    config('profileConfig',dict(avatar='/game/hero.webp',name='蓝源日报',bio='蓝色星原：旅谣 · 玩家社区',links=[]))
    config('sidebarLayoutConfig',dict(components=dict(right=['calendar','categories'])))
    config('announcementConfig',dict(title='统计说明',content='日报按游戏服区分别统计。野外和孵化在本服凌晨四点结算，抽卡和记忆拆封按自然日统计。',link=dict(text='了解数据与隐私',url='/about/')))
    for key in ['musicPlayer','pio','comment','license']:
        config(key+'Config',dict(enable=False))
    config('navBarConfig',dict(links=[
       link('首页','/','home-rounded'),link('资讯','/news','article-outline'),
       link('日报','/wild','calendar-month-rounded',[
          ('野外奇波','/wild'),('孵化','/hatch'),('抽卡','/draws'),('记忆拆封','/memory'),('欧非榜','/rank'),('封禁观察','/notices'),('观测日记','/diary/')]),
       link('攻略图鉴','/atlas','menu-book-rounded',[
          ('攻略目录','/friends/'),('奇波图鉴','/atlas?book=kibo'),('装备图鉴','/devices/'),('角色图鉴','/atlas?book=hero'),('配队','/atlas?book=team'),('配装','/atlas?book=build'),
          ('攻略','/atlas?book=guides'),('成就','/atlas?book=achieve'),('兑换码','/atlas?book=codes'),('全部资料','/atlas?book=all')]),
       link('工具','/atlas?book=tools','construction-rounded',[
          ('工具目录','/projects/'),('全部工具','/atlas?book=tools'),('互动地图','/atlas?book=map'),('抽卡复盘','/atlas?book=tools&calc=drawlog'),
          ('家园派驻','/atlas?book=work'),('交易','/atlas?book=trade')]),
       link('归档','/archive/','archive-outline-rounded',[
          ('全部归档','/archive/'),('公告时间线','/timeline/'),('游戏图集','/albums/'),('关于日报','/about/')])]))
    layout='src/layouts/Layout.astro'
    clean=git('show','HEAD:'+layout)
    clean,n=re.subn(r'<AnalyticsScripts\b[^>]+/>','',clean)
    clean,m=re.subn(r'<noscript\s*><iframe\s+src="https://www\.googletagmanager\.com/[^"]+"[^>]*></iframe></noscript\s*>','',clean)
    if (n,m)!=(1,1): raise ValueError('Recheck upstream analytics integration')
    clean=clean.replace('import AnalyticsScripts from "./partials/AnalyticsScripts.astro";','')
    # Bootstrap Mizuki's palette before HeadTags reads the saved preference.
    # With scripting disabled, active tabs still use the configured hue.
    hue='configHue,\n\t\t\t\t"page-width":'
    if clean.count(hue)!=1: raise ValueError('Recheck Mizuki global theme variables')
    clean=clean.replace(hue,'hue: configHue,\n\t\t\t\t'+hue)
    # Keep Mizuki's Zen Maru and its built-in system CJK fallback. Do not
    # send the secondary 4.9 MB face (no standalone web licence in the pin).
    clean=clean.replace('{customFontsEnabled && <Font cssVariable="--font-cjk" />}','')
    settings='astro.config.mjs'
    fonts=git('show','HEAD:'+settings)
    start=fonts.index('{\n\t\t\t\t\tname: "Loli",')
    stop=fonts.index('\n\t\t\t]',start)
    # Group only Mizuki's shared statically imported utilities. Inline
    # initialization and component entry order stay with Astro. Vite 8
    # shares these bindings across pages and all of the Svelte islands.
    block='\n\t\t\trollupOptions: {\n'
    if fonts.count(block)!=1: raise ValueError('Recheck Mizuki output configuration')
    config=r"""
                output: {
                    codeSplitting: {
                        groups: [{
                            name: 'mizuki-common',
                            test: /\/src\/(?:i18n\/translation|utils\/(?:date-utils|navigation-utils|url-utils)|components\/features\/toc\/utils\/(?:japanese-katakana|toc-utils))\.ts$/,
                        }],
                    },
                },
"""
    fonts=(fonts[:start]+fonts[stop:]).replace(block,block+config)
    write(theme/settings,fonts+'\n')
    # The disabled floating player still mounts a window-level volume handler
    # that consumes Enter and Space on unrelated links and controls.
    clean,n=re.subn(r'<MusicPlayer\s+client:idle\s*/>', '', clean)
    if n!=1: raise ValueError('Recheck upstream player keyboard binding')
    clean=clean.replace('import MusicPlayer from "@components/widgets/music-player/MusicPlayer.svelte";','')
    write(theme/layout,clean+'\n')
    head='src/layouts/partials/HeadTags.astro'
    write(theme/head,re.sub(r'<link rel="preconnect" href="https://api.iconify.design"[^>]*>','',git('show','HEAD:'+head))+'\n')
    for file in ('src/components/misc/IconifyLoader.astro','src/utils/icon-loader.ts'):
        write(theme/file,git('show','HEAD:'+file).replace(
            'https://code.iconify.design/iconify-icon/3-latest/iconify-icon.min.js','/ui/iconify-icon.min.js')+'\n')
    # The theme binds every Markdown image to Fancybox. A portrait inside
    # a link, button or disclosure belongs to that control. Album triggers
    # remain explicit so their original navigation and zoom are preserved.
    swup='src/scripts/core/swup-config.ts'
    selectors=git('show','HEAD:'+swup)
    article='.custom-md img:not(.image-grid img):not(.card-wiki-link img)'
    if selectors.count(article)!=1: raise ValueError('Recheck Mizuki album selectors')
    write(theme/swup,selectors.replace(article,article+':not(.no-lightbox, a img, button img, summary img, [data-daily] img)')+'\n')
    # The dynamic routes mount into the same shell as the About page.
    # Let Astro resolve its original components, scoped styles and icon set.
    about='src/pages/about.astro'
    source=git('show','HEAD:'+about)
    if source.count('<MainGridLayout title={title}>')!=1: raise ValueError('Recheck theme slot')
    shutil.copyfile(APP/'theme-parts.astro',theme/'src/components/DailyParts.astro')
    write(theme/about,source.replace('---\n','---\nimport DailyParts from "@components/DailyParts.astro";\n',1)
        .replace('<MainGridLayout title={title}>','<MainGridLayout title={title}>\n    <DailyParts />')+'\n')
    navbar='src/components/organisms/navigation/Navbar.astro'
    original=git('show','HEAD:'+navbar)
    write(theme/navbar,original.replace('justify-between px-4','justify-between px-1 md:px-4')
        .replace('px-5 font-bold','px-1 md:px-5 font-bold')+'\n')
    write(theme/'src/content/spec/about.md','''# 蓝源日报

《蓝色星原：旅谣》玩家社区。本站数据来自自愿分享的匿名日报和公开攻略资料。官方资讯按原发布服区与日期展示，版本和活动安排以游戏公告为准。

## 如何阅读日报

奇波和孵化按本服凌晨四点结算，抽卡与拆封按自然日结算。公开样本从一份起显示，没有记录的时段保留为空。相同日报可能同时涉及多个类别，不要把各组份数相加。

## 数据与隐私

切换服区后再看统计范围。在插件中关闭对应分享可以停止后续上报。个人进度、地图勾选与清单按所选存档保存在当前浏览器，清除浏览器数据会丢失这些标记。公开日报不提供玩家身份查询。

## 制作与许可

网站采用 Mizuki 主题和 shadcn/ui 表格与内容组件。导航、表单、读数、资讯图组与进化对比等交互采用 Lucian UX/UI Prompt 组件。角色面板和分享图沿用 Genshin Build Card 与喵喵插件的版式。原作者保留其权利。游戏名称、图像及影像归相应权利方。本站为非官方社区项目。

[主题许可](/game/Mizuki-LICENSE.txt) · [组件说明](/game/NOTICE.txt) · [统计归档](/archive/)
''')
    configure(theme, snapshots, write, git)
    attach_search(theme,write,git)
    articles(theme/'src/content/posts',snapshots)
    shutil.copyfile(theme/'LICENSE',game/'Mizuki-LICENSE.txt')
    write(game/'NOTICE.txt','Mizuki · LyraVoid/Mizuki @ '+PIN+
          '\nAdapted configuration, content, game assets, navigation spacing, and service integration for 蓝源日报.\n'+
          'Theme license and component notices are included. Game art belongs to its original owners.\n'+
          'Miyuki UI, shadcn/ui, Lucian UX/UI Prompt by Seokwoooo.\nGenshin Build Card by Gumakulka, astrbot_plugin_miao by YSER14.\n'+
          '\n'.join('/ui/'+name+'-LICENSE.txt' for name in ['lucide-react','chart.js','daisyui','leaflet','tailwindcss','html-to-image','iconify-icon','icons','miyuki','lucian','shadcn','showcase']))

if __name__=='__main__':
    cli=argparse.ArgumentParser()
    cli.add_argument('theme',type=Path)
    cli.add_argument('cache',type=Path)
    cli.add_argument('--origin',required=True)
    args=cli.parse_args()
    prepare(args.theme.resolve(),args.cache.resolve(),args.origin)
