import {t} from './catalog.mjs';
import {node} from './private-tools.mjs';
import {previewSwap,gearIds,outfit,soloCopy} from './swap.mjs';

// Reuses the fitting form, game links, DaisyUI fieldsets, lists and collapses.
const swapSlots=['武器|武器|武器','上衣|上衣|上着','下装|下裝|ボトムス','耳饰|耳飾|耳飾り','戒指|戒指|指輪'];
const goals={damage:'输出|輸出|火力',healing:'治疗|治療|回復',shield:'护盾|護盾|シールド',support:'辅助|輔助|支援',break:'击破|擊破|ブレイク'};
const defense=['HP','防御|防禦|防御','击破值|擊破值|ブレイク値','冷却缩减|冷卻縮減|クールタイム短縮','治疗加成|治療加成|回復効果増加'];
export function swapView({field,gameLink,choices,weaponFields,elements},root,config,rules,labels,hero,measured,peer,previous,remember){
  const {lang}=config,tr=s=>t(lang,s);
  const name=id=>id===null?tr('未读取|未讀取|未取得'):!id?tr('空位|空位|空き'):labels[id]||'#'+id;
  const attribute=k=>k<6?tr(weaponFields[k]):k>=16?tr(defense[k-16]):
    tr(elements[k-6])+tr('属性伤害增幅|屬性傷害增幅|属性ダメージ増幅');
  const profile=rules.heroes[hero],steps=Object.keys(profile.equipment);
  const row=node('details','du-collapse du-collapse-arrow bg-card min-w-0');
  row.dataset.swap='';
  const body=node('div','du-collapse-content min-w-0 space-y-3');
  row.append(node('summary','du-collapse-title font-semibold',tr('单件、套装与两人试搭|單件、套裝與兩人試搭|単品・セット・2人で比較')),body);
  root.replaceChildren(row);
  if(!steps.length||!rules.armorValues){
    body.append(node('p','text-sm',tr('暂无完整配装资料。|尚無完整配裝資料。|セットのデータがありません。')));return;
  }
  const form=node('div','grid grid-cols-1 sm:grid-cols-2 gap-x-3 gap-y-1');
  const report=node('div','space-y-3 min-w-0');
  report.setAttribute('aria-live','polite');
  const addField=(label,id,options,value)=>{
    const pick=field(form,tr(label),id);
    fill(pick,options,value);return pick;
  };
  function fill(pick,items,value) {
    pick.replaceChildren(...items.map(([id,label])=>new Option(label,String(id))));
    if(items.some(([id])=>String(id)===String(value)))pick.value=String(value);
  }
  const presets=Object.entries(rules.heroes).flatMap(([id,x])=>Object.keys(x.equipment).map(lv=>[id+':'+lv,name(+id)+' · Lv.'+lv]));
  const isPanel=!!measured;
  const baseline=addField('对照起点|對照起點|変更前','basis',isPanel?[['measured',tr('当前实测|目前實測|実測パネル')]]:
    steps.map(level=>[level,tr('图鉴方案|圖鑑方案|図鑑例')+' · Lv.'+level]),previous?.basis||steps.at(-1));
  baseline.disabled=isPanel;
  const goal=addField('优先查看|優先查看|優先表示','goal',Object.entries(goals).map(([k,v])=>[k,tr(v)]),previous?.goal);
  const slot=addField('替换位置|替換位置|変更する部位','slot',
    [...swapSlots.map((v,i)=>[i,tr(v)]),['set',tr('四件一起换|四件一起換|4部位を一括変更')]],previous?.slot);
  const option=addField('候选装备|候選裝備|変更候補','swap',[]);
  const canPair=peer&&peer.hero!==hero&&peer.patch===measured?.patch;
  const other=addField('这件给谁|這件給誰|どちらに持たせる？','second',
    [['',tr('只看本角色|只看本角色|このキャラのみ')],
     ...(canPair?[['peer',tr('另一实测面板|另一實測面板|別の実測パネル')+' · '+name(peer.hero)]]:[]),
     ...presets.filter(([k])=>Number(k.split(':')[0])!==hero).map(([k,v])=>[k,tr('图鉴|圖鑑|図鑑')+' · '+v])],previous?.second);
  const base=(id,p,level)=>p?{hero:id,items:gearIds(p),soul:p.soul?.[0],pet:p.pet,real:true}:
    {hero:id,items:outfit(rules,id,level),soul:rules.heroes[id].primary[0],pet:rules.heroes[id].partners[0]};
  const from=()=>base(hero,measured,baseline.value);
  const indices=()=>slot.value==='set'?[1,2,3,4]:[Number(slot.value)];
  const fillItems=selected=>{
    const [i]=indices(),id=from().items[i];
    const candidates=i===0?choices(rules,hero,{weapon:id}).weapon:Object.keys(rules.armorValues).map(Number).filter(k=>rules.gear[k]===i+1);
    const sets=new Set();
    const paired=presets.filter(([key])=>{
      const [h,lv]=key.split(':'),items=outfit(rules,h,lv)?.slice(1).join('/');
      if(!items||sets.has(items))return false;
      sets.add(items);return true;
    });
    fill(option,[['',tr('保持原配置|保留原配置|変更なし')],...(slot.value==='set'?paired:
      candidates.filter(k=>k!==id).map(k=>[k,name(k)]))],selected);
    other.disabled=!option.value;
  };
  const precision=v=>new Intl.NumberFormat(lang,{maximumFractionDigits:4}).format(v);
  const describe=(base,result)=>{
    const block=node('div','space-y-2 min-w-0');
    block.dataset.swapHero=String(base.hero);
    const add=s=>block.append(node('p','text-sm break-words',s));
    block.append(node('h4','font-semibold',name(base.hero)+' · '+tr(base.real?'以实测配装为起点|以實測配裝為起點|実測を基準':'以图鉴为起点|以圖鑑為起點|図鑑例を基準')));
    report.append(block);
    if(!result){add(tr('这个角色没有同类武器的适配依据。|這個角色沒有同類武器的適配依據。|このキャラでの装備可否は未確認です。'));return;}
    const nav=node('div','flex flex-wrap gap-2 items-center');
    for(const i of indices()){
      const old=base.items[i],id=result.next[i];
      const buttons=node('div','flex flex-wrap gap-2 items-center');
      buttons.append(node('span','text-sm',tr(swapSlots[i])),old?gameLink(config,'gear',old,name(old)):node('span','text-sm',name(old)));
      if(old!==id)buttons.append(node('span','text-sm','→'),gameLink(config,'gear',id,name(id)));
      block.append(buttons);
    }
    if(!result.changes.length)add(tr('保持原配置 · 无须更换|保留原配置 · 無須更換|変更なし'));
    else if(result.unread.length)add(tr('原装备或词条未读，无法核算差额。|原裝備或詞條未讀，無法核算差額。|装備または属性が未取得のため、差は未計算です。'));
    else{
      if(result.close)add(tr('图鉴数值接近，优先保留原配置。|圖鑑數值接近，優先保留原配置。|図鑑値の差は僅かです。変更なしを優先。'));
      const list=node('ul','du-list');
      for(const r of result.rows){
        const item=node('li','du-list-row items-center px-0');
        const pct=r.pct?'%':'',delta=r.difference;
        const summary=attribute(r.kind)+(r.offElement?tr(' · 异属性| · 異屬性| · 別属性'):'');
        const numbers=precision(r.from)+pct+' → '+precision(r.to)+pct;
        const label=node('div','du-list-col-grow col-span-2 min-w-0');
        label.append(node('div',r.focus&&!r.offElement?'font-semibold':'text-sm',summary),node('p','text-sm tabular-nums',numbers));
        item.append(label,node('div','text-end tabular-nums break-words',(delta>0?'+':'')+precision(delta)+(r.pct?tr(' 个百分点| 個百分點| pt'):'')));
        list.append(item);
      }
      block.append(list);
    }
    const setText=x=>{
      if(x.missing)return tr('部分未读|部分未讀|一部未取得');
      return x.counts.map(([id,n])=>(rules.gearFamilies?.[id]?.[lang==='ja-JP'?1:lang==='zh-TW'?2:0]||rules.gearFamilies?.[id]?.[0]||'#'+id)+' × '+n).join(' / ')||tr('未成套|未成套|なし');
    };
    add(tr('套装组合 |套裝組合 |セット構成 ')+setText(result.old)+(result.changes.length?' → '+setText(result.now):''));
    if(result.lost)add(tr('原四件套会拆散。|原四件套會拆散。|元の4点セットは崩れます。'));
    if(result.gained)add(tr('换后集齐同系列四件。|換後集齊同系列四件。|同じシリーズが4点揃います。'));
    if(base.soul)nav.append(gameLink(config,'anima',base.soul,name(base.soul)));
    if(base.pet)nav.append(gameLink(config,'kibo',base.pet,name(base.pet)));
    nav.append(gameLink(config,'hero',base.hero,tr('核对技能循环|核對技能循環|スキル回しを確認')));
    block.append(nav);
    if(result.match===false)add(tr('灵子职业不符，需核对特效。|靈子職業不符，需核對特效。|霊子の職業が一致しません。'));
    if(result.shared===false)add(tr('搭档与角色没有共同属性。|搭檔與角色沒有共同屬性。|キボと属性が異なります。'));
    if(result.rows.some(r=>r.kind===19||r.kind===5))add(tr('冷却或回能可能改变循环，需按技能顺序复核。|冷卻或回能可能改變循環，需按技能順序複核。|CT・回復の差はスキル順に合わせて確認してください。'));
  };
  function refresh(){
    other.disabled=!option.value;
    const left=from(),mode=slot.value==='set'?'set':Number(slot.value);
    let candidate=[...left.items];
    if(option.value){
      if(mode==='set')candidate=outfit(rules,...option.value.split(':'));
      else candidate[mode]=Number(option.value);
    }
    report.replaceChildren();
    const primary=previewSwap(rules,left,mode,candidate,goal.value);
    if(!option.value&&primary===null){
      report.append(node('p','text-sm',tr('当前槽位未装备或未读，选一件开始试搭。|目前欄位空白或未讀，選一件開始試搭。|未装備または未取得。候補を選んでください。')));
    }else describe(left,primary);
    if(other.value&&!other.disabled&&primary){
      const [h,lv]=other.value.split(':');
      const right=h==='peer'?base(peer.hero,peer):base(Number(h),null,lv);
      const next=previewSwap(rules,right,mode,candidate,goal.value);
      if(next&&indices().some(i=>soloCopy(primary,next,i)))report.prepend(node('p','text-sm font-semibold',
        tr('只有一份时请二选一，两人不能同时装备这一份。|只有一份時請二選一，兩人不能同時裝備這一份。|1点のみなら、どちらか1人に装備してください。')));
      describe(right,next);
    }
    remember({basis:baseline.value,goal:goal.value,slot:slot.value,swap:option.value,second:other.value});
  }
  baseline.onchange=slot.onchange=()=>{fillItems();refresh();};
  goal.onchange=option.onchange=other.onchange=refresh;
  const info=tr('模拟换装 · 只比较替换部位的图鉴基础值。角色、技能、灵子、搭档与其他部位固定。未计强化、套装效果和战斗增益，不能推算战力。|模擬換裝 · 只比較替換部位的圖鑑基礎值。角色、技能、靈子、搭檔與其他部位固定。未計強化、套裝效果和戰鬥增益，無法推算戰力。|試着 · 変更部位の図鑑基礎値のみ比較。キャラ、スキル、霊子、キボと他の部位を固定。強化・セット効果・戦闘バフを含まないため、戦力は算出しません。');
  body.append(node('p','text-sm',info),form,report);
  const start=()=>{if(!row.open)return;fillItems(previous?.swap);refresh();row.removeEventListener('toggle',start);};
  row.addEventListener('toggle',start);
  if(previous)row.open=true;
}
