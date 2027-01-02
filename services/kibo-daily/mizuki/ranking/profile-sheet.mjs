// Owner-selected facts shared by the browser and the compact native reader.
// The reference material is deliberately separate from the scoring rules.
// Asset numbers below refer to the public /game allow-list, never a URL,
// GUID, hash of a player, inventory key or install path.
import {t,languages,axes,grades,jobName,formName,statFormat,statLabel,number,pct,affixName} from './catalog.mjs';

const elements=['无|無|無','火','风|風|風','地','木','冰|冰|氷','水','雷','光','暗|暗|闇'];
const clean=(x,max=68)=>Array.from(String(x??'').replace(/[\p{Cc}\p{Cf}<>]|##|https?:\S+/giu,'').trim()).slice(0,max).join('');
const pair=(key,value='',art=0)=>[clean(key,32),clean(value),art];
const part=(k,v,id,rows)=>[clean(k,32),clean(v,48),id,rows.filter(Boolean)];
const validAxes=a=>a?.length===6&&a.every(x=>Number.isInteger(x)&&x>0&&x<grades.length);
const localized=lang=>value=>clean(value?.[Math.max(0,languages.indexOf(lang))]||value?.[0],92);

export function gearInfo(book,lang,kit,spirit){
  const text=localized(lang),tr=x=>t(lang,x);
  const facts=(ranges,lv)=>ranges?.flatMap(([key,...levels])=>{
    const stat=book.attrs?.[key],value=levels[lv];
    return stat&&Number.isFinite(value)?[pair(text(stat[1]),stat[0]?pct(lang,value/10000):number(lang,value))]:[];
  })||[];
  const counts=new Map(),seen=new Set(),effects=[];
  function detail(piece,soul=false){
    if(!piece?.[0]||seen.has(piece[0]))return;
    const [id,lv,star,q]=piece;
    seen.add(id);
    const label='Lv.'+lv+(star!=null?'   '+star+'★':'');
    if(soul){
      const key=book.spirits?.[id];
      return {id,label,rows:facts(book.levels?.[key],lv)};
    }
    const [,set,range,unlock]=book.items?.[id]||[];
    const quality=text(book.quality?.[q]);
    const rows=facts(range,lv);
    if(set)counts.set(set,(counts.get(set)||0)+1);
    // The level changes replace an earlier skill in the same position.
    // Two different positions may legitimately carry the same skill.
    const slots=new Map();
    for(const [at,position,key,level] of unlock||[]){
      if(at<=star&&book.skills?.[key])slots.set(position,pair(text(book.skills[key]),'Lv.'+level));
    }
    const suffix=[quality||(!q?'':tr('品质 |品質 |品質 ')+q),label].filter(Boolean).join('  ');
    return {id,label:suffix,rows:[...rows,...slots.values()]};
  }
  const gear=kit.filter(x=>x?.[0]).map(x=>detail(x)).filter(Boolean),soul=detail(spirit,true);
  for(const [id,count] of counts){
    const group=book.sets?.[id];
    if(!group||count<2)continue;
    const name=text(group[0]);
    for(const tier of [2,4])if(count>=tier&&text(group[tier/2]))
      effects.push([name+'  ·  '+tier+tr(' 件| 件|点'),text(group[tier/2]),0]);
  }
  return {gear,soul,effects};
}

export function profileFor(data,item,entry){
  const {lang,sheetBook:book}=data,{summary:s,profile:p={},code}=item;
  if(!book||!s)return;
  const hero=!!s.hero&&/^E0[1237]$|^E11$/.test(code);
  const values=p.axes||s.axes;
  const pet=!hero&&!!s.species&&/^[BC]/.test(code)&&(validAxes(values)||!!s.job||p.level);
  if(!hero&&!pet)return;
  const model=hero?s.hero:s.species;
  const source=(hero?book.heroes:book.pets)?.[model]||{};
  const tr=x=>t(lang,x),text=localized(lang);
  const label=id=>clean(data.labels?.[id],26);
  const unit=label(model);
  if(!unit)return;
  const att=(source.elements||[]).filter(x=>Number.isInteger(x)&&x>=0&&x<elements.length);
  const form=s.form;
  const special=pet&&(form===1||form===3);
  const variants=source.skins||[];
  // S1 is not a universal skin. Only use a sole variant, or the specific
  // variant the saved record identifies. Starlit is element-based.
  const costume=variants.length===1?variants[0]:variants[p.variant-1];
  const art=hero?model:special?costume||0:source.art||model;
  const tone=(hero||special&&costume&&variants.length===1?source.tone:0)||att[0]||0;
  const type=att.map(i=>pair(tr(elements[i]),'',book.elements?.[i]||0));
  const card={hero,unit,tone,art,type,back:hero?source.back||0:0,emblem:0,stage:0,level:'',kind:'',subtitle:'',skills:[],steps:[],stats:[],
    weapon:[],gear:[],effects:[],partner:[],extra:'',base:'',note:''};
  const primary=[5,1,3,7,230,229];
  const rows=(title,values,limit=4)=>{
    let line=[],heading=title;
    function emit(){
      if(line.length)card.effects.push(pair(heading,line.join('    ')));
      line=[];heading='';
    }
    for(const val of values){
      if(line.length&&(line.length===limit||[...line,val].join('    ').length>46))emit();
      if(val)line.push(val);
    }
    emit();
  };
  function fillReadings(readings){
    const known=new Map(readings.filter(([,v])=>Number.isFinite(v)));
    const priorities=[...primary,8,222,6,105,21,22,23,24,29,231];
    if(hero&&Number.isSafeInteger(s.stat)&&!priorities.slice(0,14).includes(s.stat))priorities.splice(12,0,s.stat);
    const ids=[...new Set([...priorities,...known.keys()])].filter(k=>known.has(k));
    const icons=new Set([...primary,6,8,21,22,23,24,29,105,231]);
    const descriptor=k=>pair(statLabel(lang,k),statFormat(lang,k,known.get(k)),
      icons.has(k)?8100000+k:k>=51&&k<=70?book.elements?.[(k-51)%10]||0:0);
    card.stats=ids.slice(0,14).map(descriptor);
    return ids.slice(14).map(descriptor);
  }
  const moreReadings=tail=>rows(tr('更多属性|更多屬性|その他の能力'),tail.map(([k,v])=>k+'  '+v),3);
  if(hero){
    card.level=s.level?'Lv.'+s.level:'';
    card.kind=[s.star!=null?s.star+'★':'',s.rank!=null?tr('突破 |突破 |突破 ')+s.rank:'',
      s.grade!=null?tr('定弦 |定弦 |調律 ')+s.grade:''].filter(Boolean).join('    ');
    card.emblem=source.emblem||0;
    card.stage=Math.max(0,Math.min(6,s.grade||0));
    card.steps=Number.isInteger(s.grade)?(source.grade||[]).map(x=>text(x)):[];
    const step=card.steps[card.stage-1]?.split(/[：:]/u).at(-1);
    card.subtitle=step?tr('定弦 |定弦 |調律 ')+card.stage+'  ·  '+step:'';
    const abilities=new Map(p.skills||[]);
    if(s.skill&&s.lv)abilities.set(s.skill,s.lv);
    const ids=[...new Set([...(source.skills||[]),...abilities.keys()])];
    for(const id of ids){
      if(!abilities.has(id)||!label(id))continue;
      card.skills.push(pair(label(id),'Lv.'+abilities.get(id),source.skills?.includes(id)?id:0));
      // Icons use the six original slots. Every read level goes into the list below.
    }
    const stats=p.stats||s.cardStats||(s.stat!=null?[[s.stat,s.value]]:[]);
    const extraStats=fillReadings(stats);
    const partner=p.partner||s.pet;
    if(partner&&label(partner))card.partner=pair(tr('同行奇波|同行奇波|パートナー'),label(partner),partner);
    const {gear,soul,effects}=gearInfo(book,lang,[s.weapon,...s.gear||[]],s.soul);
    for(const piece of [...gear,soul].filter(Boolean)){
      const box=part(label(piece.id)||tr('装备|裝備|装備'),piece.label,piece.id,piece.rows);
      if(piece.id===s.weapon?.[0])card.weapon=box;
      else card.gear.push(box);
    }
    card.effects=effects;
    if(extraStats.length)moreReadings(extraStats);
    rows(tr('技能等级|技能等級|スキルLv'),card.skills.map(([name,level])=>name+' '+level));
    card.skills=card.skills.slice(0,6);
    const stages=card.steps.slice(0,card.stage).map((v,i)=>(i+1)+' · '+v.split(/[：:]/u).at(-1));
    if(stages.length>1)rows(tr('已激活定弦|已啟用定弦|解放済み調律'),stages,3);
    if(gear.length||soul)card.base=tr('装备与灵子为该等级的图鉴基础值，角色栏为实测常驻属性|裝備與靈子為該等級的圖鑑基礎值，角色欄為實測常駐屬性|装備・霊子は該当Lvの図鑑基礎値。キャラは実測の常時ステータス');
    if(!card.stats.length)card.base=tr('常驻属性未读取|常駐屬性未讀取|常時ステータス未取得');
  }else{
    const current=Number.isInteger(p.level);
    const comparison=p.axesReference||s.axesReference,total=p.individuals||s.individuals;
    card.level=current?'Lv.'+p.level:p.initialLevel?'Lv.'+p.initialLevel:tr('等级未记录|等級未記錄|Lv記録なし');
    card.kind=current?formName(lang,form):[formName(lang,form),code[0]==='C'?tr('孵化|孵化|孵化'):tr('捕捉|捕捉|捕獲'),s.day].filter(Boolean).join('    ');
    card.subtitle=tr(current?'当前六维|當前六維|現在の6能力':'获得时六维|獲得時六維|獲得時の6能力');
    if(!art)card.note=tr('异色外观未区分|異色外觀未區分|色違いの外見は未特定');
    const life=[p.rank!=null?tr('突破 |突破 |突破 ')+p.rank:'',p.favor!=null?tr('好感 |好感 |親密度 ')+p.favor:'',
      p.crown!=null?tr('冠级 |冠級 |冠ランク ')+p.crown:''];
    const mid=comparison?.length===6;
    const measured=p.stats?.length>0;
    const observed=p.values?.length===6;
    if(validAxes(values)){
      entry.axes=values.map((v,i)=>[tr(axes[i]),grades[v],Math.round(v*10000/9)]);
      card.extra=[...life,tr('满档 |滿級 |最高ランク ')+values.filter(v=>v===9).length+' / 6'].filter(Boolean).join('   ');
    }
    if(measured){
      const extraStats=fillReadings(p.stats);
      if(extraStats.length)moreReadings(extraStats);
      card.subtitle=tr('当前属性|當前屬性|現在のステータス');
    }else if(observed){
      card.stats=p.values.map(([a,b],i)=>{
        const k=primary[i],bonus=statFormat(lang,k,b/10000);
        return pair(tr(axes[i]),statFormat(lang,k,a/10000)+(b>=0?' + ':' ')+bonus,8100000+k);
      });
      card.subtitle=tr('基础值 + 加成|基礎值 + 加成|基礎値 ＋ 加算');
    }else if(validAxes(values)){
      card.stats=entry.axes.map(([key,v],i)=>{
        const ref=comparison?.[i]?.[2];
        return pair(key,grades[ref]?v+'  /  '+grades[ref]:v,8100000+primary[i]);
      });
      if(mid)card.subtitle+=tr('   本人 / 中位|   本人 / 中位|   自分 / 中央値');
    }
    const factor=p.factor??s.factor;
    const genes=[...new Set(p.genes||[...s.matched||[],...s.penalty||[],...s.other||[]])];
    if(factor>0&&!genes.includes(factor))genes.unshift(factor);
    const rainbow=genes.filter(k=>k===factor||book.factorRanks?.[k]===6).map(label).filter(Boolean);
    const remaining=genes.filter(k=>k!==factor&&book.factorRanks?.[k]!==6).map(k=>{
      const tier=book.factorRanks?.[k];
      return label(k)?label(k)+(tier?tr('  品质 |  品質 |  品質 ')+tier:''):'';
    }).filter(Boolean);
    const traits=[...new Set(p.traits||s.traits||[])].map(k=>{
      const level=book.talentLevels?.[k];
      return label(k)?label(k)+(level?' Lv.'+level:''):'';
    }).filter(Boolean);
    const upper=new Map(p.ceilings||[]);
    const work=p.work||s.job&&[[s.job,s.grade]]||[];
    const jobs=work.filter(([key,v])=>Number.isSafeInteger(key)&&Number.isFinite(v))
      .map(([job,value])=>pair(jobName(lang,job),value+(upper.has(job)?' / '+upper.get(job):''),book.jobs?.[job]||0));
    card.skills=jobs.slice(0,6);
    if(s.egg)card.weapon=part(label(s.egg)||tr('原蛋|原蛋|卵'),affixName(lang,s.affix),0,[]);
    rows(tr('彩色因子|彩色因子|虹特性'),rainbow,4);
    rows(tr('天赋因子|天賦因子|特性'),remaining,4);
    rows(tr('家园天赋|家園天賦|ホーム才能'),traits,4);
    rows(tr(upper.size?'工种资质 / 上限|工種資質 / 上限|作業適性 / 上限':'家园工种资质|家園工種資質|ホーム作業適性'),jobs.map(([k,v])=>k+' '+v),upper.size?4:5);
    if(observed&&measured){
      rows(tr('基础值 + 加成|基礎值 + 加成|基礎値 ＋ 加算'),p.values.map(([a,b],i)=>
        tr(axes[i])+' '+statFormat(lang,primary[i],a/10000)+(b>=0?' + ':' ')+statFormat(lang,primary[i],b/10000)),3);
    }
    if(validAxes(values)){
      for(let i=0;i<values.length;i++){
        const level=values[i],peers=comparison?.[i],same=peers?.[1];
        const details=[];
        if(p.potential?.[i]!=null)details.push(pair(tr('资质值|資質值|資質値'),String(p.potential[i])));
        if(mid&&peers?.[2]&&(measured||observed))details.push(pair(tr('中位|中位|中央値'),grades[peers[2]]));
        if(same&&total)details.push(pair(tr('同档|同級|同ランク'),same+' / '+total));
        if(same&&total)details.push(pair(tr('分位|百分位|百分位'),pct(lang,(peers[0]+same/2)/total)));
        card.gear.push(part(tr(axes[i]),grades[level],0,details));
      }
    }
    const absent=[];
    if(!measured&&!observed)absent.push(tr('六维数值|六維數值|能力実数値'));
    if(!rainbow.length&&!remaining.length)absent.push(tr('因子|因子|特性'));
    if(!traits.length)absent.push(tr('家园天赋|家園天賦|ホーム才能'));
    if(!jobs.length)absent.push(tr('工种资质|工種資質|作業適性'));
    if(absent.length)card.base=tr('该个体缺少记录 · |該個體缺少紀錄 · |記録なし · ')+absent.join(' / ');
  }
  return card;
}

export function profileArt(card){
  if(!card)return [];
  return [card.art,card.back,card.emblem,...card.stats.map(x=>x[2]),...card.type.map(x=>x[2]),...card.skills.map(x=>x[2]),
    card.partner[2],card.weapon[2],...card.gear.map(x=>x[2])].filter(Boolean);
}
export function profileLines(card){
  if(!card)return [];
  const list=a=>a.map(([k,v])=>[k,v].filter(Boolean).join('  '));
  const parts=[card.weapon,...card.gear].filter(x=>x.length);
  return [card.unit,card.level,card.kind,...list(card.type),card.subtitle,card.note,...list(card.skills),
    ...card.steps,...list(card.stats),...parts.flatMap(([k,v,,rows])=>[k+'  '+v,...list(rows)]),
    ...list(card.effects),card.partner.length?card.partner.slice(0,2).join('  '):'',card.extra,card.base].filter(Boolean);
}
