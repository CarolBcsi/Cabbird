import {fitting} from './fitting.mjs';
import {link000} from '../vendor/skiper/links.mjs';
import {node,action} from './private-tools.mjs';
import {statLabel,displayStat,changeText,t,regionText,number,encounterName,encounterLink} from './catalog.mjs';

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
  const link=node('a',link000+' no-styling w-fit max-w-full text-foreground font-medium break-words',label||name(data,id));
  link.href='/atlas?'+new URLSearchParams({region:data.region,lang:data.lang,edition:data.lang,book,entry:id,...(book==='gear'?{list:'table'}:{})})+'#entries';
  return link;
}

const valueOf=(data,key,current)=>{
  const tr=s=>t(data.lang,s);
  if(current===null)return tr(missing);
  if(key==='pet')return current?name(data,current):tr(vacant);
  if(key==='skills')return current.length?current.map(([id,lv])=>name(data,id)+' Lv.'+lv).join(' · '):tr(missing);
  if(Array.isArray(current))return current.length?name(data,current[0])+'  Lv.'+current[1]+'  '+current[2]+'★'+
    (current.length===4?' · '+tr('品质 |品質 |品質 ')+current[3]:''):tr(vacant);
  return String(current);
};
const datum=(p,key)=>key.startsWith('gear')?p.gear[Number(key.slice(4))]:p[key];

function equipment(data,p,shared) {
  const tr=s=>t(data.lang,s);
  const list=node('ul','du-list not-prose min-w-0');
  for(const key of ['gear0','soul','gear1','gear2','gear3','gear4','pet']){
    const obj=datum(p,key),id=Array.isArray(obj)?obj[0]:obj;
    const part=node('li','du-list-row items-center px-0 py-2');
    const avatar=node('div','du-avatar');
    const icon=node('div','w-12 rounded-box');
    if(id)icon.append(picture(id,'object-contain size-12'));
    else icon.hidden=true;
    avatar.append(icon);
    const body=node('div','du-list-col-grow col-span-2 min-w-0 break-words');
    body.append(node('div','text-sm font-medium',title(tr,key)));
    const value=valueOf(data,key,obj);
    const book=key==='soul'?'anima':key==='pet'?'kibo':'gear';
    if(!shared&&id&&book)body.append(namedLink(data,book,id,value));
    else body.append(node('div','text-base',value));
    if(id)part.append(avatar);
    part.append(body);
    list.append(part);
  }
  return list;
}
function attributes(data,p) {
  const tr=s=>t(data.lang,s);
  const list=node('dl','grid grid-cols-2 gap-1 min-w-0 w-full');
  for(const [id,raw] of p.stats){
    const stat=node('div','du-stat px-1 py-1 min-w-0');
    stat.append(node('dt','du-stat-title',statLabel(data.lang,id)),
      node('dd','du-stat-value text-xl tabular-nums',displayStat(data.lang,id,raw)));
    list.append(stat);
  }
  if(!p.stable||!p.stats.length)return node('p','du-alert du-alert-soft text-sm',tr(
    '常驻属性未核实，暂不比较属性。|常駐屬性未確認，暫不比較。|常時ステータスを確認できないため、比較の対象外です。'));
  return list;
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

function loadout(data,row,shared=false) {
  const tr=s=>t(data.lang,s),{snapshot:p,guide}=row;
  const panel=node('article','du-card bg-card w-full min-w-0');
  panel.dataset.buildCard=String(row.slot);
  const frame=node('div','du-card-body gap-4 p-3 md:p-5');
  const summary=node('div','flex flex-wrap items-center justify-between gap-2');
  summary.append(node('span','font-medium grow break-words',regionText(data.lang,data.region)+' · '+tr('配装 |配裝 |装備 ')+(row.slot?'B':'A')+' · v'+p.patch),
    node('span','du-badge du-badge-soft whitespace-nowrap',row.participate?tr('已参榜|已參榜|ランキング参加中'):tr('仅自己可见|僅自己可見|非公開')));
  const profile=node('div','grid grid-cols-1 md:grid-cols-2 items-start gap-4');
  const left=node('section','min-w-0 space-y-3');
  const cover=node('figure','m-0 bg-brand-soft rounded-box overflow-hidden');
  cover.append(picture(p.hero,'object-contain w-full h-60 lg:h-72'));
  const heading=node('h3','du-card-title flex-wrap gap-2');
  heading.append(shared?name(data,p.hero):namedLink(data,'hero',p.hero),node('span','text-base tabular-nums','Lv.'+p.level));
  const limits=node('p','text-base',['star','rank','grade'].map(k=>title(tr,k)+' '+p[k]).join(' · '));
  left.append(cover,heading,limits,attributes(data,p));
  const right=node('section','min-w-0 space-y-2');
  right.append(node('h3','du-card-title',tr('当前装备|目前裝備|装備中')),equipment(data,p,shared));
  profile.append(left,right);
  frame.append(summary,profile);
  if(p.battle){
    const b=p.battle;
    const breakdown=node('ul','du-list');
    breakdown.dataset.encounter='result';
    const item=(label,value)=>{
      const entry=node('li','du-list-row items-center px-0 py-2');
      entry.append(node('div','du-list-col-grow col-span-2',tr(label)),node('span','font-semibold tabular-nums',value));
      breakdown.append(entry);
    };
    frame.append(node('h3','du-card-title',tr(b.scope?'首领阶段 · 本人角色|首領階段 · 本人角色|ボス戦 · 自分のキャラ':
      '通关全程 · 本人角色|通關全程 · 本人角色|クリア全体 · 自分のキャラ')),breakdown);
    const stage=encounterName(data,'stage',b.dungeon);
    const href=encounterLink(data,b.dungeon);
    if(stage){
      if(href&&!shared){
        const guide=node('a',link000+' no-styling w-fit max-w-full break-words',stage+' · '+tr('关卡攻略|關卡攻略|ステージ攻略'));
        guide.href=href;guide.dataset.encounterGuide='';
        frame.insertBefore(guide,breakdown);
      }else frame.insertBefore(node('p','font-semibold',stage),breakdown);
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
    frame.append(node('p','text-sm',tr('仅本次结算，不含队友或奇波。治疗量可能含溢出，不参与排名。|僅本次結算，不含隊友或奇波。治療量可能含溢出，不參與排名。|今回の記録のみ。仲間とキボを除きます。回復量には過剰回復が含まれる場合があり、順位対象外です。')));
    if(b.scope||!b.enemy)frame.append(node('p','text-sm',tr('此记录缺少全程数据或固定首领，仅供复盘。|此記錄缺少全程資料或固定首領，僅供復盤。|全体記録または固定ボスを確認できないため振り返り専用です。')));
  }
  if(p.skills.length){
    const entries=node('ul','du-list grid grid-cols-1 md:grid-cols-2 gap-x-4');
    for(const [id,level] of p.skills){
      const entry=node('li','du-list-row items-center px-0 py-2');
      entry.append(node('div','du-list-col-grow col-span-2 break-words',name(data,id)),
        node('div','font-semibold whitespace-nowrap','Lv.'+level));
      entries.append(entry);
    }
    frame.append(node('h3','du-card-title',tr(fields.skills)),entries);
  }
  if(shared)frame.append(node('div','du-divider my-1',tr('蓝源日报 · 面板实测|藍源日報 · 面板實測|ブルー日報 · 実測')));
  panel.append(frame);
  return panel;
}

function comparison(data,panels) {
  const tr=s=>t(data.lang,s),{status,changes=[],diff=[],incomplete}=panels.comparison;
  const note={
    character:'角色不同，切换 A、B 可分别查看。|角色不同，切換 A、B 可分別查看。|キャラクターが異なります。A、B を切り替えてください。',
    patch:'两个版本不同，请在同一版本重新保存。|兩個版本不同，請在同一版本重新儲存。|バージョンが違います。同じバージョンで再保存してください。',
    multi:'多项同时改变，无法将结果归于某件装备。|多項同時改變，無法將結果歸於某件裝備。|複数の変更があり、ひとつの装備の影響には絞れません。',
    one:'仅有一项配置变化。数值来自两次实测。|僅有一項配置變化。數值來自兩次實測。|設定が1か所異なります。数値はそれぞれの実測値です。',
    same:'已记录的配置相同。|已記錄的配置相同。|記録した構成は同一です。',
    partial:'部分配置未读，仅比较已知项。|部分配置未讀，僅比較已知項。|一部未取得のため確認できる項目だけを比較します。'
  };
  const box=node('article','du-card bg-card min-w-0 w-full');
  box.dataset.buildCard='diff';
  const frame=node('div','du-card-body gap-3 p-3 md:p-5');
  box.append(frame);
  const [a,b]=panels.saved.map(r=>r.snapshot);
  frame.append(node('h3','du-card-title',name(data,a.hero)+' · A → B'),node('p','text-sm',tr(note[status])));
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
  for(const key of changes){
    const item=node('li','du-list-row min-w-0 items-center px-0');
    item.append(node('div','font-semibold',title(tr,key)),node('div','du-list-col-grow col-span-2 break-words',
      valueOf(data,key,datum(a,key))+' → '+valueOf(data,key,datum(b,key))));
    items.append(item);
  }
  if(changes.length)frame.append(items);
  if(incomplete&&status==='multi')frame.append(node('p','text-sm',tr(note.partial)));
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
  frame.append(node('div','du-divider my-1','蓝源日报 · '+regionText(data.lang,data.region)+' · v'+a.patch));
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
    const draw=shared=>row?loadout(data,row,shared):comparison(data,panels);
    const card=draw(false);
    preview.replaceChildren(card);
    const controls=node('div','flex items-center flex-wrap gap-2 my-3');
    const alert=node('p','text-sm');alert.setAttribute('role','status');
    if(row||panels.comparison.diff)for(const ext of ['png','html']){
      const button=action(tr('保存面板 |儲存面板 |パネル保存 ')+ext.toUpperCase(),async()=>{
        for(const b of controls.children)b.disabled=true;
        // Keep the export in the same theme and width. The offline copy
        // includes only this view, never its navigation or recommendations.
        const copy=draw(true);
        preview.replaceChildren(copy);
        try{
          await save(copy,ext);
          if(copy.isConnected)alert.textContent=tr('已生成文件。|已產生檔案。|保存しました。');
        }catch{
          if(copy.isConnected)alert.textContent=tr('导出失败，请重试。|匯出失敗，請重試。|保存できませんでした。');
        }finally{
          if(copy.isConnected)preview.replaceChildren(card);
          for(const b of controls.children)b.disabled=false;
        }
      });
      button.dataset.buildExport=ext;
      controls.append(button);
    }
    detail.replaceChildren(controls,alert);
    if(row?.guide){
      fitting(detail,data,row.snapshot);
      detail.append(recommendations(data,row.snapshot,row.guide));
    }
  };
  for(const [index,text] of options){
    const button=action(text,()=>select(index),'du-tab h-auto min-h-11 whitespace-normal text-start text-foreground');
    button.dataset.buildSelect=String(index);buttons.append(button);
  }
  mount.append(heading,buttons,preview,detail);
  select(panels.saved.find(r=>r.participate)?.slot??panels.saved[0].slot);
}
