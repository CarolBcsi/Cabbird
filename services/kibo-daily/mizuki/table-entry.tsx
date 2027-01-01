// Lucian UX/UI Prompt #227 and #317 · MIT License (c) 2026 Seokwoooo
// https://lucianlabs.dev/uxui-prompt/#227 · https://lucianlabs.dev/uxui-prompt/#317
// Retain the native shadcn/ui table and use buttons within <th>. Sort actual
// rows instead of absolutely positioned demos so that reading order follows.
function reorder(rows:HTMLTableRowElement[],body:HTMLTableSectionElement){
  const motion=rows.length<=180&&!matchMedia('(prefers-reduced-motion: reduce)').matches;
  const old=motion?rows.map(row=>row.getBoundingClientRect().top):[];
  body.append(...rows);
  if(!motion)return;
  const offsets=rows.map((row,i)=>old[i]-row.getBoundingClientRect().top);
  rows.forEach((row,i)=>{
    for(const animation of row.getAnimations())if(animation.id==='u317')animation.cancel();
    if(offsets[i])row.animate([{transform:'translateY('+offsets[i]+'px)'},{transform:'translateY(0px)'}],
      {id:'u317',duration:600,easing:'cubic-bezier(.3,1.1,.4,1)'});
  });
}

export function enhance(table: HTMLTableElement,signal:AbortSignal) {
  if (!table.isConnected || signal.aborted || table.tHead?.rows.length!==1 || table.tBodies.length!==1 ||
      table.closest('.heat,[data-order-fixed]')||
      table.querySelector('input,button,select,textarea,details,[colspan],[rowspan],canvas,[aria-sort],[draggable=true]'))return;
  const cols=Array.from(table.tHead.rows[0].cells);
  const rows=Array.from(table.tBodies[0].rows);
  if(rows.length<2||cols.length<2||cols.some(c=>c.tagName!=='TH'||!c.textContent.trim()||c.querySelector('a'))||
    rows.some(r=>r.cells.length!==cols.length))return;
  const locale=table.closest('[lang]')?.getAttribute('lang')||'zh-CN';
  const compare=new Intl.Collator(locale,{numeric:true});
  const data=rows.map(row=>Array.from(row.cells,c=>c.textContent.trim()));
  const missing=/^(?:—|–|-|…|N\/A)?$/i;
  const number=(s:string)=>s.replace(/[,，%％]/g,'').replace(/^([+-]?[\d.]+)\s*([^\d\s./-]+)$/,'$1');
  const arrow='<svg viewBox="0 0 9 9" aria-hidden="true"><path d="M2 3.5l2.5 2.5L7 3.5" fill="none" stroke="currentColor" stroke-width="1.6" stroke-linecap="round" stroke-linejoin="round"/></svg>';
  cols.forEach((col,i)=>{
    const b=document.createElement('button');
    b.type='button';b.className='u227-th';
    const text=document.createElement('span');
    text.append(...col.childNodes);
    b.append(text);b.insertAdjacentHTML('beforeend',arrow);
    col.append(b);col.scope='col';
    b.addEventListener('click',()=>{
      const prev=col.getAttribute('aria-sort');
      for(const head of cols)head.removeAttribute('aria-sort');
      // Third press returns to the published order, including original ties.
      if(prev==='descending'){reorder(rows,table.tBodies[0]);return;}
      const asc=prev!=='ascending';
      col.setAttribute('aria-sort',asc?'ascending':'descending');
      const sorted=rows.map((_,idx)=>idx).sort((a,b)=>{
        const l=data[a][i],r=data[b][i];
        if(missing.test(l)||missing.test(r))return Number(missing.test(l))-Number(missing.test(r));
        const x=number(l),y=number(r);
        const result=x && y && isFinite(Number(x)) && isFinite(Number(y))
          ? Number(x)-Number(y) : compare.compare(l,r);
        return (asc?1:-1)*result;
      });
      reorder(sorted.map(idx=>rows[idx]),table.tBodies[0]);
    },{signal});
    signal.addEventListener('abort',()=>{
      col.removeAttribute('aria-sort');
      b.replaceWith(...text.childNodes);
    },{once:true});
  });
  signal.addEventListener('abort',()=>table.tBodies[0]?.append(...rows),{once:true});
}
