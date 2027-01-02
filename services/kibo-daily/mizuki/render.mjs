import {load} from 'cheerio';
import {localizeShell} from './theme-text.mjs';
import {dailyParts, mountParts} from './theme-parts.mjs';
import {tables,skillLevels} from './matrix.mjs';
import {present,front,newsCard} from './sections.mjs';
import {charts} from './charts.mjs';
import {guide} from './guide.mjs';
import {recipeReference} from './memory-plan.mjs';
import {poolContent} from './calendar-view.mjs';

const DEFAULTS = {
  '/wild':'野外奇波','/draws':'抽卡统计','/hatch':'奇波孵化','/memory':'记忆拆封',
  '/notices':'封禁观察','/news':'官方资讯','/atlas':'图鉴与攻略','/':'蓝源日报'
};

// Apply named daisyUI parts to the native calculator controls. Retaining the
// actual fields preserves form encoding, min/max, multiple values, and POSTs.
function forms($, root) {
  root.find('form').addClass('not-prose flex flex-wrap items-end gap-3 py-3 min-w-0');
  root.find('fieldset').addClass('du-fieldset min-w-0 w-full');
  root.find('legend').addClass('du-fieldset-legend');
  root.find('label:has(input:not([type=hidden])),label:has(select),label:has(textarea)')
    .addClass('flex flex-wrap gap-2 items-center min-w-0 max-w-full');
  root.find('select').addClass('du-select max-w-full min-w-0');
  root.find('textarea').addClass('du-textarea w-full');
  root.find('input').each((_,field)=>{
    const kind=field.attribs.type||'text';
    const parts={hidden:'',checkbox:'du-checkbox',radio:'du-radio',range:'du-range',file:'du-file-input',
      button:'du-btn',reset:'du-btn',submit:'du-btn du-btn-primary'};
    if (kind!=='hidden' && !$(field).is('.du-toggle')) $(field).addClass((parts[kind]||'du-input')+' max-w-full min-w-0');
  });
  root.find('button:not(.du-tab)').addClass('du-btn');
  root.find('form button:not([type]),button[type=submit]').addClass('du-btn-primary');
  root.find('.cal label,.lookup label').addClass('flex-1');
  root.find('.cal,.lookup,.finder-entry').addClass('items-center');
}

function materials($, root) {
  skillLevels($,root);
  tables($,root);
  root.find('details').each((_,node)=>{
    const details=$(node), summary=details.children('summary').first();
    if (!summary.length) return;
    details.addClass('du-collapse du-collapse-arrow bg-base-200 my-2');
    summary.addClass('du-collapse-title font-semibold cursor-pointer');
    const pane=$('<div class="du-collapse-content"></div>');
    pane.append(details.contents().not(summary));
    details.append(pane);
  });
  root.find('img:not([loading])').attr('loading','lazy');
  root.find('img').attr('referrerpolicy','no-referrer').addClass('max-w-full object-contain');
  root.find('.metric img').addClass('w-14 h-14 shrink-0');
  root.find('.overview,.draw-metrics,.brief,.week-compare,.stats-grid')
    .addClass('grid grid-cols-1 sm:grid-cols-2 xl:grid-cols-2 gap-2 not-prose my-4');
  root.find('.metric').addClass('du-stat min-w-0');
  root.find('.metric img').addClass('du-stat-figure');
  root.find('.metric h3').addClass('du-stat-title');
  root.find('.metric p').addClass('du-stat-value');
  root.find('.metric>span').addClass('du-stat-desc');
  root.find('.banner-list,.draw-items .items,.egg-results').addClass('grid grid-cols-1 sm:grid-cols-2 gap-4');
  root.find('.panel-title,.scope,.study-heading,.hour-key,.context,.brief>*,.catch-gap,.hour-mix,.article-meta-wrap,.category-bar-items,.home-category-bar')
    .addClass('flex flex-wrap items-center gap-2');
  root.find('.panel-title>span,.scope .range,.source-credit,.muted,.note').addClass('text-sm');
  root.find('.panel-title>h2,.scope>h2').addClass('shrink-0 max-w-full');
  root.find('.segment,.labor-links,.pager,.tool-links,.related,.language>div,.atlas-links,.key-row,.resources,.source-links')
    .addClass('not-prose flex flex-wrap gap-2 items-center my-3');
  root.find('.segment a,.pager a,.labor-links a,.category-bar-item a,.language>div a,.atlas-locale a,.atlas-links a,.shelf a,.tool-links a,.atlas-path a,.finder-grid a,.resources a, a.atlas-action, a.grade-link')
    .addClass('du-btn du-btn-sm not-prose');
  root.find('a.du-btn,a.du-card,a.pet,a.du-stat,a.specimen').addClass('no-styling');
  root.find('.du-btn[aria-current]:not([aria-current=false]),.du-btn.selected,.du-btn.active')
    .addClass('du-btn-active du-btn-primary');
  root.find('.panel-title h2').addClass('flex-1');
  root.find('.report-data,section[id],article[id],div[id]').addClass('scroll-mt-24');
  root.find('.pagination,.press-heading,.channels,.tier-bar,.tier-find,.tier-options,.tier-band,.tier-cards,.tier-cards label,.credits,.film-caption').addClass('flex items-center flex-wrap gap-2 my-2 not-prose');
  root.find('.pagination a,.page-number').addClass('du-btn du-btn-sm no-styling');
  root.find('.page-number.current').addClass('du-btn-active du-btn-primary');
  root.find('.tier-band').addClass('du-card du-card-side bg-base-200 p-3 flex-nowrap');
  root.find('#my-board,#candidates,.tier-options,.tier-controls').addClass('w-full min-w-0');
  root.find('.tier-cards').addClass('gap-3');
  root.find('.tier-cards label').addClass('cursor-pointer');
  root.find('.reel').addClass('du-card gap-2 no-styling');
  root.find('.credits>*').addClass('block');
  root.find('.pet-name span,.tile .rank,.tile .tag,.atlas-card span,.atlas-card b,.tile .tile-count,.tile .pet-name small').addClass('block');
  root.find('.incidence,.talent-lines li,.hour-table li,.labor-legend,.week-compare>div,.draw-items article,.brief article,.weekly-list article,.tile .pet-name,.tile .total,.eggbook li,.job-result summary,.banner-list article')
    .addClass('flex gap-2 flex-wrap items-center');
  root.find('.brief article,.banner-list article,.weekly-list article,.tile').addClass('du-card p-3 gap-2');
  root.find('a,button').filter((_,e)=>!$(e).text().trim() && !$(e).find('img,svg').length &&
    !!(e.attribs['aria-label']||e.attribs.title)).each((_,e)=>$(e).text(e.attribs['aria-label']||e.attribs.title));
  root.find('.atlas-locale,.filters,.atlas-nav,.tool-nav').addClass('not-prose');
}

function bind($, root) {
  charts($,root);
  guide($,root);
  root.find('script,style,link,object,embed,svg,.ico,.water,.post-trace,.turning-page').remove();
  root.find('canvas:not([data-line])').remove();
  root.find('[style]').removeAttr('style');
  root.find('*').each((_,e)=>{
    for (const key of Object.keys(e.attribs)) {
      if (/^on/i.test(key)||key==='srcdoc'||key==='data-icon') $(e).removeAttr(key);
    }
  });
  forms($,root);
  materials($,root);
  root.find('.du-btn:has(img)').addClass('h-auto py-1');
  root.find('.du-btn>img:not(.element)').addClass('size-8 shrink-0 no-lightbox');
  root.find('.stages>.du-btn>img').attr({width:'32',height:'32'});
  return root;
}

// Use the same Lucian 050 component for every subsequent page of the
// Mizuki post list. Keep the category, tag and post links keyboard accessible.
function archivedPosts($) {
  const list=$('main #post-list-container'),cards=list.children('.card-base');
  if(!cards.length)return;
  const feed=$('<div class="journal-feed"></div>');
  for(const el of cards){
    const card=$(el),copy=card.children('div').first(),headline=copy.children('a').first();
    const title=headline.text().trim(),url=headline.attr('href');
    if(!title||!url?.startsWith('/')||url.startsWith('//'))return;
    const info=copy.children('div').first(),date=info.children().first().text().trim();
    const category=info.find('a[href*="category="]').first();
    const tags=copy.find('a[href*="tag="]');
    const names=tags.map((_,e)=>$(e).text().replace(/^\s*#\s*/,'').trim()).get();
    const art=card.find('img').first().attr('src'),facts=[copy.children('.text-75').text().trim()];
    const story=newsCard($,{url,title,date,art,facts,lang:$('html').attr('lang')||'zh-CN',
      categories:[category.text().trim()||names[0],...names.slice(0,1)]});
    const links=category.add(tags);
    if(links.length){
      const group=$('<div data-slot="item-actions" class="flex flex-wrap items-center gap-2"></div>');
      group.append(links.attr('class','du-btn du-btn-xs du-btn-soft no-styling').each((_,link)=>{
        const a=$(link);
        a.text(a.text().trim());
      }));
      // The tag and category links may share a label but have distinct scopes.
      story.find('.u050-body').append(group.addClass('mt-2'));
    }
    feed.append(story);
  }
  list.attr('data-journal','').empty().append(feed);
}

export function prepareTemplate(html,archive=false) {
  if(archive&&html.includes('id="post-list-container"')){
    const doc=load(html);
    archivedPosts(doc);
    html=doc.html();
  }
  if(html.includes('<table')){
    // Apply the same shadcn component slots to Markdown posts as daily reports.
    const doc=load(html);
    for(const block of doc('main .custom-md:has(table)')){
      const root=doc(block);
      root.find('.table-wrapper > table:only-child').each((_,el)=>doc(el).parent().replaceWith(el));
      tables(doc,root);
    }
    html=doc.html();
  }
  // Load our integration assets once. The page shell, PageHeader,
  // Markdown, Profile, Navigation, Swup and content rails come from Mizuki.
  return html.replace(/<script\b[^>]*>[^<]*googletagmanager\.com[^<]*<\/script>/gi,'')
    .replace(/<noscript>\s*<iframe[^>]*googletagmanager\.com[^>]*><\/iframe>\s*<\/noscript>/gi,'')
    .replaceAll('https://code.iconify.design/iconify-icon/3-latest/iconify-icon.min.js','/ui/iconify-icon.min.js')
    .replace(/<link[^>]*https:\/\/api\.iconify\.design[^>]*>/g,'')
    .replace(/<\/head>/, '<link rel="stylesheet" href="/ui/components.css?ux=24"><link rel="stylesheet" href="/ui/lucian-shell.css?ux=24"><script type="module" src="/ui/client.mjs?ux=24"></script></head>')
    .replace(/<head>/, () => {
      const images=new Set();
      for(const [,media,src] of html.matchAll(/<source media="(\((?:min|max)-width: [\d]+px\))" srcset="(\/game\/[\w.-]+\.webp)"[^>]*>\s*<img [^>]*fetchpriority="high"/g)){
        images.add('<link rel="preload" as="image" href="'+src+'" media="'+media+'" fetchpriority="high">');
      }
      // Tailwind's original border reset has to survive navigation, even
      // while a separate route's CSS is in flight. Preserve focus outlines.
      const reset='<style>@layer properties, theme, base, components, utilities;@layer base{*,:after,:before,::backdrop{box-sizing:border-box;border:0 solid;margin:0;padding:0}}</style>';
      return '<head>'+reset+[...images].join('')+'<script defer src="/ui/icon-data.js"></script><script defer src="/ui/iconify-icon.min.js"></script>';
    });
}

export function shell(doc, title, path) {
  const out=load(doc);
  out('title').text(title+' - 蓝源日报');
  out('meta[name=description],meta[property="og:description"]').attr('content',title+' · 蓝色星原：旅谣');
  out('meta[property="og:title"]').attr('content',title);
  out('meta[property="og:url"],link[rel=canonical]').remove();
  out('#page-overlay-data').attr('data-title',title);
  out('main h1').first().text(title);
  const body=out('main .custom-md').first();
  if (body.length!==1) throw new Error('Mizuki Markdown host missing');
  body.empty().removeAttr('data-pagefind-body').attr({'data-daily':path,'data-pagefind-ignore':''})
    .addClass('min-w-0 break-words');
  return {out,body,parts:dailyParts(out)};
}

export function regionalNavigation($,out,sections=new Map()) {
  if($)$('#menus a.site-page').each((_,el)=>{
    const href=el.attribs.href;
    if (href?.startsWith('/')&&!href.startsWith('//')) sections.set(href.split('?')[0],href);
  });
  const links={};
  const fallback=sections.get('/wild');
  if (!sections.has('/rank') && fallback) {
    const q=new URL(fallback,'http://localhost').searchParams;
    const region=q.get('region')||'jp',lang=$('html').attr('lang')||'zh-CN';
    sections.set('/rank','/rank?'+new URLSearchParams({region,lang})+'#view');
  }
  if (!sections.has('/') && fallback) {
    const home=new URL(fallback,'http://localhost');
    for(const key of [...home.searchParams.keys()]) if (!['region','lang','period'].includes(key)) home.searchParams.delete(key);
    sections.set('/','/'+home.search+'#view');
  }
  out('a[href]').filter((_,el)=>!out(el).closest('[data-daily]').length).each((_,el)=>{
    const url=el.attribs.href;
    let next=sections.get(url);
    if (url.startsWith('/atlas?') && sections.has('/atlas')) {
      const dest=new URL(url,'http://localhost'), base=new URL(sections.get('/atlas'),'http://localhost');
      for (const param of ['region','lang','edition','day'])
        if (!dest.searchParams.has(param) && base.searchParams.has(param)) dest.searchParams.set(param,base.searchParams.get(param));
      next=dest.pathname+dest.search+(dest.hash||'#view');
    }
    if (next) {
      links[url]=next;
      out(el).attr({'href':next,'data-miz-route':url,'data-no-swup':''});
    }
  });
  const lang=($&&$('html').attr('lang'))||new URL(fallback||'/', 'http://localhost').searchParams.get('lang')||'zh-CN';
  out('main [data-daily]').first().attr('data-navigation',JSON.stringify(links)).attr('lang',lang);
  localizeShell(out('html')[0],lang);
}

function frontLinks($,root){
  const bar=$('main .home-category-bar').first();
  if (bar.length) root.prepend(bar.attr('id','view'));
  const tags=$('main .card-tag-cloud').first();
  if (tags.length) root.append(tags.addClass('tool-links'));
  const calendar=$('main .card-tags').first();
  if (calendar.length) root.append(calendar);
  const pager=$('main #pagination').first();
  if (pager.length) root.append(pager.addClass('pager'));
}

// Reuse the current edition's own player, controls and regional links.
// Only identifiers and plain editorial metadata survive a release.
export function appendArchive($,root,clips) {
  if(!Array.isArray(clips)||!clips.length)return;
  const items=root.find('.local-edition[id^="film-"]');
  if(!items.length)return;
  const locale=$('html').attr('lang');
  const label=locale==='ja-JP'?'過去の公式動画':locale==='zh-TW'?'歷期官方影片':'往期官方影像';
  const shelf=$('<details></details>').append($('<summary></summary>').text(label));
  const seen=new Set(items.toArray().map(el=>el.attribs.id));
  for(const {id,title,by,day} of clips) {
    const key='film-'+id;
    if(seen.has(key)||!title||!by||!/^(\d{4}-\d\d-\d\d)?$/.test(day))continue;
    const isTap=/^tap-\d{1,22}$/.test(id),isBili=/^BV[a-zA-Z0-9]{10}$/.test(id);
    if(!isTap&&!isBili&&!/^[a-zA-Z0-9_-]{11}$/.test(id))continue;
    const source=isTap?'https://www.taptap.cn/moment/'+id.slice(4):isBili?
      'https://www.bilibili.com/video/'+id+'/':'https://www.youtube.com/watch?v='+id;
    const seed=items.filter((_,el)=>$(el).find('.play-site').first().attr('href')?.startsWith(
      isTap?'https://www.taptap.cn/':isBili?'https://www.bilibili.com/':'https://www.youtube.com/')).first();
    const edition=(seed.length?seed:items.first()).clone().attr('id',key);
    edition.children().not('header,h3,small.source-credit,nav').remove();
    edition.find('header').empty().append($('<span></span>').text(label));
    if(day)edition.find('header').append(' · ',$('<time></time>').text(day));
    edition.find('h3').text(title).attr('lang',by.includes('韩服')?'ko':by.includes('台服')?'zh-TW':isTap||isBili?'zh-CN':'ja');
    edition.find('.source-credit').text(by);
    edition.find('nav>a').not('[href="#films"]').remove();
    const nav=edition.children('nav').first();
    const player=seed.find('.clip-player').first().clone();
    if(!isTap&&player.length){
      const url=isBili?'https://player.bilibili.com/player.html?bvid='+id+'&p=1&autoplay=0&poster=1':
        'https://www.youtube-nocookie.com/embed/'+id+'?autoplay=0&playsinline=1';
      player.find('template').contents().find('iframe').attr('src',url);
      player.find('.play-site').attr('href',source);
      nav.before(player);
    }else{
      const link=items.find('.play-site').first().clone().attr('href',source);
      if(seed.length)link.text(seed.find('.play-site').first().text());
      else link.text((isTap?'TapTap':isBili?'bilibili':'YouTube')+' ↗');
      nav.before(link);
    }
    shelf.append(edition);
    seen.add(key);
  }
  if(shelf.children('section').length)items.last().after(shelf);
}

// The aggregate pages use a numeric pool ID. The leaderboard uses one
// dated occurrence. Never turn a range into a single day or carry an
// unrelated ID between regions.
export function reportRankLink(rank,group,query,calendar){
  const link=new URL(rank,'https://daily.invalid');
  const q=link.searchParams;
  q.set('group',group);
  if(query){
    const from=query.get('from'),day=query.get('day');
    const single=from?from===day:query.get('period')==='1';
    if(group!=='A'&&single&&/^20\d\d-\d\d-\d\d$/.test(day))q.set('day',day);
    const pass=(key,field,pattern)=>{
      const val=query.get(field);
      if(val&&pattern.test(val))q.set(key,val);
    };
    if(group==='B'){
      pass('world','world',/^[1-9]\d{0,8}$/);
      if(!q.has('world'))pass('species','species',/^[1-9]\d{4,8}$/);
    }else if(group==='C'){
      for(const key of ['egg','species'])pass(key,key,/^[1-9]\d{4,8}$/);
    }else if(group==='D')pass('box','pool',/^181000[123]$/);
    else if(group==='A'&&query.has('pool')){
      const periods=(calendar?.events||[]).filter(e=>e.market===calendar.region&&e.id&&e.occurrence&&
        e.id===Number(query.get('pool'))&&(!Number(query.get('type'))||e.kind===Number(query.get('type')))&&
        e.start&&e.through&&(!from||from<=e.through.slice(0,10))&&(!day||day>=e.start.slice(0,10)));
      if(periods.length===1)q.set('pool',periods[0].occurrence);
    }
  }
  return link.pathname+link.search+'#view';
}
// The legacy report uses a CSS background for heroes. Inline styles are
// discarded by bind(). Resolve the existing filter's typed item ID against
// the published game assets before applying that sanitization.
function drawPictures($,root,portraits){
  root.find('a[href] > .draw-thumb').each((_,el)=>{
    const frame=$(el),link=frame.parent().attr('href');
    if(!link?.startsWith('/draws?'))return;
    const query=new URLSearchParams(link.slice(link.indexOf('?')+1).split('#')[0]);
    const type=query.get('itemType'),id=query.get('item');
    if(type==='1'?!/^1[0-9]{5}$/.test(id):type!=='9'||!/^1[0-9]{4}$/.test(id))return;
    const small=String(8600000+Number(id));
    const source=portraits.has(small)?small:portraits.has(id)?id:'';
    // A future pool can precede its portrait. Fall back to the game's
    // matching catalogue icon, never another character's face.
    const picture=source?'/game/portraits/'+source+'.webp':
      '/game/ui-tex_mainui_icon_'+(type==='1'?'herolist':'soulessence')+'.webp';
    const image=$('<img loading="lazy" decoding="async" alt="" width="48" height="48">');
    image.attr('src',picture).addClass('size-full object-contain no-lightbox');
    frame.empty().addClass('size-10 shrink-0 inline-flex items-center justify-center').append(image);
  });
}

export function render(html, template, path, calendar, clips, crafting, fitting, query, portraits) {
  const $=load(html);
  const root=$('main .report-data').first();
  if (!root.length) throw new Error('Missing report');
  // The hatch scope identifies an egg filter, not the name of the report.
  const heading=path==='/hatch'?($('html').attr('lang')==='ja-JP'?'キボの孵化':DEFAULTS[path]):
    ['/wild','/draws','/memory'].includes(path)&&root.find('.scope>h2').first().text().trim();
  const title=heading || $('h1').first().text().trim() || DEFAULTS[path] || '蓝源日报';
  if (portraits)drawPictures($,root,portraits);
  if (path==='/news') appendArchive($,root,clips);
  if (path==='/') frontLinks($,root);
  if (path==='/draws') poolContent($,root,calendar,$('html').attr('lang')||'zh-CN');
  const langs=$('header .language').first();
  if (langs.length && !root.find('.atlas-locale').length) {
    const group=langs.children('div').first();
    group.addClass('segment').attr('aria-label',langs.find('summary').attr('aria-label')||'语言');
    root.prepend(group);
  }
  const {out,body,parts}=shell(template,title,path);
  regionalNavigation($,out);
  const group=({'/draws':'A','/wild':'B','/hatch':'C','/memory':'D'})[path];
  const rank=JSON.parse(body.attr('data-navigation')||'{}')['/rank'];
  if(group&&rank){
    const name=({'ja-JP':'同じ条件の順位を見る','zh-TW':'查看同類排行'})[$('html').attr('lang')]||'查看同类排行';
    const link=$('<a class="du-btn du-btn-soft du-btn-sm" data-report-rank></a>').attr('href',reportRankLink(rank,group,query,calendar)).text(name);
    (root.find('.segment').first().length?root.find('.segment').first():root).append(link);
  }
  body.attr('lang',$('html').attr('lang')||'zh-CN').append(bind($,root).html());
  mountParts(out,body,parts);
  present(out,body,path,$('#post-cover').attr('src'),query?.get?.('book'));
  if(fitting){
    const place=body.find('#entries .atlas-links').first();
    if(place.length)place.after(out('<div id="try-build" class="scroll-mt-28"></div>').attr('data-try-build',JSON.stringify(fitting)));
  }
  if(crafting){
    const slot=out('<div id="materials" class="scroll-mt-28"></div>').attr('data-crafting',JSON.stringify(crafting));
    slot.append(recipeReference(out,crafting));
    const header=body.find('#banners').first();
    if(header.length)header.before(slot);else body.append(slot);
  }
  return out.html();
}

export function renderHome(html, template, calendar) {
  const $=load(html), out=load(template);
  const list=out('#post-list-container');
  const seed=list.children('div').first().clone();
  if (!seed.length || !$('main .recent-post-item').length) throw new Error('No edition');
  list.empty().attr('data-daily','/');
  regionalNavigation($,out);
  const filters=$('main .home-category-bar').first().attr('id','view');
  const langs=$('header .language>div').first().addClass('segment');
  const local=$('html').attr('lang');
  const [play,retry]=local==='ja-JP'?['公式背景動画','再試行']:local==='zh-TW'?['官方封面影片','重新載入']:['官方封面视频','重试视频'];
  const movie=$('<label class="flex items-center gap-2 cursor-pointer" hidden><input type="checkbox" class="du-toggle du-toggle-primary du-toggle-sm"><span></span></label>');
  movie.find('input').attr({'data-cover':'https://webstatic.manjuu.com/web/static/azurpromilia.manjuu.com/assets/olneko6wmybek4ip.mp4','data-retry':retry});
  movie.find('span').text(play);
  filters.append(langs,movie);
  if (filters.length) {
    poolContent($,filters,calendar,local||'zh-CN',true);
    filters.addClass('flex flex-wrap gap-2 items-center scroll-mt-24');
    filters.find('#category-bar').addClass('flex flex-wrap items-center gap-2');
    filters.find('a.category-bar-more').addClass('du-btn du-btn-sm du-btn-soft');
    filters.find('.segment').attr('aria-label',$('header .language summary').attr('aria-label')||'语言');
    bind($,filters);
    list.append(seed.clone().empty().addClass('p-4 mb-4').append(filters.toString()));
  }
  const digest=out('<div class="journal-feed"></div>');
  $('main .recent-post-item').each((i,e)=>{
    const src=$(e);
    const link=src.find('a.article-title'), title=link.text().trim();
    const url=link.attr('href');
    const date=src.find('time').first().text().trim();
    const categories=src.find('.original').map((_,c)=>$(c).text()).get();
    const art=src.find('img.post_bg').first().attr('src');
    const facts=src.find('.article-meta__tags').map((_,tag)=>
      $(tag).clone().find('.tags-punctuation').remove().end().text().trim()).get().filter(Boolean);
    if(!title||!url||!url.startsWith('/')||url.startsWith('//'))return;
    const story=newsCard(out,{url,title,art,date,categories,facts,lang:local||'zh-CN'});
    if(i===0)story.find('.u050-img img').attr('loading','eager');
    digest.append(story);
  });
  if(digest.children().length)list.append(digest);
  const extras=$('main .report-data.extras').first();
  if (extras.length) {
    const tags=$('main .card-tag-cloud').first();
    if (tags.length) extras.append(tags.addClass('tool-links'));
    list.append(seed.clone().empty().addClass('p-4 mt-4').append(bind($,extras).toString()));
  }
  const older=$('main #pagination,main .pager').first().addClass('pager');
  older.find('.pagination').addClass('flex gap-3 items-center');
  const pagination=out('main a[href="/2/"]').first().parent().parent();
  if (older.length) bind($,older.attr('data-daily','/'));
  if (pagination.length) pagination.replaceWith(older.toString());
  else if (older.length) list.append(older.toString());
  front(out,list);
  return out.html();
}
