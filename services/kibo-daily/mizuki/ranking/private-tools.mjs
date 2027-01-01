import {gameLink} from './fitting.mjs';
import {planner} from '../memory-plan.mjs';
import {groups,t,number,pct,scopeText} from './catalog.mjs';

export function node(tag,cls='',text=''){
  const n=document.createElement(tag);n.className=cls;n.textContent=text;return n;
}
export function action(text,fn,cls='du-btn du-btn-soft'){
  const b=node('button',cls,text);b.type='button';b.onclick=fn;return b;
}

export function section(mount,title) {
  const item=node('details','du-collapse du-collapse-arrow bg-brand-soft');
  const summary=node('summary','du-collapse-title font-medium',title);
  const body=node('div','du-collapse-content space-y-2');
  item.append(summary,body);mount.append(item);
  return {item,body};
}

// Use native form controls inside daisyUI fieldsets. No persistent browser
// storage, speculative fetch, default selection or implicit submission.
export function goals(mount,data,send,onChanged) {
  const {lang,labels={}}=data,tr=v=>t(lang,v);
  const name=(id,title)=>labels[id]||tr(title)+' '+id;
  const pet=id=>name(id,'奇波|奇波|キボ');
  const egg=id=>name(id,'蛋|蛋|卵');
  const box=id=>name(id,'记忆箱|記憶箱|記憶箱');
  const product=id=>name(id,'产物|產物|アイテム');
  const {item,body}=section(mount,tr('预选明日目标|預選明日目標|翌日の目標を設定'));
  item.dataset.goals='';
  const status=node('p','text-sm');status.setAttribute('role','status');
  const content=node('div','space-y-3');
  body.append(status,content);
  let busy=false,ready=false;
  const collator=new Intl.Collator(lang,{numeric:true});
  const wait=tr('正在读取…|正在讀取…|読み込み中…');
  const failure=tr('未能保存，请重新读取目标。|無法儲存，請重新讀取目標。|保存できません。再読み込みしてください。');
  const show=state=>{
    content.replaceChildren(node('p','text-sm',tr('按游戏服务器时间生效，可在生效前更改或取消。每类限一项。达成后，目标可作为匿名榜单分组。|依遊戲伺服器時間生效，可在生效前更改或取消。每類限一項。達成後，目標可作為匿名榜單分組。|サーバー時刻で適用します。各項目1つまで、開始前は変更または解除できます。設定した目標は匿名の集計区分になります。')));
    const boxes=new Map();
    for(const [pool,id] of state.boxes){
      if(!boxes.has(pool))boxes.set(pool,[]);
      boxes.get(pool).push(id);
    }
    for(const kind of ['B','C','D']){
      const {next,active,hour}=state.windows[kind];
      const title={B:'想抓的奇波 · 人气投票|想抓的奇波 · 人氣投票|捕まえたいキボ・人気投票',C:'孵化目标|孵化目標|孵化目標',D:'拆封目标|拆封目標|開封目標'}[kind];
      const names=kind==='C'?egg:box,items=kind==='D'?product:pet;
      const rows=kind==='B'?[[0,state.wild]]:kind==='C'?state.eggs:[...boxes];
      const field=node('fieldset','du-fieldset min-w-0');
      field.dataset.kind=kind;
      field.append(node('legend','du-fieldset-legend',tr(title)),
        node('p','text-sm',next+' · '+String(hour).padStart(2,'0')+':00'));
      const fmt=x=>(x.source?names(x.source)+' → ':'')+items(x.item);
      const find=day=>state.chosen.find(x=>x.day===day&&x.kind===kind);
      const prior=find(active),saved=find(next);
      if(prior)field.append(node('p','font-medium',tr('已生效 |已生效 |適用中 ')+fmt(prior)));
      const pending=node('p','font-medium');
      pending.dataset.pending='';
      field.append(pending);
      const controls=node('div','flex flex-wrap gap-2 items-end min-w-0');
      const select=(title,key)=>{
        const label=node('label','du-fieldset min-w-0 grow basis-48');
        const el=node('select','du-select w-full min-w-0 pe-7');
        el.dataset[key]='';
        label.append(node('span','du-fieldset-legend',tr(title)),el);
        controls.append(label);return el;
      };
      const fill=(el,list,format,selected)=>{
        const sorted=list.slice().sort((a,b)=>collator.compare(format(a),format(b)));
        el.replaceChildren(new Option(tr('请选择|請選擇|選択してください'),''),...sorted.map(i=>new Option(format(i),String(i))));
        if(selected&&list.includes(selected))el.value=String(selected);
        el.disabled=!list.length;
      };
      const origin=kind==='B'?null:select(kind==='C'?'原蛋|原蛋|卵':'箱型|箱型|箱の種類','source');
      const target=select(kind==='D'?'目标产物|目標產物|目標アイテム':'目标奇波|目標奇波|目標キボ','target');
      const targets=new Map(rows);
      const setItems=selection=>fill(target,targets.get(Number(origin?.value||0))||[],items,selection);
      const save=action(tr('保存目标|儲存目標|目標を保存'),()=>submit(false),'du-btn du-btn-primary');
      const cancel=action(tr('取消预选|取消預選|設定を解除'),()=>submit(true));
      const message=node('p','text-sm');message.setAttribute('role','status');
      const current=()=>{
        const result=find(next);
        pending.hidden=!result;
        pending.textContent=result?tr('已预选 |已預選 |設定済み ')+fmt(result):'';
        cancel.hidden=!result;
        save.disabled=!target.value||!!(result&&result.item===Number(target.value)&&result.source===Number(origin?.value||0));
      };
      const initial=()=>{
        if(origin)fill(origin,[...targets.keys()],names,find(next)?.source);
        setItems(find(next)?.item);current();
      };
      const submit=async(clear)=>{
        if(busy)return;
        const source=clear?0:Number(origin?.value||0),id=clear?0:Number(target.value);
        busy=true;content.querySelectorAll('fieldset').forEach(e=>e.disabled=true);
        message.textContent=tr('正在保存…|正在儲存…|保存中…');
        try {
          const changed=await send('choose',{day:next,source,item:id,kind});
          if(!item.isConnected)return;
          if(changed.region!==state.region||changed.day!==next||changed.kind!==kind||changed.item!==id||changed.source!==source)throw new Error();
          state.chosen=state.chosen.filter(x=>x.kind!==kind||x.day!==next);
          if(id)state.chosen.push(changed);
          onChanged(changed);initial();message.textContent=clear?tr('已取消。|已取消。|解除しました。'):tr('已保存。|已儲存。|保存しました。');
        }catch(e){
          if(!item.isConnected)return;
          message.textContent=e.message||failure;
          message.append(action(tr('重新读取|重新讀取|再読み込み'),load,'du-btn du-btn-soft du-btn-sm'));
        }finally{
          busy=false;content.querySelectorAll('fieldset').forEach(e=>e.disabled=false);
        }
      };
      if(origin)origin.onchange=()=>{setItems();current();message.textContent='';};
      target.onchange=()=>{current();message.textContent='';};
      initial();controls.append(save,cancel);
      save.dataset.saveGoal='';cancel.dataset.clearGoal='';
      if(rows.length)field.append(controls);
      else field.append(node('p','text-sm',tr('暂无本服可选项目。|暫無本服可選項目。|このサーバーではまだ選択できません。')));
      if(!rows.length&&saved)field.append(cancel);
      field.append(message);content.append(field);
    }
  };
  async function load(){
    if(busy||!item.isConnected)return;
    busy=true;status.textContent=wait;content.replaceChildren();
    try {
      const r=await send('goals',{});
      if(!item.isConnected)return;
      show(r);ready=true;status.textContent='';
    }catch(e){
      if(!item.isConnected)return;
      ready=false;status.textContent=e.message;
      content.append(action(tr('重试|重試|再試行'),load));
    }finally{busy=false;}
  }
  item.ontoggle=()=>{if(item.open&&!ready)load();};
}

export function history(mount,data,observations,panels,panelHost) {
  const {lang,labels={}}=data,tr=v=>t(lang,v),num=n=>number(lang,n);
  if(!observations)return;
  const {item,body}=section(mount,tr('查看我的原始统计|查看我的原始統計|集計元の記録'));
  item.dataset.history='';
  // The selected batch stays in place. Use the full report width for the
  // calculator, outside the history, category and list-row gutters.
  const plan=node('div','w-full min-w-0 scroll-mt-28');
  plan.dataset.memoryBudget='';
  mount.prepend(plan);
  // Links are derived from catalogue IDs only. Selected loadouts and
  // observed quantities stay on the authenticated page.
  const jump=(group,hero,label,hash)=>{
    const a=node('a','du-btn du-btn-soft du-btn-sm no-styling min-h-9 h-auto whitespace-normal',tr(label));
    a.href='/rank?'+new URLSearchParams({lang,region:data.region,group,hero})+hash;
    a.target='_blank';a.rel='noopener noreferrer';return a;
  };
  // Four-star selections are a subset of the corresponding rarity.
  // Keep resource planning local. Never infer selector receipts from draws.
  function goalsForPool(desc,x){
    const {body:detail,item:wrap}=section(desc,tr('目标与余量|目標與餘量|目標と残り回数'));
    wrap.dataset.drawTargets='';
    const put=s=>detail.append(node('p','text-sm break-words',s));
    const ratio=(n,d)=>d?num(n)+' / '+num(d):tr('暂无样本|暫無樣本|記録なし');
    const tag=x.type===2?'灵子|靈子|霊子':'角色|角色|キャラ';
    const v=x.targets;
    if(v){
      put('5★ '+named(v.high,tag)+' · '+ratio(v.hits,v.n5)+
        (v.guaranteed?tr(' · 必得目标，不计小保底胜率| · 必得目標，不計小保底勝率| · 確定枠はすり抜け率の対象外'):''));
      put(tr('4★ 任一提升对象|4★ 任一提升對象|★4 ピックアップ全体')+' · '+ratio(v.any,v.n4));
      for(const {id,hits} of v.four)
        put('4★ '+named(id,tag)+' · '+ratio(hits,v.n4));
      put(tr('分母是同池同星级的获得总数。|分母是同池同星級的獲得總數。|分母は同じガチャ・同じレア度の入手総数です。'));
    }else put(tr('提升名单、池期或稀有度待核，只列已知获得。|提升名單、池期或稀有度待核，只列已知獲得。|対象・期間・レア度を確認中です。確認できた入手数のみ表示します。'));
    put(tr('自选兑换缺单独记录，未纳入抽数。|自選兌換缺獨立紀錄，未納入抽數。|交換は独立した記録がないため回数に含めません。'));
    if(!v?.ceiling||!v.guaranteed)return;
    const choices=[x];
    // Each counter belongs to its own banner type and dated edition.
    const other=(observations.draws||[]).find(y=>y.type!==x.type&&y.targets?.guaranteed&&
      y.targets.ceiling&&y.occurrence&&y.starts===x.starts&&x.starts&&y.ends===x.ends);
    if(other)choices.push(other);
    const label=node('label','du-fieldset min-w-0');
    const budget=node('input','du-input w-full min-w-0');
    budget.type='number';budget.inputMode='numeric';budget.min='0';budget.max='1000000';budget.step='1';
    budget.placeholder='0';budget.autocomplete='off';
    label.append(node('span','du-fieldset-legend whitespace-normal',
      tr('可用抽数 · 只在本页试算|可用抽數 · 只在本頁試算|使える回数・このページだけの試算')),budget);
    const comparison=node('div','space-y-2 text-sm');comparison.setAttribute('role','status');
    const recalc=()=>{
      comparison.replaceChildren();
      if(!budget.validity.valid){
        comparison.textContent=tr('请输入 0 至 100 万的整数。|請輸入 0 至 100 萬的整數。|0から100万までの整数で入力してください。');return;
      }
      for(const pool of choices){
        const label=named(pool.targets.high,pool.type===2?'灵子|靈子|霊子':'角色|角色|キャラ');
        const known=Number.isSafeInteger(pool.remaining)&&pool.remaining>=0&&pool.remaining<pool.targets.ceiling;
        const left=pool.targets.ceiling-(known?pool.remaining:0);
        const missing=Math.max(0,left-(budget.valueAsNumber||0));
        const caption=label+' · '+tr(known?'按已核累计|按已核累計|確認済み累計から':'累计未知，从零试算|累計未知，從零試算|累計不明のため0から試算')+
          ' · '+num(left)+tr(' 抽| 抽| 回')+' · '+tr('缺口 |缺口 |不足 ')+num(missing);
        comparison.append(node('p','break-words',caption));
      }
    };
    budget.oninput=recalc;detail.append(label,comparison);recalc();
    put(tr('按记录当时的规则上限分开试算。角色和灵子不共用累计，未扣除后续消费。|按紀錄當時的規則上限分開試算。角色和靈子不共用累計，未扣除後續消費。|記録時点の上限を使う試算です。キャラと霊子の累計は別で、その後の消費は反映しません。'));
  }
  const records=(parent,x,draw)=>{
    const rewards=(draw?x.received:x.rewards)||[];
    const header=draw?'五星去向与配装|五星去向與配裝|★5と装備':'拆封与装备去向|拆封與裝備去向|開封と装備';
    if(draw&&!rewards.length)return;
    const {body:panel,item:box}=section(parent,tr(header));
    panel.classList.add('px-1');
    box.dataset.outcomes=draw?'draw':'memory';
    const tip=s=>panel.append(node('p','text-sm',tr(s)));
    if(draw){
      tip('仅说明本池获得数量，未判断首次拥有或当前持有。模拟可在未拥有时查看。|僅說明本池獲得數量，未判斷首次擁有或目前持有。模擬可在未擁有時查看。|このガチャの入手数です。初入手・現在の所持は未確認です。未所持でも試着できます。');
    }else{
      const recipe=data.recipes?.[x.pool];
      if(recipe?.costs?.length){
        const line=recipe.costs.map(([id,n])=>named(id,'材料|材料|素材')+' × '+num(n)).join(' + ');
        panel.append(node('p','text-sm',tr('配方试算 · |配方試算 · |レシピ試算 · ')+line+' → '+num(recipe.output)+tr(' 箱| 箱| 箱')));
      }
      tip('材料消耗、制作成功与未开库存需独立凭证。拆封不反推这三项。|材料消耗、製作成功與未開庫存需獨立憑證。拆封不反推這三項。|素材消費・製作成功・未開封在庫は別記録が必要です。開封数から逆算しません。');
      if(x.boxes&&x.products){
        panel.append(node('p','text-sm',tr('本批平均产物 · |本批平均產物 · |この一括分の平均 · ')+num(x.products)+' / '+num(x.boxes)+
          ' = '+num(x.products/x.boxes)+tr(' 件 / 箱| 件 / 箱| 個 / 箱')));
      }else tip('缺少独立箱数，只统计产物，不计算每箱产量。|缺少獨立箱數，只統計產物，不計算每箱產量。|箱数未確認のため報酬数のみ表示します。');
      if(x.target){
        const {id,hits,first:initial,longest,tail}=x.target;
        const target=node('p','text-sm break-words',tr('预选命中 · |預選命中 · |事前目標 · ')+
          named(id,'目标|目標|目標')+' · '+num(hits)+' / '+num(x.products));
        target.dataset.targetHistory='';
        panel.append(target);
        if(tail){
          const unit=x.hitBoxes!==undefined?' 箱':tr(' 件| 件| 個');
          const result=(label,range)=>range?first(label,range)+unit:null;
          const fields=[initial?result('首次获得目标|首次獲得目標|目標の初回獲得',initial):
            tr('当日尚未获得目标|當日尚未獲得目標|当日は目標未獲得'),
            result('已结束的最长未中|已結束的最長未中|確定した最長未獲得',longest),
            result('当前连续未中|目前連續未中|継続中の未獲得',tail)];
          panel.append(node('p','text-sm break-words',fields.filter(Boolean).join(' · ')));
          tip('仅按当天同箱记录复盘预选目标。顺序不明时显示范围。公榜另计高稀有。|僅按當天同箱紀錄複盤預選目標。順序不明時顯示範圍。公榜另計高稀有。|同日・同じ箱の事前目標を集計。順序不明なら範囲を表示します。公開順位は高レアが対象です。');
        }
      }
      if(x.duplicates>0)panel.append(node('p','text-sm',tr('同批同名重复 |同批同名重複 |同じアイテムの重複 ')+num(x.duplicates)+
        tr(' 件。未核实转化条件，不折算资源。| 件。未核實轉化條件，不折算資源。| 個。変換条件が不明のため資源換算はしません。')));
      tip('下列适配仅指推荐。面板中有同名装备，也不能确定来自这次拆封。|下列適配僅指推薦。面板中有同名裝備，也不能確定來自這次拆封。|以下は推奨例です。同名の装備でも今回の入手品とは限りません。');
    }
    const list=node('ul','du-list min-w-0');
    for(const r of rewards){
      const line=node('li','du-list-row flex flex-col gap-2 min-w-0 px-0');
      const title=named(r.id,'产物|產物|アイテム')+' × '+num(r.n);
      const nav=node('div','flex flex-wrap gap-2 min-w-0 items-center');
      const atlas=(book,id,value)=>{
        const link=gameLink(data,book,id,value);
        link.target='_blank';link.rel='noopener noreferrer';nav.append(link);
      };
      if(r.book)atlas(r.book,r.id,title);
      else nav.append(node('span','text-sm break-words',title));
      const ids=r.book==='hero'?[r.id]:(x.fits?.find(v=>v.id===r.id)?.uses||[]).map(v=>v[0]);
      if(r.book==='hero'){
        nav.append(jump('E',r.id,'模拟配装|模擬配裝|装備シミュレーション','#try-build'),
          jump('E',r.id,'同角色作品|同角色作品|同キャラの記録','#showcase'));
      }else for(const id of ids)nav.append(jump('E',id,named(id,'角色|角色|キャラ')+tr(' · 试搭| · 試搭| ・試着'),'#try-build'));
      for(const {snapshot:p,slot} of panels?.saved||[]){
        const same=p.soul?.[0]===r.id||p.gear?.some(g=>g?.[0]===r.id);
        if(!same&&!ids.includes(p.hero))continue;
        const selection=(slot?'B':'A')+' · '+named(p.hero,'角色|角色|キャラ')+
          (same?tr(' · 装备同名| · 裝備同名| ・同名装備'):tr(' · 我的配装| · 我的配裝| ・自分の装備'));
        nav.append(action(selection,()=>{
          const target=panelHost?.querySelector('[data-build-select="'+slot+'"]');
          if(!target)return;
          target.click();target.focus({preventScroll:true});target.scrollIntoView({block:'center'});
        },'du-btn du-btn-sm du-btn-soft min-h-9 h-auto whitespace-normal'));
      }
      line.append(nav);list.append(line);
    }
    panel.append(list);
  };
  const entry=(title,items,make)=>{
    if(!items?.length)return;
    const sub=section(body,tr(title)+' · '+items.length);
    sub.body.classList.add('px-0');
    const list=node('ul','du-list not-prose');
    for(const x of items.slice().sort((a,b)=>(b.to||b.day||'').localeCompare(a.to||a.day||''))) {
      const [name,values]=make(x);
      const line=node('li','du-list-row px-0');
      const desc=node('div','du-list-col-grow col-span-full');
      desc.append(node('strong','',name),node('div','text-sm break-words',values.filter(Boolean).join(' · ')));
      if(title===groups.A&&[1,2].includes(x.type))goalsForPool(desc,x);
      if(title===groups.A||title===groups.D)records(desc,x,title===groups.A);
      if(title===groups.D&&data.recipes?.[x.pool]&&x.paired!==false&&x.boxes>0&&x.boxes<=100000) {
        const showBatch=named(x.pool,'箱')+' × '+num(x.boxes);
        const tryIt=action(tr('按拆封数量试算备料|按拆封數量試算備料|開封数で素材を試算'),()=>{
          plan.replaceChildren();
          const back=action(tr('回到这次拆封|回到這次拆封|この開封記録に戻る'),()=>{
            plan.replaceChildren();
            tryIt.focus({preventScroll:true});
            tryIt.scrollIntoView({block:'center'});
          },'du-btn du-btn-soft du-btn-sm');
          const header=node('div','flex items-center justify-between flex-wrap gap-2');
          header.append(node('strong','text-sm',x.day+' · '+showBatch),back);
          plan.append(header);
          const details=planner(plan,data,x.pool,x.boxes);
          if(details){
            details.open=true;
            details.querySelector('summary').focus({preventScroll:true});
            plan.scrollIntoView({block:'start'});
          }
        },'du-btn du-btn-soft du-btn-sm mt-2');
        desc.append(tryIt);
      }
      line.append(desc);list.append(line);
    }
    sub.body.append(list);
  };
  const note=(title,val)=>val===undefined?null:tr(title)+' '+num(val);
  const first=(title,r)=>r?tr(title)+' '+(r[0]===r[1]?num(r[0]):num(r[0])+'–'+num(r[1])):null;
  const named=(id,title)=>labels[id]||tr(title)+' '+id;
  body.append(node('p','text-sm',tr('仅自己可见。每类最多显示最近 45 组。区间表示同批记录无法再区分先后。|僅自己可見。每類最多顯示最近 45 組。區間表示同批無法區分先後。|本人のみ表示。各項目直近45件まで。範囲は同じ一括記録内で順序不明です。')));
  entry(groups.A,observations.draws,x=>[data.pools?.[x.occurrence]||named(x.pool,'卡池|卡池|ガチャ')+' · '+x.from+(x.from===x.to?'':' – '+x.to),
    [note('抽数|抽數|回数',x.n),note('出金|出金|最高レア',x.gold),
      x.first&&named(x.item,'产物|產物|アイテム'),note('本池首次出金|本池首次出金|初回',x.first),
      note('继承抽数|繼承抽數|引継ぎ',x.carry),note('完整间隔|完整間隔|全区間',x.gap),
      note('距上次出金|距上次出金|前回から',x.remaining),
      tr(({schedule:'池期待核对|池期待核對|開催期間の確認待ち',rarity:'稀有度不全|稀有度不全|レア度不明あり',
        waiting:'尚未出金|尚未出金|最高レア未獲得',partial:'继承或首次记录不全|繼承或首次記錄不全|引継ぎまたは初回記録が不明'})[x.status]||'')]]);
  entry('野外与孵化|野外與孵化|野外と孵化',observations.pets,x=>[x.day,[
    note('捕捉|捕捉|捕獲',x.n),note('其中特殊|其中特殊|うち特殊',x.rare),note('特殊种类|特殊種類|特殊の種類',x.types),
    note('击败|擊敗|討伐',x.defeated),note('首轮发现|首輪發現|初回発見',x.initial),note('再刷|再刷|再出現',x.renewed),
    note('孵化|孵化|孵化',x.hatched),...(x.bounds||[]).map(row=>named(row.target,'奇波|奇波|キボ')+
      ' · '+first('首次孵出|首次孵出|初回孵化',row.first))]]);
  entry(groups.D,observations.memory,x=>[x.day+' · '+named(x.pool,'箱'),[note('产物件数|產物件數|報酬数',x.products??x.n),
    note('确认开箱数|確認開箱數|確認済みの箱数',x.boxes),
    x.productRate!==undefined&&tr('高稀有件数占比|高稀有件數占比|高レアの個数割合')+' '+pct(lang,x.productRate),
    x.boxRate!==undefined?tr('命中箱数 / 已开箱数|命中箱數 / 已開箱數|当たり箱 / 開封数')+' '+x.hitBoxes+' / '+x.boxes:
      tr('无法逐箱确认命中|無法逐箱確認命中|各箱の当落不明'),
    note('已知稀有度|已知稀有度|レア度判明',x.read),note('高稀有|高稀有|高レア',x.high),
    note('获得种类|獲得種類|種類',x.count),first('首次获得高稀有|首次獲得高稀有|高レア初回',x.first),
    note('当前连续未出高稀有|目前連續未出高稀有|高レア未獲得の継続数',x.tail),
    ...(x.fits||[]).map(f=>named(f.id,'产物|產物|アイテム')+' × '+f.n+' → '+
      f.uses.map(([id])=>named(id,'角色|角色|キャラ')).join('、'))]]);
  entry('预选记录|預選記錄|設定の履歴',observations.targets,x=>[x.day+' · '+tr(groups[x.kind]),
    [x.source&&named(x.source,'来源|來源|種類'),named(x.item,'目标|目標|目標')]]);
}
