// shadcn/ui New York v4 Card, Item, Badge, Button, Field and Empty, MIT.
// Lucian UX/UI Prompt #425, #426, #228, #092. Use the journal's actual
// headings, controls, illustrations and dates in place of sample content.
import {glyphs} from './.cache/table-ssr.mjs';
import {content} from './vendor/lucian/content.mjs';

const covers={
  '/wild':['PawPrint','field'], '/hatch':['Egg','wolf'], '/draws':['Sparkles','valley'],
  '/memory':['Layers','chiyo'], '/news':['Newspaper','city'], '/notices':['ShieldAlert','harbor'],
  '/rank':['Trophy','city'], '/atlas':['BookOpen','valley']
};
const atlas={hero:'UserRound',kibo:'PawPrint',map:'MapPinned',egg:'Egg',tools:'Settings2',home:'ShoppingBag',
  talent:'Star',factor:'Sparkles',build:'Swords',gear:'Swords',anima:'Layers',achieve:'Award',team:'Users',codes:'Gift'};
const topics={
  clock:'Clock',trend:'ChartLine',axes:'Orbit',traits:'Sparkles',labor:'Boxes',study:'FlaskConical',
  banners:'Layers',pool:'Sparkles',forms:'PawPrint',sources:'Library',boards:'Trophy',showcase:'Images',
  mine:'Medal',materials:'Boxes',entries:'BookOpen',about:'Info',evolution:'Route',value:'Coins',
  stats:'ChartLine',hour:'Clock',records:'ScrollText',scores:'Medal',types:'Tags',budget:'Coins',
  map:'MapPinned',reports:'ScrollText',species:'PawPrint',history:'CalendarRange',skills:'Swords'
};
// In-game menu, inventory, incubator and collection assets as referenced by
// Azur Promilia Wiki. Action affordances use the library's own marks.
const artKeys={
  "PawPrint": "pet.webp",
  "Egg": "ui-tex_icon_petegg_feng03.webp",
  "BookOpen": "ui-tex_icon_readings_charlulu03.webp",
  "Library": "ui-tex_icon_readings_charlulu03.webp",
  "Boxes": "ui-tex_mainui_icon_bag.webp",
  "UserRound": "ui-tex_mainui_icon_herolist.webp",
  "Users": "ui-tex_mainui_icon_team.webp",
  "MapPinned": "ui-tex_mainui_icon_map.webp",
  "Map": "ui-tex_mainui_icon_map.webp",
  "ShoppingBag": "ui-tex_mainui_icon_homecenter.webp",
  "Home": "ui-tex_mainui_icon_home.webp",
  "Orbit": "ui-tex_pet_icon_dna.webp",
  "Layers": "ui-tex_mainui_icon_soulessence.webp",
  "Swords": "ui-tex_icon_equipment_item_weapon_4_1.webp",
  "Gift": "ui-tex_icon_item_gift_4_100.webp",
  "Star": "ui-tex_icon_item_gift_4_100.webp",
  "Coins": "ui-tex_icon_currency_home_01.webp",
  "Sparkles": "ui-tex_mainui_icon_herolist.webp",
  "Heart": "ui-tex_icon_item_hp_01.webp",
  "Settings2": "ui-tex_icon_homebuilding_armorcraftingbench_l2.webp",
  "Newspaper": "ui-tex_icon_readings_charlulu03.webp",
  "Award": "ui-tex_icon_item_expitemhero04.webp",
  "Trophy": "ui-tex_icon_item_gift_4_100.webp",
  "FlaskConical": "ui-tex_icon_homebuilding_yuansujitan.webp",
  "Medal": "ui-tex_icon_item_gift_4_100.webp"
};
function glyph($,key){
  if(artKeys[key])return $('<img aria-hidden="true" class="journal-icon game-icon no-lightbox" width="26" height="26" referrerpolicy="no-referrer" alt="">')
    .attr('src','/game/'+artKeys[key]);
  return $(glyphs[key]||glyphs.BookOpen).addClass('journal-icon');
}
const localized=(lang,cn,tw,ja)=>lang==='ja-JP'?ja:lang==='zh-TW'?tw:cn;
const badge='inline-flex items-center gap-1 whitespace-nowrap rounded-md border border-transparent bg-muted px-2 py-0.5 text-xs font-medium tabular-nums';
function mark($,node,key){
  if(node.length&&!node.find('img,svg').length)node.prepend(glyph($,key));
}
function labelTabs($,group,name){
  group.attr(name,'').addClass('not-prose');
  const label=group.children('span').first();
  if(label.length&&label.text().trim()){
    if(!group.attr('aria-label'))group.attr('aria-label',label.text().trim());
    label.addClass('sr-only');
  }
}

function top($,body,path,lang,art,book){
  const [symbol,photo]=covers[path]||covers['/atlas'];
  const title=$('main h1').first();
  if(!title.length)return;
  const name=title.text().trim();
  const scope=body.find('.control-sheet .scope').first();
  const header=$('<header class="u425-cd journal-cover not-prose"></header>');
  const picture=$('<img alt="" class="no-lightbox" fetchpriority="high" referrerpolicy="no-referrer">');
  if(path==='/rank')art='https://webusstatic.yo-star.com/azurpromilia-jp/azurpromilia-jp-official-2026/prod/azurpromiliajpofficial2026/assets/poster-DGAu94FG.jpg';
  const detail=body.find('#entries>.atlas-focus .atlas-media img').first();
  const safe=art&&/^https:\/\/(?:webusstatic\.yo-star\.com|azurpromiliawiki\.net)\//.test(art);
  picture.attr({src:safe?art:'/game/'+photo+'.webp','data-art-fallback':'/game/'+photo+'.webp'});
  if(path==='/atlas'){
    const portrait=detail.attr('src')||(safe&&/poster-|k_/.test(art)&&book!=='team'?art:null);
    if(portrait){
      const bg=book==='hero'?'city':book==='kibo'?'field':'valley';
      picture.attr('src','/game/'+bg+'.webp');
      header.attr('data-feature',book||'guide');
      header.append($('<img class="journal-character no-lightbox" alt="" referrerpolicy="no-referrer">').attr('src',portrait));
    }
  }
  header.append(picture,$('<span class="u425-gl" aria-hidden="true"></span>'));
  const copy=$('<div data-slot="card-header"></div>');
  const label=$('<div data-slot="card-description"></div>');
  const region=scope.find('.region').first();
  const range=scope.find('.range').first();
  const topic=$('title').text().split(' - ')[0];
  const icon=atlas[book]||symbol;
  label.append(glyph($,icon));
  if(region.length)label.append(region);
  if(range.length)label.append(range);
  if(!region.length&&!range.length){
    const text=path==='/atlas'?localized(lang,'图鉴与攻略','圖鑑與攻略','図鑑・攻略'):
      path==='/news'?localized(lang,'官方资讯','官方資訊','公式ニュース'):localized(lang,'蓝源日报','藍源日報','ブルー日報');
    label.append($('<span></span>').text(text===topic?'Azur Promilia':text));
  }
  copy.append(label,$('<h1 data-slot="card-title"></h1>').text(name));
  const host=title.parent();
  title.remove();
  if(!host.text().trim()&&!host.find('a,img,input,button').length)host.remove();
  header.append(copy);
  const action=body.find('[data-report-rank]').first();
  if(action.length){
    action.attr('class','no-styling u425-go').append(glyph($,'ChevronRight'));
    header.append(action);
  }
  body.prepend(header);
  const filter=path==='/hatch'?body.find('.source [aria-current=true]').first().text().trim():'';
  for(const node of scope.children('h2').add(body.find('.map-title>h2'))){
    const caption=$(node).text().trim();
    if(caption===name||caption===filter)$(node).remove();
  }
  const links=scope.children('a');
  if(links.length){
    const list=body.find('.control-sheet .filters').first();
    if(list.length)list.append(links.addClass('text-link'));
  }
  if(scope.length&&!scope.text().trim()&&!scope.find('button,input,a').length)scope.remove();
}

function filters($,body,path,lang){
  const sheet=body.children('.control-sheet').first();
  const language=body.children('.segment').first();
  if(language.length)labelTabs($,language,'data-languages');
  if(sheet.length){
    const filters=sheet.children('.filters');
    const realms=filters.children('.realms');
    const header=$('<div class="daily-locale not-prose"></div>');
    if(realms.length)header.append(realms);
    if(language.length)header.append(language);
    if(header.children().length)sheet.prepend(header);
    const contents=sheet.children('.contents-mobile');
    if(contents.length){
      mark($,contents.children('summary'),'ClipboardList');
      sheet.append(contents);
    }
    const dates=filters.children('form.cal'),period=filters.children('.period');
    if(dates.length&&period.length){
      const range=$('<div class="journal-period not-prose"></div>');
      dates.before(range);
      range.append(period,dates);
    }
    const source=filters.children('.source');
    source.each((_,node)=>{
      const set=$(node);
      const more=set.children('details');
      if(more.length)set.after(more);
    });
    const notes=filters.children('p.muted');
    if(notes.length)sheet.append(notes.addClass('data-note'));
  }else if(path==='/rank'){
    const serve=body.find('#view').first();
    labelTabs($,serve,'data-realms');labelTabs($,serve.next('nav'),'data-languages');
    serve.parent().addClass('daily-locale');
    const intro=body.children('p').first(),actions=intro.children('a');
    if(actions.length){
      const tray=$('<div class="journal-actions not-prose"></div>');
      actions.each((_,x)=>{
        const a=$(x).attr('class','du-btn du-btn-sm no-styling');
        mark($,a,a.attr('href')==='#mine'?'Medal':'Images');tray.append(a);
      });
      intro.addClass('data-note').after(tray);
    }
    body.find('nav:has(>a.du-tab)').attr('data-strip','');
    body.find('nav:has(>a.du-tab)>a').each((_,e)=>{
      const link=$(e),group=new URL(link.attr('href'), 'https://local.invalid').searchParams.get('group');
      mark($,link,({A:'Sparkles',B:'PawPrint',C:'Egg',D:'Layers',E:'UserRound'})[group]||'LayoutGrid');
    });
  }
}

function collection($,body){
  const ico=(link)=>{
    let url;
    try{url=new URL(link.attr('href'),'https://local.invalid');}catch{return;}
    return atlas[url.searchParams.get('book')]||'';
  };
  body.find('.atlas-locale').each((_,node)=>{
    const group=$(node).addClass('daily-locale');
    labelTabs($,group.children('div').eq(0),'data-realms');
    labelTabs($,group.children('div').eq(1),'data-languages');
  });
  body.find('.atlas-nav .shelf a').each((_,node)=>{
    const a=$(node),icon=ico(a);
    if(icon)mark($,a,icon);
  });
  body.find('.atlas-return,.map-title>div,.map-caption,.map-floors,.map-keys,.map-find,.level-links,.atlas-route,.tool-form>div:last-child,.kit-tray').addClass('not-prose flex flex-wrap items-center gap-2');
  body.find('.map-title>div').each((_,item)=>{
    const group=$(item);
    const link=group.children('a').filter((_,a)=>$(a).text().includes('→'));
    if(link.length)group.after(link.addClass('text-link'));
  });
  body.find('.atlas-return a,.map-caption a,.map-keys a,.map-title>div a,.map-floors a,.level-links a').each((_,e)=>{
    const a=$(e);
    a.addClass('du-btn du-btn-sm no-styling');
    a.children('small,span,b').addClass(badge);
  });
  body.find('.atlas-focus').addClass('not-prose').each((_,n)=>{
    const section=$(n),art=section.children('figure.atlas-media');
    if(art.length&&section.children('div').length){
      section.attr('data-slot','card').addClass('flex flex-col gap-4 rounded-xl border border-border bg-card p-4');
      art.addClass('rounded-lg').find('img').attr('loading','eager');
      section.children('div').addClass('min-w-0 space-y-2');
      section.find('h2').addClass('font-semibold text-2xl');
    }
  });
  body.find('.atlas-card').each((_,node)=>{
    const a=$(node);
    if(a.children('.u228-in').length)return;
    const inner=$('<div class="u228-in"></div>').append(a.contents());
    a.removeClass('du-card du-card-side p-3 hover:bg-base-200 flex items-center gap-3').addClass('u228-c').append(inner);
  });
  body.find('.atlas-meta .source-credit').removeClass('block');
  body.find('.tool-form fieldset>div,.fit-fields fieldset>div').each((_,el)=>{
    const group=$(el);
    if(group.children('label').length>=2&&group.children().length===group.children('label').length){
      const count=group.children('label').length;
      group.addClass('tool-fields').attr('data-columns',count%2===0?'2':'3');
      group.children('label').attr('data-slot','field').addClass('flex flex-col items-start gap-2 min-w-0 text-sm font-medium');
    }
  });
  body.find('.atlas-search,.map-find').each((_,e)=>mark($,$(e).children('button').first(),'Search'));
  body.find('#atlas-finder').each((_,e)=>mark($,$(e).children('summary'),'Search'));
}

function numbers($,body) {
  body.find('.overview,.draw-metrics').each((_,el)=>{
    const group=$(el),cards=group.children('.stat-card');
    if(!cards.length)return;
    group.addClass('u426-cd').attr('data-size',cards.length);
    cards.each((_,node)=>{
      const card=$(node),inner=card.children().first();
      const value=inner.find('[data-metric]').first();
      if(!value.length)return;
      const image=inner.find('img').first(),label=value.next(),note=label.next();
      const figure=$('<span class="u426-n" data-metric></span>').text(value.text());
      const key=$('<span class="text-balance" data-slot="stat-label"></span>').text(label.text());
      const meta=$('<small></small>').text(note.text());
      if(image.length)image.attr({'alt':'',loading:'eager',class:'no-lightbox'});
      card.attr('class','stat-card u426-c no-styling').empty().append(image,key,figure,meta);
    });
  });
}
function icons($,body){
  body.find('section[id]>h2,.panel-title h2,.study-heading h2,.atlas-heading h2,h2[id]').each((_,n)=>{
    const h=$(n);
    const key=h.attr('id')||h.closest('section[id]').attr('id');
    const kind=topics[key]||(h.closest('section').find('[data-slot=table]').length?'Table2':h.closest('section').find('canvas').length?'ChartLine':'BookMarked');
    mark($,h,kind);
  });
  body.find('.empty').each((_,node)=>{
    const e=$(node);
    if(!e.children('div').length||e.find('img,table,form').length)return;
    e.addClass('u092-none not-prose');
    const group=e.children('div').first();
    group.prepend(glyph($,'Inbox'));
    group.children('strong,b').addClass('u092-nt block');
    group.children('p').addClass('u092-ns');
  });
  body.find('.precise,.filters .details').each((_,e)=>mark($,$(e).children('summary'),'SlidersHorizontal'));
  body.find('form.cal button').each((_,e)=>mark($,$(e),'CalendarDays'));
  body.find('details#observation-schedule,details.daily').each((_,e)=>mark($,$(e).children('summary'),'Table2'));
}
export function present($,body,path,art,book){
  const lang=body.attr('lang')||'zh-CN';
  content($,body,path,lang);
  top($,body,path,lang,art,book);
  filters($,body,path,lang);
  if(path==='/atlas')collection($,body);
  numbers($,body);
  program($,body);
  condense($,body,path,lang,book);
  portraits($,body,book);
  displayCase($,body,book);
  icons($,body);
}
export function front($,body){
  const scope=body.find('.home-category-bar').first();
  const bar=scope.find('#category-bar-items').first();
  if(bar.length){
    const servers=$('<div class="segment realms"></div>');
    const periods=$('<div class="segment period"></div>');
    let to=servers;
    for(const item of bar.children()){
      const source=$(item);
      if(source.is('.split')){to=periods;continue;}
      const a=source.children('a').first();
      if(!a.length)continue;
      if(source.hasClass('select'))a.attr('aria-current','true');
      to.append(a.clone().attr('class','no-styling'));
    }
    if(servers.children().length&&periods.children().length){
      const locale=$('<div class="daily-locale"></div>').append(servers);
      const lang=scope.children('.segment').first();
      if(lang.length){labelTabs($,lang,'data-languages');locale.append(lang);}
      const old=bar.parent();
      old.before(locale);
      bar.replaceWith(periods);
      old.addClass('front-actions');
    }
  }
  mark($,scope.find('.category-bar-more').first(),'Newspaper');
  icons($,scope);
}


// Lucian #050 article art + Mizuki album overlay. Only promote portraits
// which can be traced to the catalog entry. The small original is a fallback.
function portraits($,body,book){
  if(!['hero','anima','kibo','gear','egg'].includes(book))return;
  body.find('.atlas-list').each((_,l)=>{
    const list=$(l);
    list.children('.atlas-card').each((_,n)=>{
      const card=$(n);
      const content=card.children('.u228-in');
      const img=content.children('img').first().length?content.children('img').first():content.find('img').first();
      const entry=new URL(card.attr('href')||'/', 'https://local.invalid').searchParams.get('entry');
      if(!img.length||!entry||!/^\d+$/.test(entry))return;
      if(['hero','anima'].includes(book)&&!entry.startsWith('199')){
        const original=img.attr('src');
        if(original)img.attr({'data-art-fallback':original,src:'/game/portraits/'+entry+'.webp'});
      }
      if(book!=='hero'&&book!=='anima')return;
      card.attr('data-portrait',book).removeClass('u228-c');
      content.removeClass('u228-in').addClass('u050-img');
      img.addClass('no-lightbox main-portrait');
      const bg=img.clone().attr({'aria-hidden':'true',alt:'',class:'portrait-tone no-lightbox'});
      content.prepend(bg);
      list.attr('data-pictures',book);
    });
  });
}

function program($,body){
  const art={
    A:['Sparkles','/game/portraits/104001.webp'],B:['PawPrint','/game/portraits/500020.webp'],
    C:['Egg','/game/portraits/500573.webp'],D:['Layers','/game/portraits/10014.webp'],
    E:['UserRound','/game/portraits/101010.webp']
  };
  body.find('[data-program]>details').each((_,el)=>{
    const block=$(el);
    const key=block.find('a[data-comparison]').first().attr('data-comparison')?.[0];
    if(!art[key])return;
    const [icon,src]=art[key];
    block.attr('data-family',key);
    const label=block.children('summary');
    label.wrapInner('<span data-family-name></span>');
    label.prepend(glyph($,icon),$('<img class="family-picture no-lightbox" width="58" height="58" alt="" loading="lazy">').attr('src',src));
  });
}

function fold($,title,key){
  return $('<details class="u424-it journal-fold not-prose"></details>')
    .append($('<summary class="u424-q"></summary>').append(glyph($,key),$('<span></span>').text(title),
      $('<i class="u424-pm" aria-hidden="true"></i>')),$('<div class="u424-body"></div>'));
}

function condense($,body,path,lang,book){
  const t=(...labels)=>localized(lang,...labels);
  if(path==='/atlas'){
    const here=body.find('#entries').first(),stage=here.children('.atlas-focus').first();
    if(stage.length)here.children('.atlas-return').first().after(stage);
    const nav=body.find('.atlas-nav').first();
    const visible=nav.find('.shelf a[aria-current]:not([aria-current=false])').first().text().trim();
    const direct=stage.length||here.is(':has(.tool-nav,.map-deck,.map-title)');
    if(nav.length&&direct){
      const until=body.find('#view').first().children().not('#entries,#sources,script,datalist');
      const panel=fold($,t('切换图鉴','切換圖鑑','図鑑を切替')+(visible?' · '+visible:''),'Library');
      nav.before(panel);
      panel.children('div').append(until);
      panel.attr('data-index-fold','');
    }
    body.find('.atlas-search').each((_,el)=>{
      const input=$(el).children('#atlas-phrase');
      if(input.length&&input.val())$(el).parents('details').attr('open','');
    });
    const stats=body.find('.map-title>div').first();
    if(stats.length){
      const map=stats.parent().parent(),credit=map.children('.atlas-meta').first();
      stats.parent().append(credit);
      const filters=map.children('form.map-find');
      const settings=fold($,t('筛选位置','篩選位置','場所を絞り込む'),'ListFilter');
      if(filters.length){
        const chosen=filters.find('input:not([type=hidden])').filter((_,e)=>e.attribs.value).length||
          filters.find('select option[selected]').filter((_,e)=>e.attribs.value&&!['0','all'].includes(e.attribs.value)).length;
        filters.before(settings);
        settings.children('div').append(filters);
        if(chosen)settings.attr('open','');
      }
    }
    body.find('.tool-nav').each((_,el)=>{
      const nav=$(el);
      for(const tray of nav.find('.kit-tray')){
        const row=$(tray),first=row.children().first();
        if(first.is('h2,h3,h4,b,strong')&&nav.find('[data-group]').toArray().some(b=>$(b).text()===first.text()))first.addClass('sr-only');
      }
    });
  }
  const sheet=body.children('.control-sheet');
  if(sheet.length){
    const controls=sheet.children('.filters'),more=controls.children('.precise'),contents=sheet.children('.contents-mobile');
    const jumps=controls.children('.text-link');
    if(more.length||contents.length||jumps.length){
      const actions=$('<div class="quick-choices not-prose"></div>');
      for(const link of jumps)mark($,$(link),'Search');
      controls.append(actions.append(jumps,more,contents));
    }
    const dates=controls.find('form.cal').first();
    if(dates.length){
      const input=dates.find('input[type=date]').first();
      const date=fold($,input.val()||t('按日期','按日期','日付指定'),'CalendarDays');
      date.attr('data-day-pick','');
      dates.before(date);
      date.children('div').append(dates);
    }
    const primary=body.find('.overview,.draw-metrics').first();
    if(primary.length&&primary.closest('.control-sheet').length===0&&
        primary.parent().is('.field-digest,.digest,.report-data,.panel')&&primary.siblings('h2').length===0)
      sheet.before(primary);
    const notes=sheet.children('.data-note');
    if(primary.length&&notes.length)primary.after(notes);
  }
}

// Lucian #050 — Spotlight-tilt news card. Keep the original slots and
// read/unread action. Card metadata comes entirely from this day's report.

// Genshin Build Card by Gumakulka (MIT) · src/js/ui/showcase.js at 849a65ef54.
// Its sc-left / sc-mid slots use public catalog facts only. Personal levels,
// equipment and private modifiers belong exclusively to the player's build.
function displayCase($,body,book){
  if(!['hero','kibo','gear','anima','egg'].includes(book))return;
  const entries=body.find('#entries').first(),focus=entries.children('.atlas-focus').first();
  const photo=focus.find('.atlas-media img').first(),description=focus.children('div').first();
  const heading=description.children('h2').first();
  if(!heading.length||!photo.attr('src'))return;
  const title=heading.text().trim(),meta=description.children('.atlas-meta').first();
  const bg=book==='hero'?'city':book==='kibo'?'field':book==='egg'?'valley':'harbor';
  const el=(tag,cls,text)=>{
    const node=$('<'+tag+'></'+tag+'>').addClass(cls);
    return text==null?node:node.text(text);
  };
  const card=el('section','atlas-focus sc sc-atlas not-prose').attr({'data-showcase':book,'aria-label':title});
  const back=el('div','sc-bg').append($('<img class="sc-bg-img no-lightbox" alt="">').attr('src','/game/'+bg+'.webp'));
  const left=el('div','sc-left'),art=el('div','sc-splash'),head=el('div','sc-head');
  const src=photo.attr('src');
  const entry=[title,meta.text()].join(' ').match(/#(\d{4,10})(?!\d)/)?.[1];
  if(entry&&['hero','anima','gear'].includes(book)&&!entry.startsWith('199')){
    photo.attr({'data-art-fallback':src,src:'/game/portraits/'+entry+'.webp'});
  }
  art.append(photo.attr('class','sc-splash-img no-lightbox').removeAttr('width height'));
  const [name,reference]=title.split(/\s+·\s+(?=#\d)/);
  head.append(heading.attr('class','sc-name').text(name),el('div','sc-title',reference||meta.text().trim()));
  const bottom=el('div','sc-bottom');
  const middle=el('div','sc-mid'),stats=el('div','sc-stats');
  const add=(name,value)=>{
    if(!name||!value)return;
    stats.append(el('div','sc-stat').append(el('span','sc-stat-name',name),el('span','sc-stat-value',value)));
  };
  const statsFrom=node=>node.children('div').each((_,n)=>{
    const key=$(n).children('dt').text().trim(),value=$(n).children('dd').text().trim();
    if(key&&value&&key.length<18&&value.length<=32)add(key,value);
  });
  if(reference&&meta.length){
    const chips=el('div','sc-chips');
    for(const [idx,v] of meta.text().trim().split(/\s+·\s+/).entries()){
      if(v)chips.append(el('span','sc-chip'+(idx?'':' gold'),v));
    }
    middle.append(chips);
  }
  if(book==='hero'){
    statsFrom(entries.find('.atlas-skill dl.atlas-facts:not(.source-facts)').first());
    const icons=el('div','sc-consts');
    entries.children('details.atlas-skill').filter((_,n)=>$(n).children('summary').find('img[src*="skillicon"]').length>0)
      .slice(0,6).each((i,n)=>{
        const parent=$(n),s=parent.children('summary'),pic=s.find('img').first().clone();
        const id=parent.attr('id')||'catalog-skill-'+(i+1);
        parent.attr('id',id);
        const name=s.text().trim().split(' · #')[0];
        const btn=el('a','sc-const on no-styling').attr({'data-show-skill':'',title:name,'aria-label':name,href:'#'+id});
        icons.append(btn.append(pic.attr({'class':'no-lightbox',alt:'','data-skill-index':String(i+1)})));
      });
    if(icons.children().length)bottom.append(icons);
  }else if(book==='kibo'){
    statsFrom(entries.children('.atlas-facts').first());
  }else if(book==='egg'){
    statsFrom(entries.find('.egg-facts').first());
    statsFrom(entries.find('.hatch-range').first());
  }else if(book==='gear'){
    // One line per actual quality. Do not apply a selected grade to all items.
    const group=entries.find('.temper').first();
    const range=entries.find('.gear-growth h3,.gear-growth h4').first().text().trim();
    if(range)middle.append(el('div','sc-weapon-name',range));
    group.children('input').each((_,input)=>{
      const selector=$(input),tab=selector.attr('aria-controls');
      if(!/^steps-\d+$/.test(tab))return;
      const item=group.find('#'+tab+' dl').first();
      const name=selector.next('label').text().trim(),value=item.children('div').first();
      if(value.length)add(name,[value.children('dt').text(),value.children('dd').text()].join(' '));
    });
  }
  if(stats.children().length)middle.append(stats);
  if(meta.length)meta.remove();
  for(const el of description.children('p').toArray().slice(0,2)){
    if(!$(el).find('input,button,a').length&&$(el).text().length<=120)middle.append($(el).attr('class','sc-player'));
  }
  if(!middle.children().length){
    // If a source carries only a name and image, keep the real catalog actions.
    const actions=entries.children('.atlas-links').first();
    if(actions.length&&actions.find('a').length){
      middle.append(actions.addClass('sc-chips'));
      actions.children('a').attr('class','sc-chip no-styling');
    }
  }
  left.append(art,head,bottom);card.append(back,left,middle);
  body.find('.journal-character').remove();
  focus.before(card);
  for(const rest of [...description.children().toArray(),...focus.children(':not(figure,div)').toArray()])focus.before(rest);
  focus.remove();
}

export function newsCard($,{url,title,art,date,categories,facts,lang}) {
  const [category,region,...rest]=categories;
  const shell=$('<article class="ux u050 journal-article"><div class="u050-card"><span class="u050-glare" aria-hidden="true"></span><div class="u050-img"><b></b></div><div class="u050-body"><div class="u050-src"><span class="u050-dot" role="img"></span></div><h3 class="u050-h"></h3><p class="u050-p"></p></div><div class="u050-foot"><span></span><button class="u050-btn" type="button" aria-pressed="false" hidden><svg viewBox="0 0 16 16" aria-hidden="true"><circle cx="8" cy="8" r="2.4" fill="currentColor" stroke="none"/><path d="M3.5 8.3l3 3 6-6.3"/></svg><span></span></button></div></div></article>');
  const anchor=()=>$('<a class="no-styling"></a>').attr({href:url,'aria-label':title});
  const cover=shell.find('.u050-img');
  if(art)cover.prepend(anchor().append($('<img class="no-lightbox" referrerpolicy="no-referrer" loading="lazy" alt="">').attr('src',art)));
  else cover.remove();
  cover.children('b').text(category||region||'');
  const path=new URL(url,'https://local.invalid').pathname;
  shell.find('.u050-src').prepend(glyph($,covers[path]?.[0]||'BookOpen'),$('<span></span>').text([region,...rest].filter(Boolean).join(' · ')||category));
  shell.find('.u050-h').append(anchor().text(title));
  shell.find('.u050-p').text(facts.join(' · '));
  shell.find('.u050-foot>span').text(date);
  shell.attr('lang',lang);
  return shell;
}
