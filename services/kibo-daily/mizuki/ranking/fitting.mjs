import {swapView} from './swap-view.mjs';
import {t,axes,number} from './catalog.mjs';
import {node,action} from './private-tools.mjs';

const elements=['无|無|無','火','风|風|風','地','木','冰|冰|氷','水','雷','光','暗|暗|闇'];
const professions=['','爆发|爆發|爆発','破坏|破壞|破壊','猛攻','增幅|增幅|増幅','赋予|賦予|支援'];
const roles={2001:'攻击|攻擊|攻撃',2002:'一击|一擊|一撃',2003:'支援',2004:'回复|回復|回復'};
const weaponFields=['攻击|攻擊|攻撃','暴击伤害|暴擊傷害|会心ダメージ','暴击率|暴擊率|会心率',
  '超限暴击率|超限暴擊率|EX会心率','超限强度|超限強度|EX強度','能量回复增幅|能量回復增幅|エネルギー回復増幅'];
const categories={
  weapon:'武器|武器|武器',soul:'灵子|靈子|霊子',partner:'奇波搭档|奇波搭檔|パートナー'
};
const book={weapon:'gear',soul:'anima',partner:'kibo'};

const unique=list=>[...new Set(list.filter(Number.isSafeInteger))];
export function choices(rules,hero,actual={}){
  const record=rules.heroes?.[hero];
  if(!record)return null;
  const plans=Object.values(record.equipment).map(v=>v[0]);
  return {
    weapon:unique([actual.weapon,...(rules.weapons?.[hero]||[]),...plans]).filter(id=>rules.gear[id]===1),
    soul:unique([actual.soul,...record.primary,...record.alternate]).filter(id=>rules.souls[id]!=null),
    partner:unique([actual.partner,...record.partners]).filter(id=>!!rules.pets[id]),
  };
}

// Report only a change of like-for-like catalogue attributes. A flat
// value is never subtracted from a percentage or from a measured panel.
export function weaponDelta(rules,from,to){
  const before=rules.weaponValues?.[from],after=rules.weaponValues?.[to];
  if(!before?.length||!after?.length||from===to)return [];
  const key=([kind,x])=>kind+'/'+x.endsWith('%');
  const left=new Map(before.map(x=>[key(x),parseFloat(x[1])]));
  return after.filter(x=>left.has(key(x))).map(x=>[x[0],parseFloat(x[1])-left.get(key(x)),x[1].endsWith('%')])
    .filter(row=>Math.abs(row[1])>0.00001);
}

export function fitSummary(rules,hero,selected){
  const actor=rules.actorInfo?.[hero],profile=rules.heroes?.[hero];
  if(!actor||!profile)return null;
  const {weapon,soul,partner}=selected;
  const values=rules.weaponValues?.[weapon]||[];
  const essence=rules.animaInfo?.[soul],pet=rules.petInfo?.[partner];
  const elements=values.filter(([kind])=>kind>=6).map(([kind])=>kind-6);
  const groups=profile.primary.includes(soul)?1:profile.alternate.includes(soul)?2:0;
  const match=essence?.job&&actor.job?essence.job===actor.job:null;
  return {actor,values,essence,pet,groups,match,
    offElement:elements.length>0&&elements.every(e=>!actor.elements.includes(e)),
    common:pet?.elements.filter(id=>actor.elements.includes(id))||[],
    template:profile.partners.includes(partner),profile:rules.pets?.[partner]};
}

export function gameLink(config,section,id,title){
  const {lang,region}=config;
  const a=node('a','du-btn du-btn-sm du-btn-soft no-styling min-h-9 h-auto whitespace-normal break-words',title);
  a.href='/atlas?'+new URLSearchParams({book:section,region,lang,edition:['zh-CN','zh-TW','ja-JP','en-US'].includes(config.edition)?config.edition:lang,entry:id,
    ...(section==='gear'?{list:'table'}:{})})+'#entries';
  return a;
}

export function figure(id){
  const frame=node('div','du-avatar');
  const wrap=node('div','size-14 rounded-box bg-brand-soft');
  const img=node('img','no-lightbox object-contain');img.src='/game/portraits/'+id+'.webp';
  img.alt='';img.decoding='async';img.loading='lazy';img.onerror=()=>frame.remove();
  wrap.append(img);frame.append(wrap);return frame;
}

export function field(content,text,tag){
  const box=node('label','du-fieldset grow basis-48 min-w-0');
  const pick=node('select','du-select w-full min-w-0 pe-7');
  pick.dataset.fittingField=tag;
  box.append(node('span','du-fieldset-legend',text),pick);content.append(box);
  return pick;
}

function showChoices(body,config,rules,labels,measured,peer){
  const planner=node("div","min-w-0");
  let plan;
  const {lang}=config,tr=s=>t(lang,s),num=v=>number(lang,v);
  const name=id=>labels[id]||'#'+id;
  const attribute=k=>k<6?tr(weaponFields[k]):tr(elements[k-6])+tr('属性伤害增幅|屬性傷害增幅|属性ダメージ増幅');
  const elementList=items=>(items||[]).map(i=>tr(elements[i]||String(i))).join(' / ');
  const actual=measured?{weapon:measured.gear[0]?.[0],soul:measured.soul?.[0],partner:measured.pet}:{};
  const heading=key=>tr(key==='partner'&&measured&&!actual.partner?
    '奇波候选（图鉴）|奇波候選（圖鑑）|キボ候補（図鑑）':categories[key]);
  const locked=measured?.hero||config.hero;
  // Only public guide choices belong to the browser history. Player panels
  // start from their own measured loadout and never influence another tab.
  const saved=!measured&&history.state?.publicFitting;
  const prior=saved?.version===rules.revision&&saved.lang===lang&&saved.region===config.region?saved:null;
  let stage={},factor={};
  const group=node('div','grid grid-cols-1 sm:grid-cols-2 gap-x-3 gap-y-1');
  const choicesFor=Object.entries(rules.heroes).filter(([id])=>rules.actorInfo?.[id]).map(([s])=>Number(s));
  const feedback=node('p','text-sm');feedback.setAttribute('role','status');
  const none=tr('没有已核实的搭配资料。|沒有已核實的搭配資料。|確認済みの編成データがありません。');
  if(!choicesFor.length||locked&&!choicesFor.includes(locked)){body.replaceChildren(node('p','text-sm',none));return;}
  const fill=(pick,ids,selected)=>{
    pick.replaceChildren(...ids.map(id=>new Option(name(id),String(id))));
    if(ids.includes(selected))pick.value=String(selected);
    if(!ids.length)pick.add(new Option(tr('暂无推荐|尚無推薦|候補なし'),''));
    pick.disabled=!ids.length;
  };
  const actor=field(group,tr('角色|角色|キャラクター'),'hero');
  fill(actor,locked?[locked]:choicesFor,locked||prior?.hero);
  const selectors={};
  for(const category of Object.keys(categories))selectors[category]=field(group,heading(category),category);
  const list=node('ul','du-list not-prose min-w-0');
  const reset=action(tr(measured?'恢复面板中的搭配|還原面板中的搭配|実測の装備に戻す':'恢复图鉴推荐|還原圖鑑推薦|おすすめに戻す'),()=>refresh(),'du-btn du-btn-sm du-btn-soft');
  const draw=()=>{
    list.replaceChildren();
    const hero=Number(actor.value);
    const selected=Object.fromEntries(Object.entries(selectors).map(([key,el])=>[key,Number(el.value)]));
    const info=fitSummary(rules,hero,selected);
    if(!info){feedback.textContent=none;return;}
    const {values,essence,pet,profile}=info;
    const summary=[name(hero),tr(professions[info.actor.job]||''),elementList(info.actor.elements)].filter(Boolean);
    feedback.textContent=summary.join(' · ');
    const parts=(label,id,title,type)=>{
      const row=node('li','du-list-row items-start px-0 py-3 min-w-0');
      const desc=node('div','du-list-col-grow col-span-2 min-w-0 space-y-2 break-words');
      desc.append(node('span','text-sm',label),node('h4','font-semibold',title));
      row.append(figure(id),desc);list.append(row);
      const nav=node('div','flex flex-wrap gap-2');
      nav.append(gameLink(config,type,id,tr('查看图鉴|查看圖鑑|図鑑を見る')));
      desc.append(nav);
      const add=text=>{if(text)desc.insertBefore(node('p','text-sm',text),nav);};
      return {add,desc,nav};
    };
    for(const [key,id] of Object.entries(selected)){
      if(!id)continue;
      const from=actual[key];
      const {add,desc,nav}=parts(heading(key),id,from&&id!==from?name(from)+' → '+name(id):name(id),book[key]);
      if(measured&&!from&&key!=='partner')add(tr('当前项为空或未读，以下为试搭。|目前項目為空或未讀，以下為試搭。|装備なし、または未取得のため、候補を表示します。'));
      if(key==='weapon'){
        add(values.map(([kind,v])=>attribute(kind)+' '+v).join(' · '));
        for(const [kind,diff,percent] of weaponDelta(rules,from,id)){
          add(attribute(kind)+' '+(diff>0?'+':'')+num(diff)+(percent?tr(' 个百分点| 個百分點| ポイント'):''));
        }
        if(from&&id!==from){
          const prior=rules.weaponValues?.[from]||[];
          const lost=prior.filter(([k,v])=>!values.some(([other,x])=>k===other&&v.endsWith('%')===x.endsWith('%')));
          if(lost.length&&values.length)add(tr('替换后不再提供 |替換後不再提供 |変更で失う効果 ')+lost.map(([k,v])=>attribute(k)+' '+v).join(' · '));
        }
        if(info.offElement)add(tr('武器的属性增幅与角色属性不同，先确认技能的实际伤害属性。|武器的屬性增幅與角色屬性不同，請先確認技能的實際傷害屬性。|武器とキャラの属性が異なります。スキルのダメージ属性を確認してください。'));
      }
      if(key==='soul'&&essence){
        const job=tr(professions[essence.job]||'');
        const grade=['','图鉴首选|圖鑑首選|第一候補','图鉴备选|圖鑑備選|代替候補'][info.groups];
        add([job,tr(grade)].filter(Boolean).join(' · '));
        if(info.match===false)add(tr('职业不一致，需核对灵子特效能否触发。|職業不一致，需核對靈子特效能否觸發。|職業が異なります。霊子効果の発動条件を確認してください。'));
        if(essence.levels?.length){
          const attr=lang==='zh-TW'?essence.attribute[0].replace(/[伤势坏星决击强复属风御结]/g,
            ch=>({'伤':'傷','势':'勢','坏':'壞','决':'決','击':'擊','强':'強','复':'復','属':'屬','风':'風','御':'禦','结':'結'})[ch]||ch):essence.attribute[lang==='ja-JP'?1:0];
          const progression=node('div','flex flex-wrap gap-2 items-end');
          const tier=field(progression,(attr||tr(categories.soul))+' · '+tr('效果档位|效果檔位|効果段階'),'tier');
          for(const [i,v] of essence.levels.entries())tier.add(new Option((i+1)+' · '+v,String(i)));
          if(stage.id===id&&Number.isSafeInteger(stage.index)&&stage.index>=0&&stage.index<tier.length)tier.selectedIndex=stage.index;
          const result=node('div','text-sm tabular-nums');result.setAttribute('aria-live','polite');
          const update=()=>{
            const i=tier.selectedIndex;
            stage={id,index:i};
            result.textContent=tr('当前试算 |目前試算 |選択中 ')+essence.levels[i]+
              (i+1<essence.levels.length?tr(' · 下一档 | · 下一檔 | · 次の段階 ')+essence.levels[i+1]:tr(' · 末档| · 末檔| · 最終段階'));
          };
          tier.onchange=update;update();
          desc.insertBefore(progression,nav);desc.insertBefore(result,nav);
        }
      }
      if(key==='partner'&&pet){
        const role=pet.roles.map(x=>tr(roles[x]||'')).filter(Boolean).join(' / ');
        add([elementList(pet.elements),role,pet.cost?tr('费用 |費用 |コスト ')+pet.cost:'',
          info.template?tr('有配队实例|有配隊實例|編成例あり'):''].filter(Boolean).join(' · '));
        add(info.common.length?tr('共有属性 |共有屬性 |共通の属性 ')+elementList(info.common):
          tr('没有共同属性，查看技能能否提供异属性支援。|沒有共同屬性，查看技能能否提供異屬性支援。|共通属性はありません。異なる属性での支援効果を確認できます。'));
        if(profile?.core?.length)add(tr('优先资质 |優先資質 |優先する資質 ')+profile.core.map(i=>tr(axes[i])).join(' / '));
        const traits=unique([...(profile?.flash||[]),...(profile?.recommended||[])]).filter(gene=>rules.factors[gene]);
        if(traits.length){
          const candidates=node('div','flex flex-wrap gap-2');
          const pick=field(candidates,tr('推荐因子|推薦因子|おすすめ因子'),'trait');
          fill(pick,traits,factor.id===id?factor.value:undefined);
          const selectedTrait=node('div','flex flex-wrap gap-2');
          const update=()=>{
            const gene=Number(pick.value);
            factor={id,value:gene};
            selectedTrait.replaceChildren(gameLink(config,'factor',gene,name(gene)));
            if(profile.flash.includes(gene))selectedTrait.append(node('span','text-sm',tr('闪光推荐|閃光推薦|光輝の候補')));
          };
          pick.onchange=update;update();desc.insertBefore(candidates,nav);desc.insertBefore(selectedTrait,nav);
        }
      }
    }
  };
  const refresh=state=>{
    const options=choices(rules,Number(actor.value),actual);
    stage=state?.stage||{};factor=state?.factor||{};
    for(const [key,pick] of Object.entries(selectors))fill(pick,options[key],state?.[key]??actual[key]);
    plan=undefined;
    swapView({field,gameLink,choices,weaponFields,elements},planner,config,rules,labels,Number(actor.value),measured,peer,state?.plan,p=>plan=p);
    draw();
  };
  actor.onchange=()=>refresh();
  if(!measured)body.addEventListener('click',event=>{
    const link=event.target.closest?.('a[href^="/atlas?"]');
    if(!link||event.button||event.ctrlKey||event.metaKey||event.shiftKey||event.altKey)return;
    const publicFitting={version:rules.revision,lang,region:config.region,hero:Number(actor.value),stage,factor,plan};
    for(const [key,pick] of Object.entries(selectors))publicFitting[key]=Number(pick.value);
    try{history.replaceState({...history.state,publicFitting},'');}catch{}
  },true);
  for(const pick of Object.values(selectors))pick.onchange=draw;
  const intro=tr('试搭只对照图鉴参数。灵子档位手动选择，增益生效与覆盖时间以实战为准。|試搭只對照圖鑑參數。靈子檔位手動選擇，增益生效與覆蓋時間以實戰為準。|図鑑の値で比較します。霊子の段階は手動選択です。発動と持続は実戦で確認してください。');
  const foot=tr('资料 |資料 |参照 ')+['Ennead','Wiki',rules.revision].join(' · ');
  body.replaceChildren(node('p','text-sm',intro),group,feedback,planner,list,reset,node('p','text-xs',foot));
  refresh(prior?.hero===Number(actor.value)?prior:null);
}

// Anonymous reference files are shared by public guides and private
// loadouts. No owned item, chosen character or test is sent with a GET.
export function fitting(parent,config,snapshot,peer){
  const tr=s=>t(config.lang,s);
  const details=node('details','not-prose du-collapse du-collapse-arrow bg-brand-soft my-3 scroll-mt-28');
  details.dataset.fit='';
  const title=tr('试搭武器、灵子与奇波|試搭武器、靈子與奇波|武器・霊子・キボを比較');
  const body=node('div','du-collapse-content min-w-0 space-y-3');
  details.append(node('summary','du-collapse-title cursor-pointer font-semibold',title),body);
  parent.append(details);
  if(!snapshot&&(history.state?.publicFitting||location.hash==='#try-build'))details.open=true;
  let busy=false,done=false;
  const load=async()=>{
    if(busy||done||!details.open)return;
    busy=true;body.ariaBusy='true';
    body.replaceChildren(node('span','du-loading du-loading-spinner'));
    try{
      const get=file=>fetch('/game/'+file+'.json',{credentials:'omit'}).then(r=>{if(!r.ok)throw new Error();return r.json();});
      const [facts,labels]=await Promise.all([get('rulebook'),config.labels||get('names-'+config.lang)]);
      if(!details.isConnected)return;
      showChoices(body,config,facts,labels,snapshot,peer);done=true;
    }catch{
      body.replaceChildren(action(tr('读取资料失败，重试|讀取資料失敗，重試|読み込みを再試行'),load));
    }finally{busy=false;body.ariaBusy='false';}
  };
  details.ontoggle=load;
  return details;
}
