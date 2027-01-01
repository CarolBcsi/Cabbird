// The queue uses daisyUI Collapse, List, Fieldset and Alert. Stock and
// ordering changes never use a URL, an API or the player's game profile.
import {node,action} from './ranking/private-tools.mjs';
import {number,t} from './ranking/catalog.mjs';
import {check,reserve,reorder} from './supply-engine.mjs';

export {itinerary} from './itinerary.mjs';

export function supplies(root){
  const form=root.querySelector('form.life-form');
  const slot=form?.querySelector('[data-supply-plan]');
  if(!slot||root.querySelector('[data-supply-queue]'))return;
  const current=JSON.parse(slot.dataset.supplyPlan),region=form.elements.region.value;
  const lang=root.lang,fmt=v=>number(lang,v),tr=v=>t(lang,v);
  const key=['kibo','craft',region,current.edition,current.version].join(':');
  const empty=()=>({queue:[],inventory:{}});
  let state=empty(),saved=true,dropped=null;
  try{
    const stored=JSON.parse(sessionStorage.getItem(key)||'null');
    if(stored&&stored.queue.every(x=>x.version===current.version&&x.edition===current.edition)){
      reserve(stored.queue,stored.inventory);
      state=stored;
    }
  }catch{}
  const {queue,inventory}=state;
  const draft=()=>({...current,quantity:form.elements.quantity.valueAsNumber});
  const changes=()=>Boolean(form.elements.deep?.checked)!==current.deep||
    Boolean(form.elements.directed?.checked)!==current.directed||
    current.choices.some((selected,j)=>selected!==Number(form.elements['opt'+(j+1)]?.value||0));
  const link=(entry)=>{
    const q=new URLSearchParams({region,lang,book:'tools',calc:'make',edition:form.elements.edition?.value||lang,
      recipe:entry.id,method:entry.method,quantity:entry.quantity});
    if(entry.deep)q.set('deep','1');
    if(entry.directed)q.set('directed','1');
    entry.choices.forEach((v,i)=>{if(v)q.set('opt'+(i+1),v)});
    return '/atlas?'+q+'#estimate';
  };
  const title=tr('共用库存 · 按顺序备料|共用庫存 · 按順序備料|在庫を共有・順に準備');
  const wrap=node('details','not-prose du-collapse du-collapse-arrow bg-brand-soft my-3 scroll-mt-28 min-w-0');
  wrap.id='supplies';wrap.dataset.supplyQueue='';
  const head=node('summary','du-collapse-title font-semibold cursor-pointer');
  const body=node('div','du-collapse-content min-w-0 space-y-3');
  const status=node('p','text-sm');status.setAttribute('role','status');
  const entries=node('ol','du-list bg-base-100 rounded-box min-w-0');
  const stocks=node('fieldset','du-fieldset min-w-0');
  const note=node('p','text-sm',tr('先预留排在前面的材料，再计算后面的缺口。可拖动或按按钮调序。只存在本标签页，不会修改背包。|先預留排在前面的材料，再計算後面的缺口。可拖曳或按按鈕調序。只存在此分頁，不會修改背包。|上から素材を確保します。ドラッグまたはボタンで順番を変更できます。このタブの計算のみで、ゲーム内の在庫は変更しません。'));
  const reset=action(tr('清空计划与库存|清空計畫與庫存|計画と在庫を消去'),()=>{
    queue.length=0;
    for(const k in inventory)delete inventory[k];
    status.textContent='';update();add.focus();
  },'du-btn du-btn-ghost du-btn-sm');
  const add=action('',()=>{
    if(changes()){
      status.textContent=tr('选材或拆分已更改，请先按“更新用量”。|選材或拆分已更改，請先按「更新用量」。|素材や分解条件が変わりました。先に「再計算」を押してください。');
      return;
    }
    const entry=draft();
    if(!form.elements.quantity.reportValidity()||!check(entry)){
      status.textContent=tr('请检查制作数量与材料。|請檢查製作數量與材料。|製作数と素材を確認してください。');
      return;
    }
    if(queue.length>=24){
      status.textContent=tr('已达 24 项，请先移除一项。|已達 24 項，請先移除一項。|上限は24件です。1件削除してください。');
      return;
    }
    try{reserve([...queue,entry],inventory)}catch{
      status.textContent=tr('拆分过深或数量过大，请减少数量。|拆分過深或數量過大，請減少數量。|分解が深すぎるか数量が多すぎます。減らしてください。');
      return;
    }
    queue.push(entry);
    status.textContent=entry.title+' × '+fmt(entry.quantity)+' · '+tr('已加入|已加入|追加しました');
    update();
  },'du-btn du-btn-primary h-auto py-2 whitespace-normal');
  const setCaption=()=>add.textContent=tr('加入计划|加入計畫|計画に追加')+' · '+current.title+' × '+(form.elements.quantity.value||'—');
  form.elements.quantity.addEventListener('input',setCaption);
  setCaption();
  const select=node('a','du-btn du-btn-ghost no-styling',tr('选其他配方|選其他配方|別のレシピ'));
  const picker=root.querySelector('.life-picker select[name=recipe]');
  if(picker){
    picker.id='next-recipe';select.href='#next-recipe';
    picker.classList.add('scroll-mt-28');
    select.onclick=()=>picker.focus({preventScroll:true});
  }
  const actions=node('div','flex flex-wrap gap-2 items-center');
  const agenda=node('a','du-btn du-btn-ghost no-styling',tr('今天先做什么|今天先做什麼|今日の予定'));
  agenda.href='/atlas?'+new URLSearchParams({region,lang,book:'tools',calc:'routine',edition:form.elements.edition?.value||lang})+'#priorities';
  actions.append(add,select,agenda);
  const live=node('p','text-sm');live.setAttribute('role','status');
  body.append(note,actions,status,stocks,live,entries,reset);
  wrap.append(head,body);
  form.after(wrap);
  const jump=node('a','du-btn du-btn-soft du-btn-sm no-styling',title);
  jump.href='#supplies';
  jump.onclick=()=>{wrap.open=true;head.focus({preventScroll:true})};
  slot.append(jump);
  wrap.open=queue.length>0||location.hash==='#supplies';
  function move(from,to){
    reorder(queue,from,to);
    update(false);
    entries.children[to]?.querySelector('a')?.focus();
  }
  function render(){
    const names=new Map(queue.flatMap(x=>x.names));
    const name=id=>names.get(id)||'#'+id;
    const {jobs}=reserve(queue,inventory);
    entries.replaceChildren();
    head.textContent=title+' · '+queue.length+' / 24';
    live.textContent=queue.length?tr('材料齐全 |材料齊全 |素材が揃った計画 ')+jobs.filter(r=>r.ready).length+' / '+queue.length+
      tr('。开放时间、工位和解锁条件请按本服确认。|。開放時間、工位和解鎖條件請按本服確認。|。開放時期・施設・解放条件はプレイ中のサーバーで確認してください。'):'';
    if(!saved)live.textContent+=' '+tr('保存失败，仅当前页有效。|儲存失敗，僅目前頁面有效。|保存できません。ページを移動すると消えます。');
    reset.hidden=!queue.length&&!Object.keys(inventory).length;
    queue.forEach((entry,i)=>{
      const job=jobs[i],row=node('li','du-list-row min-w-0');
      row.draggable=true;
      row.dataset.goal=entry.id;
      row.ondragstart=e=>{dropped=i;e.dataTransfer.setData('text/plain',String(i+1));};
      row.ondragend=()=>{dropped=null};
      row.ondragover=e=>{if(dropped!==null)e.preventDefault()};
      row.ondrop=e=>{
        if(dropped===null)return;
        e.preventDefault();move(dropped,i);dropped=null;
      };
      const col=node('div','du-list-col-grow col-span-full min-w-0 break-words space-y-1');
      const recipe=node('a','du-link du-link-hover font-medium',(i+1)+'. '+entry.title+' × '+fmt(entry.quantity));
      recipe.href=link(entry);
      const summary=node('p','text-sm',fmt(job.batches)+tr(' 批 · | 批 · | 回 · ')+
        tr(job.ready?'材料齐全|材料齊全|準備済み':'待备料|待備料|素材不足'));
      col.append(recipe,summary);
      for(const part of job.lines){
        const text=[name(part.id)+' × '+fmt(part.requested)];
        if(part.used)text.push(tr('预留 |預留 |確保 ')+fmt(part.used));
        if(part.reused)text.push(tr('利用余料 |利用餘料 |余りを使用 ')+fmt(part.reused));
        if(part.crafts)text.push(tr('制作批数 |製作批數 |製作回数 ')+fmt(part.crafts));
        if(part.short)text.push(tr('还差 |還差 |不足 ')+fmt(part.short));
        const line=node('p',part.short?'font-semibold text-sm':'text-sm',text.join(' · '));
        line.dataset.need=part.id;line.dataset.short=part.short;
        col.append(line);
      }
      const controls=node('div','flex flex-wrap gap-1');
      const button=(label,fn,kind,disabled=false)=>{
        const b=action(tr(label),fn,'du-btn du-btn-soft du-btn-sm');
        b.disabled=disabled;b.dataset.move=kind;
        b.setAttribute('aria-label',tr(label)+' '+(i+1)+' · '+entry.title);
        controls.append(b);
      };
      button('上移|上移|上へ',()=>move(i,i-1),'up',!i);
      button('下移|下移|下へ',()=>move(i,i+1),'down',i===queue.length-1);
      button('移除|移除|削除',()=>{
        queue.splice(i,1);update();
        (entries.children[Math.min(i,queue.length-1)]?.querySelector('a')||add).focus();
      },'remove');
      col.append(controls);row.append(col);entries.append(row);
    });
  }
  function update(rebuild=true) {
    try{
      if(!queue.length&&!Object.keys(inventory).length)sessionStorage.removeItem(key);
      else sessionStorage.setItem(key,JSON.stringify(state));
      const active='kibo:craft-active:'+region;
      if(queue.length)sessionStorage.setItem(active,key);
      else if(sessionStorage.getItem(active)===key)sessionStorage.removeItem(active);
      saved=true;
    }catch{saved=false}
    if(rebuild){
      stocks.replaceChildren();
      if(queue.length){
        const grid=node('div','grid grid-cols-1 sm:grid-cols-2 gap-2 min-w-0');
        const labels=new Map(queue.flatMap(x=>x.names));
        for(const [id,title] of labels){
          const label=node('label','du-fieldset min-w-0');
          const field=node('input','du-input w-full min-w-0');
          field.type='number';field.inputMode='numeric';field.step='1';field.min=0;field.max=100000000;
          field.value=inventory[id]||0;field.autocomplete='off';field.dataset.supply=id;
          field.oninput=()=>{
            if(!field.validity.valid){
              entries.replaceChildren();live.textContent=tr('请输入 0 到 1 亿的整数。|請輸入 0 到 1 億的整數。|0〜1億の整数で入力してください。');
              return;
            }
            if(field.valueAsNumber>0)inventory[id]=field.valueAsNumber;
            else delete inventory[id];
            if(!stocks.querySelector(':invalid'))update(false);
          };
          label.append(node('span','du-fieldset-legend whitespace-normal',title),field);
          grid.append(label);
        }
        stocks.append(node('legend','du-fieldset-legend',tr('共用库存|共用庫存|共通在庫')),grid);
      }
    }
    render();
  }
  update();
}
