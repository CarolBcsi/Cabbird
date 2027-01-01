import {t,jobName,formName,affixName} from './catalog.mjs';
import {node,section} from './private-tools.mjs';

const flags={
  self:'自身|自身|自身',ally:'友方奇波|友方奇波|味方キボ',partner:'搭档|搭檔|パートナー',
  target:'对敌|對敵|敵対象',boss:'首领条件|首領條件|ボス条件',weather:'天气条件|天氣條件|天候条件',
  skill:'技能相关|技能相關|スキル関連',mark:'需印记|需印記|印が必要',chance:'概率触发|機率觸發|確率発動',
  exclusive:'效果不可叠加|效果不可疊加|重複不可',condition:'有触发或时长条件|有觸發或時長條件|条件・持続時間あり',
  tradeoff:'伴随代价|伴隨代價|デメリットあり',element:'元素相关|元素相關|属性条件'
};
const aims={
  satiety:'省饱腹|省飽腹|満腹度節約',hatch:'缩短孵化|縮短孵化|孵化時間短縮',grow:'提早成熟|提早成熟|成熟時間短縮',
  interval:'缩短采集间隔|縮短採集間隔|採集間隔短縮',processing:'缩短加工|縮短加工|加工時間短縮',
  product:'额外产物|額外產物|追加産物',refund:'返还材料|返還材料|素材返却'
};
const battle=use=>['battle','partner'].includes(use);
const descriptions=(lang,note)=>note?.text?.[lang==='ja-JP'?1:0];
export function usage(row,use,guide={}){
  const {notes={},innate=[],alternate=[],careers=[]}=guide;
  const job=row.jobs.find(x=>x.job===Number(use));
  if(!battle(use)){
    const enabled=!!job,selected=[],other=[];
    for(const key of row.traits){
      const note=notes[key];
      if(!note||note.job!==Number(use)||!enabled||!careers.includes(note.career)||!job.matched.includes(key))other.push(key);
      else selected.push(key);
    }
    return {selected,other,job,goals:[...new Set(selected.map(v=>notes[v]?.goal).filter(Boolean))]};
  }
  const all=row.genes||[],keep=all.filter(x=>!innate.includes(x));
  const skip=new Set(row.fit?.overlap||[]);
  const benefits=key=>notes[key]?.flags?.some(flag=>['partner','ally','target'].includes(flag));
  const suggestions=alternate.filter(k=>!all.includes(k)&&!innate.includes(k)
    &&(!notes[k]?.family||!keep.some(id=>notes[id]?.family===notes[k].family))
    &&(use!=='partner'||benefits(k)));
  return {fixed:all.filter(x=>innate.includes(x)),selected:keep.filter(x=>!skip.has(x)),
    overlap:[...skip],team:keep.filter(key=>!skip.has(key)&&benefits(key)),
    trade:keep.filter(k=>notes[k]?.flags?.includes('tradeoff')),
    unknown:keep.filter(k=>!notes[k]),suggestions:suggestions.slice(0,3)};
}

// A source text about a facility or proc is evidence for a condition,
// never a claim that the user's real team/production met it.
export function explainUsage(content,row,use,data,meta,guide){
  const {lang}=data,tr=s=>t(lang,s),name=id=>data.labels?.[id]||'#'+id;
  const rules=meta.guidance||{},notes=rules.notes||{},info=usage(row,use,rules);
  const add=(txt,cls='text-sm')=>content.append(node('p',cls,txt));
  const list=(ids,title)=>{if(ids?.length)add(tr(title)+' · '+ids.map(name).join('、'));};
  const describe=(ids,book)=>{
    if(!ids.length)return;
    const rows=node('ul','du-list min-w-0');
    for(const key of ids){
      const note=notes[key],line=node('li','du-list-row flex flex-col gap-1 min-w-0');
      const tags=(note?.flags||[]).map(k=>flags[k]).filter(Boolean).map(tr);
      if(note?.goal&&aims[note.goal])tags.push(tr(aims[note.goal]));
      const bar=node('div','flex flex-wrap gap-2 items-center');
      bar.append(guide(book,key));
      for(const text of tags)bar.append(node('span','du-badge du-badge-soft h-auto whitespace-normal break-words',text));
      line.append(bar);
      const detail=descriptions(lang,note);
      if(detail)line.append(node('p','text-sm break-words',detail));
      rows.append(line);
    }
    content.append(rows);
  };
  if(battle(use)){
    add(tr(use==='partner'?'搭档与队伍|搭檔與隊伍|パートナーと味方':'战斗条件|戰鬥條件|戦闘条件'),'font-bold');
    list(info.fixed,'固定因子 · 不占替换槽|固定因子 · 不佔替換槽|固定因子・交換対象外');
    list(info.overlap,'同系列低档 · 占槽但不重复加分|同系列低級 · 佔槽但不重複加分|同系列の下位・枠を使用し加点なし');
    if(info.team.length)list(info.team,'搭档、友方或对敌效果|搭檔、友方或對敵效果|味方・パートナー・敵に影響');
    else if(use==='partner')add(tr('未读到可核实的队伍效果。|未讀到可核實的隊伍效果。|味方に関する効果は未確認です。'));
    list(info.trade,'同时存在减益或代价|同時存在減益或代價|デメリットを確認');
    describe([...info.fixed,...info.selected,...info.overlap],'factor');
    if(row.fit&&info.suggestions.length&&(info.overlap.length||row.fit.penalty.length||row.fit.other.length)){
      const select=section(content,tr('可替换成哪些因子|可替換成哪些因子|交換候補'));
      select.body.append(node('p','text-sm',tr('同种图鉴推荐，需自行核对技能与元素。|同種圖鑑推薦，需自行核對技能與元素。|同種の図鑑に基づく候補。スキルと属性を確認してください。')));
      for(const key of info.suggestions)select.body.append(guide('factor',key));
    }
    if(row.genes?.length)add(tr('图鉴说明按独立效果列出。未读取队友配置和触发时长，不折算实战收益。|圖鑑說明按獨立效果列出。未讀取隊友配置和觸發時長，不折算實戰收益。|図鑑の個別効果です。味方の装備や発動時間を取得せず、実戦の効果は換算しません。'));
  }else{
    add(jobName(lang,use)+' · '+tr('可用岗位与效果|可用崗位與效果|作業と効果'),'font-bold');
    if(info.selected.length)describe(info.selected,'talent');
    else add(tr('未读到同时符合物种与所选工种的天赋。|未讀到同時符合物種與所選工種的天賦。|この種類と仕事の両方に合う才能は未確認です。'));
    list(info.other,'其他工种或未核，不计入本岗|其他工種或未核，不計入本崗|他の仕事・未確認のため対象外');
    add(tr('派驻前核对设施、体型限制和产物。当前占岗、饱腹和库存不影响原始资质。|派駐前核對設施、體型限制和產物。目前佔崗、飽腹和庫存不影響原始資質。|配置前に施設、体格制限、産物を確認してください。現在の空き・満腹度・在庫は入手時の評価に含めません。'));
  }
}

export function conditions(a,b,use,meta,lang){
  const tr=s=>t(lang,s),out=[];
  if(!!a.current!==!!b.current)out.push(tr('获取时与当前面板|取得時與目前面板|入手時と現在'));
  else if(a.current&&b.current){
    if(a.level!==b.level)out.push('Lv.'+a.level+' / Lv.'+b.level);
    if(a.patch!==b.patch)out.push(a.patch+' / '+b.patch);
  }else if(a.origin!==b.origin)out.push(tr('捕捉与孵化|捕捉與孵化|捕獲と孵化'));
  if(a.form!==b.form)out.push(formName(lang,a.form)+' / '+formName(lang,b.form));
  if(a.origin===6&&b.origin===6){
    if(a.egg!==b.egg||!a.egg)out.push(tr('原蛋不同或未核|原蛋不同或未核|卵の種類が異なるか未確認'));
    if(a.affix!==b.affix||a.affix<0)out.push(tr('词缀不同或未核|詞綴不同或未核|卵の特性が異なるか未確認'));
  }
  if(battle(use)){
    if(a.fit?.slots!==b.fit?.slots)out.push(tr('可替换槽数不同|可替換槽數不同|交換可能な枠数が異なります'));
  }else{
    const first=usage(a,use,meta.guidance),second=usage(b,use,meta.guidance);
    if(first.goals.slice().sort().join('/')!==second.goals.slice().sort().join('/'))
      out.push(tr('天赋用途不同，分别看时间、材料和产物|天賦用途不同，分別看時間、材料和產物|才能の用途が異なるため時間・素材・産物を個別に確認'));
  }
  return out;
}

export function stagesSummary(container,page,lang){
  const tr=s=>t(lang,s),v=page.stages;
  if(!v)return;
  const title=tr('同种记录 · 分别计数|同種記錄 · 各自計數|同じ種類の記録・個別集計');
  const {body}=section(container,title);
  body.classList.add('px-1');
  const list=node('ul','du-list');
  const unknown=tr('未读取|未讀取|未確認');
  const stock=page.current.filter(x=>x.stock).map(x=>(x.slot?'B':'A')+' · '+x.day+' · '+x.stock);
  const line=(name,value)=>{
    const part=node('li','du-list-row flex flex-wrap gap-2 px-1 justify-between text-sm');
    part.append(node('span','',tr(name)),node('strong','tabular-nums',value));
    list.append(part);
  };
  line('发现特殊 · 按物种|發現特殊 · 按物種|特殊な個体の発見',v.measured?v.seen+tr(' 只 · | 隻 · | 体 ・')+v.measured+tr(' 天| 天| 日'):unknown);
  if(v.recovered)line('其中捕捉补记 · 不分首轮或再刷|其中捕捉補記 · 不分首輪或再刷|うち捕獲で補完・再出現か不明',String(v.recovered));
  line('野外捕捉 · 所有形态|野外捕捉 · 所有形態|野外捕獲・全形態',v.days?(v.caught||0)+tr(' 只 · | 隻 · | 体 ・')+v.days+tr(' 天| 天| 日'):unknown);
  line('仓库同种 · 分快照|倉庫同種 · 分快照|倉庫内の同種・保存時',stock.join(' · ')||unknown);
  line('展示中 · 已公开物种的作品|展示中 · 已公開物種的作品|展示中・種類を公開した作品',String(v.cards));
  body.append(list,node('p','text-sm',tr('只计已关联的日报。仓库可能含孵化与往日所得，同一只也可出现在多份作品中。不据此计算留存率或稀有度。|只計已關聯的日報。倉庫可能含孵化與往日所得，同一隻也可出現在多份作品中。不據此計算留存率或稀有度。|連携した日報のみ。倉庫には孵化分や過去分も含まれ、同じ個体の複数作品もあります。残存率や希少性は推定しません。')));
}

export function eggSteps(content,row,data,guide,meta){
  const tr=s=>t(data.lang,s);
  const sequence=node('ol','du-list min-w-0');
  sequence.dataset.eggPath='';
  const line=(key,...values)=>{
    const part=node('li','du-list-row flex flex-wrap min-w-0 gap-2 items-center text-sm');
    part.append(node('strong','',tr(key)));
    for(const v of values)part.append(typeof v==='string'?node('span','break-words',v):v);
    sequence.append(part);
  };
  line('原蛋与词缀|原蛋與詞綴|卵と特性',row.egg?guide('egg',row.egg):tr('未核，不计同蛋名次|未核，不計同蛋名次|未確認・同じ卵との比較対象外'),
    row.affix>=0?affixName(data.lang,row.affix):tr('未读取|未讀取|未確認'));
  const h=row.hatch,possible=[];
  if(h?.outcomes===1)possible.push(tr('固定物种|固定物種|種類固定'));
  if(h?.guaranteed)possible.push(tr('含保底，确定效果不加分|含保底，確定效果不加分|確定効果は加点なし'));
  if(h?.forms.length)possible.push(tr('概率提升 · |機率提升 · |確率上昇 · ')+h.forms.map(f=>formName(data.lang,f)).join('、'));
  line('图鉴条件|圖鑑條件|図鑑の条件',possible.join(' · ')||tr('没有可核的变动档位|沒有可核的變動級別|変動条件は未確認'));
  line('出壳形态|出殼形態|孵化時の姿',guide('kibo',meta.id),formName(data.lang,row.form));
  line('资质时点|資質時點|素質の時点',row.day+tr(' · 领取时，见下方六维| · 領取時，見下方六維| ・受取時の6能力は下記'));
  const candidates=meta.current.filter(x=>x.form===row.form);
  line('同种现状|同種現況|同種の現在',candidates.length?
    tr('可在对照栏选择快照 |可在對照欄選擇快照 |比較欄で選択 ')+candidates.map(x=>x.slot?'B':'A').join(' / '):
    tr('可在日报选取同形态快照|可在日報選取同形態快照|日報で同じ姿の記録を選択できます'));
  content.append(sequence);
}
