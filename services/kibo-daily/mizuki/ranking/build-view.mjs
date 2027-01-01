import {fitting,gameLink} from './fitting.mjs';
import {aptitudes} from './pet-view.mjs';
const guideLink='ux u373-a u373-1';
import {node,action,section} from './private-tools.mjs';
import {statLabel,displayStat,changeText,t,regionText,number,encounterName,encounterLink,formName,jobName} from './catalog.mjs';

const positions=['武器|武器|武器','上装|上裝|上着','下装|下裝|ボトム','头饰|頭飾|頭飾り','腕饰|腕飾|腕飾り'];
const fields={soul:'灵子|靈子|霊子',pet:'奇波搭档|奇波搭檔|パートナー',level:'等级|等級|レベル',
  rank:'突破',star:'星级|星級|星',grade:'阶段|階段|段階',skills:'角色技能|角色技能|スキル'};
const title=(tr,s)=>tr(s.startsWith('gear')?positions[Number(s.slice(4))]:fields[s]);
const name=(data,id)=>data.labels?.[id]||'#'+id;
const missing='未读|未讀|未取得';
const vacant='未装备|未裝備|未装備';
export const portrait=id=>'/game/portraits/'+Number(id)+'.webp';

function picture(id,style) {
  const img=node('img','no-lightbox '+style);
  img.alt='';img.src=portrait(id);img.decoding='async';
  // Keep the name available even if a newly released icon is pending.
  img.onerror=()=>{img.parentElement.hidden=true;img.remove();};
  return img;
}
function namedLink(data,book,id,label) {
  const link=node('a',guideLink+' no-styling w-fit max-w-full text-foreground font-medium break-words');
  link.append(label||name(data,id));
  link.href='/atlas?'+new URLSearchParams({region:data.region,lang:data.lang,edition:data.lang,book,entry:id,...(book==='gear'?{list:'table'}:{})})+'#entries';
  return link;
}

const valueOf=(data,key,current)=>{
  const tr=s=>t(data.lang,s);
  if(current===null)return tr(missing);
  if(key==='pet')return current?name(data,current):tr(vacant);
  if(key==='skills')return current.length?current.map(([id,lv])=>name(data,id)+' Lv.'+lv).join(' · '):tr(missing);
  if(Array.isArray(current)){
    if(!current.length)return tr(vacant);
    const value=document.createDocumentFragment();
    value.append(name(data,current[0])+'  Lv.'+current[1]+'  '+current[2]+'★');
    if(current.length===4)value.append(' ',node('span','whitespace-nowrap','· '+tr('品质 |品質 |品質 ')+current[3]));
    return value;
  }
  return String(current);
};
const datum=(p,key)=>key.startsWith('gear')?p.gear[Number(key.slice(4))]:p[key];

// Genshin Build Card (MIT, Gumakulka @849a65ef54).
// src/js/ui/showcase.js: splash / level, weapon, attributes and artifact
// slots. Resolve art only from the local atlas cache, never from a player URL.
function modelLink(data,book,id,shared){
  if(shared||!id)return document.createTextNode(name(data,id));
  return namedLink(data,book,id);
}
function equipment(data,p,shared) {
  const tr=s=>t(data.lang,s),list=node('section','sc-arts');
  list.setAttribute('aria-label',tr('当前装备|目前裝備|装備中'));
  for(const key of ['soul','gear1','gear2','gear3','gear4']){
    const obj=datum(p,key),id=obj?.[0];
    const part=node('div','sc-art');
    const left=node('div','sc-art-left'),icon=node('div','sc-art-icon');
    const body=node('div','sc-subs');
    if(id){
      const art=picture(id,'sc-art-img');
      // A missing thumbnail must not hide a real level.
      art.onerror=()=>art.remove();
      icon.append(art,node('span','sc-art-level','Lv.'+obj[1]));
    }
    left.append(icon);
    const label=node('div','sc-main-label',title(tr,key));
    const value=node('div','sc-main-value');
    value.append(id?modelLink(data,key==='soul'?'anima':'gear',id,shared):valueOf(data,key,obj));
    body.append(label,value);
    if(id){
      const chips=node('div','sc-chips');
      chips.append(node('span','sc-chip gold',obj[2]+'★'),node('span','sc-chip','Lv.'+obj[1]));
      if(obj.length===4)chips.append(node('span','sc-chip',tr('品质 |品質 |品質 ')+obj[3]));
      body.append(chips);
    }
    part.append(left,body);
    list.append(part);
  }
  return list;
}

function attributes(data,p) {
  const tr=s=>t(data.lang,s);
  if(!p.stable||!p.stats.length)return node('p','sc-player',tr(
    '常驻属性未核实，暂不比较属性。|常駐屬性未核實，暫不比較屬性。|常時ステータス未確認のため比較できません。'));
  const stats=node('dl','sc-stats');
  for(const [id,raw] of p.stats){
    const stat=node('div','sc-stat');
    stat.append(node('dt','sc-stat-name',statLabel(data.lang,id)),
      node('dd','sc-stat-value tabular-nums',displayStat(data.lang,id,raw)));
    stats.append(stat);
  }
  return stats;
}

function showcase(data,p,shared) {
  const tr=s=>t(data.lang,s),component=node('div','sc sc-build not-prose');
  const background=node('div','sc-bg');
  const sky=node('img','sc-bg-img no-lightbox');
  sky.src='/game/city.webp';sky.alt='';
  background.append(sky);
  const left=node('div','sc-left'),splash=node('div','sc-splash');
  splash.append(picture(p.hero,'sc-splash-img'));
  const top=node('div','sc-head'),nameplate=node('h3','sc-name');
  nameplate.append(modelLink(data,'hero',p.hero,shared));
  top.append(nameplate,node('div','sc-level','Lv.'+p.level));
  const limits=node('div','sc-chips');
  for(const k of ['star','rank','grade']){
    limits.append(node('span','sc-chip'+(k==='star'?' gold':''),title(tr,k)+' '+(p[k]??tr(missing))));
  }
  const bottom=node('div','sc-bottom');
  bottom.append(limits);
  left.append(splash,top,bottom);
  const mid=node('div','sc-mid');
  const weapon=node('div','sc-weapon'),gear=datum(p,'gear0'),id=gear?.[0];
  if(id){
    const img=picture(id,'sc-weapon-icon');img.onerror=()=>img.remove();
    weapon.append(img);
  }
  const description=node('div','min-w-0'),value=node('div','sc-weapon-name');
  value.append(id?modelLink(data,'gear',id,shared):valueOf(data,'gear0',gear));
  description.append(node('div','sc-title',title(tr,'gear0')),value);
  if(id){
    const chips=node('div','sc-chips');
    chips.append(node('span','sc-chip gold',gear[2]+'★'),node('span','sc-chip','Lv.'+gear[1]));
    if(gear.length===4)chips.append(node('span','sc-chip',tr('品质 |品質 |品質 ')+gear[3]));
    description.append(chips);
  }
  weapon.append(description);
  mid.append(weapon,attributes(data,p));
  if(!shared&&linked(p)){
    const pair=node('div','sc-weapon'),img=picture(p.pet,'sc-weapon-icon');
    img.onerror=()=>img.remove();
    pair.append(img,namedLink(data,'kibo',p.pet));
    mid.append(pair);
  }
  component.append(background,left,mid,equipment(data,p,shared));
  return component;
}

function recommendations(data,p,guide) {
  const tr=s=>t(data.lang,s);
  const details=node('details','du-collapse du-collapse-arrow bg-brand-soft');
  details.dataset.buildAdvice='';
  const content=node('div','du-collapse-content space-y-3');
  details.append(node('summary','du-collapse-title font-semibold',
    tr('装备、灵子与搭档建议|裝備、靈子與搭檔建議|装備・霊子・パートナーの候補')),content);
  const guidance=(heading,body)=>{
    const div=node('div','space-y-1');
    div.append(node('h4','font-bold',heading),body);
    content.append(div);
  };
  const match=(label,source,ids)=>{
    if(!ids?.length)return;
    const choices=node('div','flex flex-wrap gap-2');
    for(const id of ids){
      const link=source?namedLink(data,source,id):node('span','font-medium',name(data,id));
      link.classList.add('inline-flex','items-center','gap-1','min-h-11');
      const icon=node('span','du-avatar shrink-0');
      icon.append(picture(id,'size-10 object-contain'));link.prepend(icon);
      choices.append(link);
    }
    guidance(tr(label),choices);
  };
  if(guide.active){
    const [level,plan]=guide.active;
    const rows=node('ul','du-list');
    for(const [index,id] of plan.entries()){
      const current=p.gear[index];
      const line=node('li','du-list-row items-center p-1');
      line.append(node('span','font-semibold',tr(positions[index])),
        node('div','du-list-col-grow col-span-2',current?.[0]===id?name(data,id)+' · '+tr('已装备|已裝備|装備中'):
          (current===null?tr(missing):current.length?name(data,current[0]):tr(vacant))+' → '+name(data,id)));
      rows.append(line);
    }
    guidance('Lv.'+level+' · '+tr('阶段推荐|階段推薦|育成段階の候補'),rows);
  }
  if(guide.upcoming)match('Lv.'+guide.upcoming[0],'gear',guide.upcoming[1]);
  if(guide.preferred)content.append(node('p','text-sm',tr({
    primary:'当前灵子在首选名单中。|目前靈子在首選清單中。|装備中の霊子は第一候補です。',
    alternate:'当前灵子在备选名单中。|目前靈子在備選清單中。|装備中の霊子は代替候補です。',
    other:'当前灵子不在这份推荐里。还需结合队伍与触发条件判断。|目前靈子不在這份推薦中。請結合隊伍與觸發條件判斷。|装備中の霊子は一覧外です。編成と発動条件も確認してください。'
  }[guide.preferred])));
  match('首选灵子|首選靈子|霊子の第一候補','anima',guide.primary);
  match('备选灵子|備選靈子|代替の霊子','anima',guide.alternate);
  match('配队中使用的武器|配隊中使用的武器|編成例の武器','gear',guide.weapons);
  match('配队中使用的奇波|配隊中使用的奇波|編成例のキボ','kibo',guide.partners);
  content.append(node('p','text-sm break-all',tr('依据角色图鉴、阶段装备表和站内配队，版本 |依據角色圖鑑、階段裝備表和站內配隊，版本 |図鑑・装備表・編成例の版 ')+guide.reference));
  return details;
}

const linked=p=>p?.pet&&p.companion?.species===p.pet&&p.companion.patch===p.patch?p.companion:null;
const fittingSource=p=>p&&!linked(p)?{...p,pet:null}:p;

// panel-global-rank.html (MIT, YSER14). Preserve the distribution panel's
// header, metrics and chart slots. Only recorded values enter these slots.
function recordPanel(parent,title,pictureId=0){
  const area=node('section','ark-panel-rank not-prose');
  const head=node('header');
  head.append(node('h3','ark-title',title));
  if(pictureId){
    const img=picture(pictureId,'sc-weapon-icon');
    img.onerror=()=>img.remove();
    head.append(img);
  }
  area.append(head);
  parent.append(area);
  return area;
}
function partnerDetails(frame,data,pet,shared) {
  const {lang}=data,tr=s=>t(lang,s);
  const heading=[tr(fields.pet),name(data,pet.species),formName(lang,pet.form),'Lv.'+pet.level].join(' · ');
  const content=shared?recordPanel(frame,heading,pet.species):section(frame,heading).body;
  content.dataset.buildCompanion='';
  if(!shared){
    content.append(node('p','text-sm',pet.day+' · v'+pet.patch+' · '+tr(
      '随角色保存，仅本人可见。|隨角色儲存，僅本人可見。|キャラと一緒に保存した本人専用の記録です。')));
  }
  aptitudes(content,lang,pet);
  if(shared){
    const list=content.querySelector('[data-aptitudes]');
    list.className='ark-panel-charts';
    for(const li of list.children)li.className='ark-panel-chart';
  }
  const work=pet.work.map(([job,grade])=>jobName(lang,job)+' '+number(lang,grade));
  content.append(node('p','text-sm',tr('工种资质|工種資質|作業適性')+' · '+(work.join('、')||tr(missing))));
  const rainbow=pet.factor>0?name(data,pet.factor):tr(pet.factor===0?'无|無|なし':missing);
  content.append(node('p','text-sm',tr('彩色词条|彩色詞條|虹特性')+' · '+rainbow));
  const link=(book,id,label)=>{
    const a=gameLink(data,book,id,label);
    a.target='_blank';a.rel='noopener noreferrer';return a;
  };
  for(const [title,book,ids] of [['因子|因子|因子','factor',pet.genes],['家园天赋|家園天賦|ホーム特性','talent',pet.traits]]){
    const names=ids.map(id=>name(data,id));
    const labels=names.map((text,i)=>names.indexOf(text)===names.lastIndexOf(text)?text:text+' #'+ids[i]);
    if(!ids.length||shared){
      const values=labels.join('、')||tr('无记录|無紀錄|記録なし');
      content.append(node('p','text-sm break-words',tr(title)+' · '+values));
    }else{
      const links=node('div','flex flex-wrap gap-2');
      ids.forEach((id,i)=>links.append(link(book,id,labels[i])));
      content.append(node('h4','font-semibold',tr(title)),links);
    }
  }
  if(!shared){
    const actions=node('div','flex flex-wrap gap-2');
    const find=action(tr('查看我的同种记录|查看我的同種紀錄|自分の同種記録を見る'),()=>{
      const review=frame.closest('[data-panels]')?.querySelector('[data-pet-review]');
      review?.dispatchEvent(new CustomEvent('review-species',{detail:pet.species}));
    });
    find.dataset.buildSpecies='';
    actions.append(link('kibo',pet.species,tr('奇波图鉴|奇波圖鑑|キボ図鑑')),find);
    content.append(actions);
  }
}

function loadout(data,row,shared=false,includePartner=false) {
  const tr=s=>t(data.lang,s),{snapshot:p,guide}=row;
  const panel=node('article','du-card bg-card w-full min-w-0');
  panel.dataset.buildCard=String(row.slot);
  const frame=node('div','du-card-body gap-4 p-2 min-w-0 wrap-anywhere');
  const summary=node('div','flex flex-wrap items-center justify-between gap-2');
  summary.append(node('span','font-medium grow break-words',regionText(data.lang,data.region)+' · '+tr('配装 |配裝 |装備 ')+(row.slot?'B':'A')+' · v'+p.patch),
    node('span','du-badge du-badge-soft whitespace-nowrap',row.participate?tr('已参榜|已參榜|ランキング参加中'):tr('仅自己可见|僅自己可見|非公開')));
  frame.append(summary,showcase(data,p,shared));
  if(linked(p)&&(!shared||includePartner))partnerDetails(frame,data,p.companion,shared);
  if(p.battle){
    const b=p.battle;
    const breakdown=node('ul','ark-panel-charts');
    breakdown.dataset.encounter='result';
    const item=(label,value)=>{
      const entry=node('li','ark-panel-chart');
      entry.append(node('span','',tr(label)),node('strong','tabular-nums',value));
      breakdown.append(entry);
    };
    const record=recordPanel(frame,tr(b.scope?'首领阶段 · 本人角色|首領階段 · 本人角色|ボス戦 · 自分のキャラ':
      '通关全程 · 本人角色|通關全程 · 本人角色|クリア全体 · 自分のキャラ'));
    record.append(breakdown);
    const stage=encounterName(data,'stage',b.dungeon);
    const href=encounterLink(data,b.dungeon);
    if(stage){
      if(href&&!shared){
        const guide=node('a',guideLink+' no-styling w-fit max-w-full break-words',stage+' · '+tr('关卡攻略|關卡攻略|ステージ攻略'));
        guide.href=href;guide.dataset.encounterGuide='';
        record.insertBefore(guide,breakdown);
      }else record.insertBefore(node('p','font-semibold',stage),breakdown);
    }
    item('副本编号 / 难度|副本編號 / 難度|ステージ番号 / 難易度',b.dungeon+' / '+b.difficulty);
    item('模式 / 场景|模式 / 場景|モード / エリア',b.mode+' / '+b.scene);
    if(b.enemy){
      const boss=encounterName(data,'enemy',b.enemy);
      item(boss?'首领|首領|ボス':'首领编号|首領編號|ボス番号',boss||String(b.enemy));
    }
    item('队伍人数|隊伍人數|参加人数',String(b.party));
    item('全程用时|全程用時|全体タイム',b.seconds+tr(' 秒| 秒| 秒'));
    item('造成伤害|造成傷害|与ダメージ',number(data.lang,b.damage));
    item('结算治疗量|結算治療量|リザルト回復量',number(data.lang,b.healing));
    record.append(node('p','text-sm',tr('仅本次结算，不含队友或奇波。治疗量可能含溢出，不参与排名。|僅本次結算，不含隊友或奇波。治療量可能含溢出，不參與排名。|今回の記録のみ。仲間とキボを除きます。回復量には過剰回復が含まれる場合があり、順位対象外です。')));
    if(!shared&&row.typical){
      const {n,best,median}=row.typical;
      item('本人最佳伤害|本人最佳傷害|自己最高ダメージ',number(data.lang,best));
      item('同条件结算 · 去重|同條件結算 · 去重|同条件の記録・重複除外',String(n));
      item('典型伤害 · 中位数|典型傷害 · 中位數|通常の目安・中央値',median===null?
        tr('至少需要 3 份|至少需要 3 份|3件から表示'):number(data.lang,median));
      record.append(node('p','text-sm',tr('仅本人可见。此位置最近 31 份同条件全程结算，伤害与治疗都相同只留一份。榜单只取当前选定记录。|僅本人可見。此位置最近 31 份同條件全程結算，傷害與治療都相同只留一份。榜單只取目前選定記錄。|本人のみ。同じ枠の同条件の全体記録を直近31件まで保持。ダメージと回復量が両方同じ場合は1件として扱い、順位には選択中の記録のみ使用します。')));
    }
    if(b.scope||!b.enemy)record.append(node('p','text-sm',tr('此记录缺少全程数据或固定首领，仅供复盘。|此記錄缺少全程資料或固定首領，僅供復盤。|全体記録または固定ボスを確認できないため振り返り専用です。')));
  }
  if(p.skills.length){
    const entries=node('ul','ark-panel-charts');
    for(const [id,level] of p.skills){
      const entry=node('li','ark-panel-chart');
      entry.append(node('span','break-words',name(data,id)),
        node('strong','whitespace-nowrap','Lv.'+level));
      entries.append(entry);
    }
    recordPanel(frame,tr(fields.skills)).append(entries);
  }
  if(shared)frame.append(node('div','du-divider my-1',tr('蓝源日报 · 面板实测|藍源日報 · 面板實測|藍源日報 · 実測')));
  panel.append(frame);
  return panel;
}

function comparison(data,panels,shared) {
  const tr=s=>t(data.lang,s),{status,changes=[],diff=[],incomplete}=panels.comparison;
  const note={
    character:'角色不同，切换 A、B 可分别查看。|角色不同，切換 A、B 可分別查看。|キャラクターが異なります。A、B を切り替えてください。',
    patch:'两个版本不同，请在同一版本重新保存。|兩個版本不同，請在同一版本重新儲存。|バージョンが違います。同じバージョンで再保存してください。',
    multi:'多项同时改变，无法将结果归于某件装备。|多項同時改變，無法將結果歸於某件裝備。|複数の変更があり、ひとつの装備の影響には絞れません。',
    one:'仅有一项配置变化。数值来自两次实测。|僅有一項配置變化。數值來自兩次實測。|設定が1か所異なります。数値はそれぞれの実測値です。',
    same:'本次对比的配置项相同。|本次對比的配置項相同。|比較対象の項目は同じです。',
    partial:'部分配置未读，仅比较已知项。|部分配置未讀，僅比較已知項。|一部未取得のため確認できる項目だけを比較します。'
  };
  const box=node('article','du-card bg-card min-w-0 w-full');
  box.dataset.buildCard='diff';
  const frame=node('div','du-card-body gap-3 p-3 md:p-5');
  box.append(frame);
  const [a,b]=panels.saved.map(r=>r.snapshot);
  const shown=changes.filter(key=>key!=='pet'||(!shared&&linked(a)&&linked(b)));
  const summary=shown.length===changes.length?status:shown.length>1?'multi':incomplete?'partial':shown.length?'one':'same';
  frame.append(node('h3','du-card-title',name(data,a.hero)+' · A → B'),node('p','text-sm',tr(note[summary])));
  if(status==='character'||status==='patch')return box;
  const {encounter}=panels.comparison;
  if(encounter){
    const [first,second,delta]=encounter;
    frame.append(node('h4','font-semibold',tr('同条件通关伤害|同條件通關傷害|同条件のクリアダメージ')),
      node('p','tabular-nums',number(data.lang,first)+' → '+number(data.lang,second)+' ('+(delta>0?'+':'')+number(data.lang,delta)+')'),
      node('p','text-sm',tr('单次差值会受队伍和操作影响，不能据此推算装备收益。|單次差值會受隊伍和操作影響，不能據此推算裝備收益。|編成や操作で結果が変わるため、装備だけの効果は判定できません。')));
  }else if(encounter===null){
    frame.append(node('p','text-sm',tr('两次实战的条件不同或记录不全，伤害请分别查看。|兩次實戰的條件不同或記錄不全，傷害請分別查看。|条件が異なるか記録が不足しています。各ダメージを個別に確認してください。')));
  }
  const items=node('ul','du-list');
  for(const key of shown){
    const item=node('li','du-list-row min-w-0 items-center px-0');
    const values=node('div','du-list-col-grow col-span-2 break-words');
    values.append(valueOf(data,key,datum(a,key)),' → ',valueOf(data,key,datum(b,key)));
    item.append(node('div','font-semibold',title(tr,key)),values);
    items.append(item);
  }
  if(shown.length)frame.append(items);
  if(incomplete&&summary==='multi')frame.append(node('p','text-sm',tr(note.partial)));
  if(diff.length){
    frame.append(node('h4','font-semibold',tr('常驻属性变化|常駐屬性變化|常時ステータスの差分')));
    const stats=node('ul','du-list');
    for(const [id,from,to,delta] of diff){
      const entry=node('li','du-list-row px-0 py-3 items-center');
      const current=node('div','du-list-col-grow col-span-2 min-w-0');
      current.append(node('div','font-medium',statLabel(data.lang,id)),
        node('div','text-sm tabular-nums',displayStat(data.lang,id,from)+' → '+displayStat(data.lang,id,to)));
      entry.append(current,node('div','font-semibold tabular-nums text-end max-w-32',changeText(data.lang,id,id===6?delta:delta/10000)));
      stats.append(entry);
    }
    frame.append(stats);
  }else frame.append(node('p','text-sm',tr('未读到双方共有的常驻属性。|未讀到雙方共有的常駐屬性。|共通のステータスが取得できませんでした。')));
  frame.append(node('div','du-divider my-1',tr('蓝源日报|藍源日報|藍源日報')+' · '+regionText(data.lang,data.region)+' · v'+a.patch));
  return box;
}

export function buildView(mount,data,panels,save) {
  mount.replaceChildren();
  if(!panels?.saved?.length)return;
  const tr=s=>t(data.lang,s);
  const heading=node('h2','text-xl font-bold',tr('我的角色面板|我的角色面板|マイキャラクター'));
  const buttons=node('div','du-tabs du-tabs-box flex-wrap gap-1 my-3');
  buttons.setAttribute('role','group');buttons.setAttribute('aria-label',heading.textContent);
  const preview=node('div','min-w-0'),detail=node('div','space-y-2 mb-5');
  const options=panels.saved.map(r=>[r.slot,(r.slot?'B · ':'A · ')+name(data,r.snapshot.hero)]);
  if(panels.comparison)options.push(['diff',tr('对比 A / B|對比 A / B|A / B 比較')]);
  const select=index=>{
    for(const el of buttons.children){
      const selected=el.dataset.buildSelect===String(index);
      el.classList.toggle('du-tab-active',selected);
      el.setAttribute('aria-pressed',String(selected));
    }
    const row=panels.saved.find(r=>r.slot===index);
    let include;
    const draw=shared=>row?loadout(data,row,shared,include?.checked):comparison(data,panels,shared);
    const card=draw(false);
    preview.replaceChildren(card);
    const controls=node('div','flex items-center flex-wrap gap-2 my-3');
    const alert=node('p','text-sm');alert.setAttribute('role','status');
    if(linked(row?.snapshot)){
      const label=node('label','du-label flex w-full items-center whitespace-normal gap-2 min-h-11');
      include=node('input','du-checkbox du-checkbox-sm shrink-0');
      include.type='checkbox';include.autocomplete='off';include.dataset.buildIncludeCompanion='';
      label.append(include,node('span','min-w-0 break-words',tr(
        '本次保存包含奇波搭档明细|本次儲存包含奇波搭檔明細|今回の保存にパートナーの詳細を含める')));
      controls.append(label);
    }
    if(row||panels.comparison.diff)for(const ext of ['png','html']){
      const button=action(tr('保存面板 |儲存面板 |パネル保存 ')+ext.toUpperCase(),async()=>{
        const buttons=controls.querySelectorAll('button,input');
        for(const b of buttons)b.disabled=true;
        // Keep the export in the same theme and width. The offline copy
        // includes only this view, never its navigation or recommendations.
        const copy=draw(true);
        if(include)include.checked=false;
        preview.replaceChildren(copy);
        try{
          await save(copy,ext);
          if(copy.isConnected)alert.textContent=tr('已生成文件。|已產生檔案。|保存しました。');
        }catch{
          if(copy.isConnected)alert.textContent=tr('导出失败，请重试。|匯出失敗，請重試。|保存できませんでした。');
        }finally{
          if(copy.isConnected)preview.replaceChildren(card);
          for(const b of buttons)b.disabled=false;
        }
      });
      button.dataset.buildExport=ext;
      controls.append(button);
    }
    detail.replaceChildren(controls,alert);
    if(row?.guide){
      fitting(detail,data,fittingSource(row.snapshot),fittingSource(panels.saved.find(item=>item!==row)?.snapshot));
      detail.append(recommendations(data,row.snapshot,row.guide));
    }
  };
  for(const [index,text] of options){
    const button=action(text,()=>select(index),'du-tab h-auto min-h-11 whitespace-normal text-start text-foreground');
    button.dataset.buildSelect=String(index);buttons.append(button);
  }
  mount.append(heading,buttons,preview,detail);
  const requested=data.hero&&panels.saved.find(r=>r.snapshot.hero===data.hero);
  if(data.hero&&!requested)heading.after(node('p','text-sm',tr('尚未选择此角色的本人面板。下面是已保存的其他角色。|尚未選擇此角色的本人面板。以下是已儲存的其他角色。|このキャラの記録はありません。以下は保存済みの別のキャラです。')));
  select(requested?.slot??panels.saved.find(r=>r.participate)?.slot??panels.saved[0].slot);
}
