import {t,number} from './ranking/catalog.mjs';

// One shared calculation for the public calculator and the personal record.
// Inputs never become report fields or URL parameters. Recipes may change.
export function supplies(recipe,quantity,owned={}) {
  if(!recipe||!Number.isInteger(quantity)||quantity<1||quantity>100000)return null;
  const batches=Math.ceil(quantity/recipe.output);
  const items=[];
  let available=Infinity;
  for(const [id,cost] of recipe.costs) {
    const have=owned[id]??0;
    if(!Number.isInteger(have)||have<0||have>1000000000)return null;
    const need=batches*cost;
    items.push({id,need,missing:Math.max(0,need-have)});
    available=Math.min(available,Math.floor(have/cost));
  }
  return {items,available:available*recipe.output,output:batches*recipe.output,seconds:batches*recipe.seconds};
}

// First render and the interactive planner use the same verified recipes.
// Keep dimensions separate: ingredients aren't convertible currencies.
export function recipeReference($,{lang,region,recipes,labels,pool}) {
  const tr=v=>t(lang,v),fmt=n=>number(lang,n);
  const root=$('<div class="not-prose space-y-3 my-3" data-recipe-reference></div>');
  const link=(id,title)=>$('<a class="du-link du-link-hover"></a>').attr('href',
    '/atlas?'+new URLSearchParams({region,lang,edition:lang,book:'item',entry:id})+'#entries').text(title);
  const title=id=>labels[id]||'#'+id;
  const rows=Object.entries(recipes||{}).filter(([id])=>!pool||String(pool)===id);
  if(!rows.length)return root.append($('<p role="status"></p>').text(
    tr('所选箱子的配方待核实。|所選箱子的配方待核實。|選択した箱のレシピを確認中です。')));
  root.append($('<strong></strong>').text(tr('每次制作的固定用料与产量|每次製作的固定用料與產量|製作1回あたりの必要素材・個数')));
  const list=$('<ul class="du-list"></ul>');
  for(const [id,r] of rows){
    const row=$('<li class="du-list-row"></li>').attr('data-recipe',id);
    const item=$('<div class="col-span-full min-w-0 space-y-1"></div>');
    item.append(link(id,title(id)+' × '+fmt(r.output)),' · '+fmt(r.seconds)+tr(' 秒| 秒| 秒'));
    const pieces=$('<div class="text-sm flex flex-wrap gap-x-3 gap-y-1"></div>');
    for(const [part,n] of r.costs)pieces.append(link(part,title(part)+' × '+fmt(n)));
    item.append(pieces);
    list.append(row.append(item));
  }
  return root.append(list);
}

function el(tag,cls='',text=''){
  const n=document.createElement(tag);n.className=cls;n.textContent=text;return n;
}

export function planner(mount,{lang,region,labels,recipes},pool=0,qty=1) {
  const ids=Object.keys(recipes||{}).map(Number);
  if(!ids.length)return;
  const tr=s=>t(lang,s),fmt=v=>number(lang,v);
  const show=id=>labels[id]||'#'+id;
  const details=el('details','not-prose du-collapse du-collapse-arrow bg-brand-soft my-3 min-w-0 scroll-mt-28');
  details.dataset.planner='';
  const title=el('summary','du-collapse-title font-semibold cursor-pointer',tr('制作记忆箱需要哪些材料？|製作記憶箱需要哪些材料？|記憶箱の製作に必要な素材'));
  const body=el('div','du-collapse-content min-w-0 space-y-3');
  const intro=el('p','text-sm',tr('按当前配方试算。拆封记录不代表实际制作或消耗，填写的库存仅用于本页。|按目前配方試算。拆封紀錄不代表實際製作或消耗，填寫的庫存只用於本頁。|現行レシピで試算します。開封数は実際の製作数や消費量を示しません。在庫はこのページ内でのみ使用します。'));
  const inputs=el('div','flex flex-wrap gap-3 items-end min-w-0');
  const fields=el('fieldset','du-fieldset min-w-0');
  const output=el('div','space-y-2');output.setAttribute('aria-live','polite');
  const label=(name,input)=>{
    const label=el('label','du-fieldset grow basis-40 min-w-0');
    label.append(el('span','du-fieldset-legend',name),input);return label;
  };
  const amount=(min,max,value)=>{
    const x=el('input','du-input w-full min-w-0');
    x.type='number';x.inputMode='numeric';x.min=min;x.max=max;x.step='1';x.value=value;x.required=true;x.autocomplete='off';
    return x;
  };
  const boxes=el('select','du-select w-full min-w-0 pe-8');
  for(const id of ids)boxes.add(new Option(show(id),String(id)));
  if(ids.includes(pool))boxes.value=String(pool);
  const quantity=amount(1,100000,qty);quantity.dataset.quantity='';
  const reference=el('a','du-btn du-btn-sm du-btn-soft no-styling',tr('查看制作配方|查看製作配方|製作レシピ'));
  const params={region,lang,edition:lang};
  const shared=el('a','du-btn du-btn-sm du-btn-soft no-styling',tr('多项共用库存|多項共用庫存|在庫を共有'));
  inputs.append(label(tr('记忆种类|記憶種類|記憶の種類'),boxes),label(tr('计划制作数量|計畫製作數量|製作予定数'),quantity));
  const stocks=new Map();
  const duration=seconds=>[[3600,'小时|小時|時間'],[60,'分|分|分'],[1,'秒|秒|秒']]
    .map(([div,unit])=>{const v=Math.floor(seconds/div);seconds%=div;return v?fmt(v)+tr(unit):'';}).join('');
  const update=()=>{
    const recipe=recipes[boxes.value];
    const owned=Object.fromEntries(recipe.costs.map(([id])=>[id,stocks.get(id).valueAsNumber]));
    const result=supplies(recipe,quantity.valueAsNumber,owned);
    output.replaceChildren();
    shared.hidden=!result;
    if(result)shared.href='/atlas?'+new URLSearchParams({...params,book:'tools',calc:'make',recipe:boxes.value,quantity:quantity.value})+'#supplies';
    if(!result){
      output.append(el('p','text-sm',tr('计划数量填 1 到 100,000 的整数，库存填非负整数。|計畫數量填 1 到 100,000 的整數，庫存填非負整數。|予定数は1～100,000、在庫は0以上の整数で入力してください。')));
      return;
    }
    const recap=el('div','flex flex-wrap gap-x-3 gap-y-1 font-medium tabular-nums');
    const unit=tr(' 箱| 箱| 箱');
    recap.append(el('span','',tr('可制作 |可製作 |製作可能 ')+fmt(result.available)+unit),
      el('span','',tr('计划 |計畫 |予定 ')+fmt(result.output)+unit),
      el('span','',tr('基础耗时 |基礎耗時 |基本時間 ')+duration(result.seconds)));
    output.append(recap);
    const list=el('ul','du-list');
    for(const {id,need,missing} of result.items) {
      const row=el('li','du-list-row items-center');
      const link=el('a','du-list-col-grow col-span-2 min-w-0 break-words',show(id));
      link.href='/atlas?'+new URLSearchParams({...params,book:'item',entry:id})+'#entries';
      const state=el('span','text-end text-sm',tr('需要 |需要 |必要 ')+fmt(need)+(missing?
        tr(' · 缺 | · 缺 | · 不足 ')+fmt(missing):tr(' · 已备齐| · 已備齊| · 準備済み')));
      row.append(link,state);list.append(row);
    }
    output.append(list);
  };
  const switchBox=()=>{
    fields.replaceChildren(el('legend','du-fieldset-legend',tr('已有的材料|已有的材料|所持数')));
    const counts=el('div','grid grid-cols-1 sm:grid-cols-3 gap-2');
    for(const [id] of recipes[boxes.value].costs) {
      if(!stocks.has(id)){
        const count=amount(0,1000000000,0);count.dataset.stock=String(id);
        count.oninput=update;stocks.set(id,count);
      }
      counts.append(label(show(id),stocks.get(id)));
    }
    fields.append(counts);
    reference.href='/atlas?'+new URLSearchParams({...params,book:'life',list:'make',entry:boxes.value})+'#entries';
    update();
  };
  boxes.onchange=switchBox;quantity.oninput=update;
  switchBox();
  const links=el('div','flex flex-wrap gap-2');
  links.append(reference,shared);
  body.append(intro,inputs,fields,output,links);
  details.append(title,body);mount.append(details);
  return details;
}
