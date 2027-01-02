// Lucian UX/UI Prompt by Seokwoooo, MIT. Ports #039, #043, #048, #416.
// Original anchor URLs, fields and native button types always remain in use.
const el=(tag,cls)=>{
  const item=document.createElement(tag);item.className=cls;return item;
};
const reduce=()=>matchMedia('(prefers-reduced-motion: reduce)').matches;
const activeSelector='[aria-pressed="true"],[aria-current]:not([aria-current="false"]),[aria-selected="true"],.du-tab-active,.du-btn-active,.active,.selected,.current';
const strips={
  39:['u039-tabs','u039-pill','u039-tab'],
  43:['u043-pager','u043-ind','u043-pg'],
  48:['u048-tabs','u048-line','u048-tab'],
  416:['u416-tl','u416-th','u416-tab']
};

export function switcher(seg,kind,signal){
  if(seg.hasAttribute('data-lucian-tabs')||seg.querySelector(':scope >input,:scope >form'))return;
  const options=Array.from(seg.children).filter(o=>o.matches('a,button,.page-number,[aria-current],.current'));
  if(options.length<2)return;
  if(kind!==48&&!options.some(o=>o.matches(activeSelector)))kind=48;
  const [group,pill,item]=strips[kind];
  const th=el('span',pill);
  const original=seg.className;
  seg.dataset.lucianTabs=String(kind);
  seg.classList.remove('du-tabs','du-tabs-box','du-tabs-border','flex-wrap','gap-2','gap-1');
  seg.classList.add(group);
  th.setAttribute('aria-hidden','true');
  seg.prepend(th);
  const originalClasses=options.map(o=>o.className);
  options.forEach(o=>{
    o.classList.remove('du-tab','du-btn','du-btn-sm','du-btn-soft','du-btn-ghost','du-btn-primary','category-bar-item');
    o.classList.add(item,'no-styling');
  });
  let at=-1,raf=0;
  const current=()=>options.findIndex(o=>o.matches(activeSelector)&&!o.hidden);
  // Edge can leave a focused tab almost completely outside its scrollport.
  // Use the component's own centering without activating the focused link.
  function reveal(t,instant){
    const x=t.offsetLeft,w=t.offsetWidth,visible=seg.clientWidth;
    if(seg.scrollWidth>visible&&(x<seg.scrollLeft||x+w>seg.scrollLeft+visible))
      seg.scrollTo({left:x-(visible-w)/2,behavior:instant||reduce()?'instant':'smooth'});
  }
  function place(idx,instant=false,scroll=false){
    if(!seg.isConnected||signal.aborted)return;
    cancelAnimationFrame(raf);
    const t=options[idx],old=options[at];
    const dir=idx>at?1:-1;
    at=idx;
    options.forEach((o,j)=>o.classList.toggle('u-active',idx===j));
    th.hidden=!t;
    if(!t)return;
    const w=t.offsetWidth,x=t.offsetLeft;
    if(instant||reduce())th.style.transition='none';
    if(kind===48){
      // #048's elastic underline, measured after fonts and translations load.
      const from=old&&old!==t&&!instant&&!reduce()?old:t;
      const start=performance.now(),ox=from.offsetLeft,ow=from.offsetWidth;
      // Preserve the source underline when a translated group needs a
      // second line. Keep the same easing within the selected row.
      const y=t.offsetTop+t.offsetHeight-seg.clientHeight;
      th.style.bottom=(-y)+'px';
      const run=now=>{
        const step=from===t?1:Math.max(0,Math.min(1,(now-start)/365));
        const p=1-(1-step)**3;
        const l=ox+10+(x-ox)*p;
        const wd=ow+(w-ow)*p-20+Math.sin(p*Math.PI)*26;
        th.style.transform='translateX('+(l-Math.sin(p*Math.PI)*6).toFixed(1)+'px)';
        th.style.width=Math.max(0,wd).toFixed(1)+'px';
        if(step<1)raf=requestAnimationFrame(run);
      };
      run(start);
    }else if(kind===39){
      th.style.setProperty('--x',x+'px');
      th.style.setProperty('--w',w+'px');
    }else{
      if(kind===416){
        th.style.setProperty('--tl',dir>0?'.62s':'.38s');
        th.style.setProperty('--tr',dir>0?'.38s':'.62s');
      }else{
        seg.classList.toggle('go-r',dir>0);seg.classList.toggle('go-l',dir<0);
      }
      th.style.setProperty('--l',x+'px');
      th.style.setProperty('--r',(seg.clientWidth-x-w)+'px');
    }
    if(th.style.transition){void th.offsetWidth;th.style.removeProperty('transition');}
    if(scroll)reveal(t,instant);
  }
  options.forEach((o,i)=>{
    o.addEventListener('click',e=>{
      if(e.button||e.metaKey||e.altKey||e.shiftKey||e.ctrlKey||o.getAttribute('aria-disabled')==='true')return;
      if(o.tagName==='A'&&!o.matches('[download]'))place(i,false,true);
      else queueMicrotask(()=>place(current(),false,true));
    },{signal});
    o.addEventListener('focus',()=>{
      if(o.matches(':focus-visible'))reveal(o,true);
    },{signal});
    o.addEventListener('keydown',e=>{
      const d=e.key==='ArrowRight'?1:e.key==='ArrowLeft'?-1:0;
      if(!d&&e.key!=='Home'&&e.key!=='End')return;
      const list=options.filter(v=>!v.matches('[disabled],[hidden],[aria-disabled=true]')&&v.tabIndex>=0);
      if(!list.length)return;
      const idx=d?(list.indexOf(o)+d+list.length)%list.length:e.key==='Home'?0:list.length-1;
      e.preventDefault();list[idx].focus();
    },{signal});
    o.addEventListener('pointerenter',e=>{
      if(kind===48&&e.pointerType==='mouse'&&i!==at)place(i);
    },{signal});
  });
  const reset=()=>{if(at!==current())place(current());};
  seg.addEventListener('pointerleave',reset,{signal});
  seg.addEventListener('focusout',reset,{signal});
  const observer=new MutationObserver(changes=>{
    if(changes.every(x=>x.attributeName==='class'&&x.target.classList.contains('active')===x.oldValue?.split(/\s+/).includes('active')))return;
    if(current()!==at)place(current(),false,true);
  });
  for(const o of options)observer.observe(o,{attributes:true,attributeOldValue:true,attributeFilter:['aria-current','aria-selected','aria-pressed','hidden',...(seg.classList.contains('filter-tabs')?['class']:[])]});
  const size=new ResizeObserver(()=>{
    const focused=options.find(o=>o.matches(':focus-visible'));
    place(current(),true,!focused);
    if(focused)reveal(focused,true);
  });
  size.observe(seg);options.forEach(o=>size.observe(o));
  place(current(),true,true);
  signal.addEventListener('abort',()=>{
    size.disconnect();observer.disconnect();cancelAnimationFrame(raf);
    th.remove();seg.className=original;delete seg.dataset.lucianTabs;
    options.forEach((o,i)=>{o.className=originalClasses[i];});
  },{once:true});
}

// #433. Native inputs remain focusable, visible to accessibility services,
// and participate in labels, form reset, FormData and browser autofill.
function check(field) {
  if(field.matches('.trait-tabs>input')||field.closest('.u433-slot')||field.hidden||field.matches('.hidden,[aria-hidden=true]'))return;
  const label=field.closest('label');
  if(!label&&!field.matches(':is(.du-checkbox,.du-toggle,.du-radio)'))return;
  const slot=el('span','u433-slot u433-row');
  const style=field.type==='radio'?'rd':field.matches('.du-toggle,[role=switch]')?'sw':'cb';
  const mark=el('span','u433-'+style);
  mark.setAttribute('aria-hidden','true');
  if(style==='cb')mark.innerHTML='<svg viewBox="0 0 24 24"><path d="m5.5 12.5 4 4 9-9.5"/></svg>';
  label?.classList.add('u433-row');
  field.classList.add('u433-in');
  field.before(slot);
  slot.append(field,mark);
}

// Keep the exact #004 and #005 marks. Never animate a synthetic progress
// percentage or acknowledgement: a save can fail or be cancelled.
const download='<span class="u004-arw" aria-hidden="true"><svg viewBox="0 0 24 24"><g class="u004-a"><path d="M12 4.5v11M7 11l5 5 5-5"/></g><path d="M5 19.5h14"/></svg></span>';
const plane='<svg class="u005-pl" viewBox="0 0 28 24" aria-hidden="true"><path d="M1 3 27 12 10 13Z" fill="currentColor"/><path d="M10 13 27 12 6 22Z" fill="currentColor" opacity=".82"/><path d="M10 13 27 12 12.5 17Z" fill="currentColor" opacity=".64"/></svg>';
function button(o){
  if(o.closest('[data-lucian-tabs],.u044,.u060,.u389,.u008-box')||o.matches('.u227-th,[data-group],.du-tab,[data-issue-kind]'))return;
  if(o.matches('[download],[data-export],[data-download],[data-save]')){
    o.classList.add('u004-btn');
    if(!o.querySelector('svg,img'))o.insertAdjacentHTML('afterbegin',download);
  }else if(o.matches('[data-redeem],[data-publish],[data-send]')){
    o.classList.add('u005-btn');
    if(!o.querySelector('svg,img'))o.insertAdjacentHTML('beforeend',plane);
  }
  if(!o.matches('.du-btn-primary,.du-btn-soft,[type=submit],.u004-btn,.u005-btn')||o.matches('input'))return;
  o.classList.add('u002-btn');
  if(o.querySelector('.u002-fill'))return;
  const fill=el('span','u002-fill');fill.setAttribute('aria-hidden','true');o.prepend(fill);
}

function elements(scope,selector,fn){
  if(scope.matches(selector))fn(scope);
  for(const child of scope.querySelectorAll(selector))fn(child);
}
function decorate(scope){
  elements(scope,'input[type=checkbox],input[type=radio]',check);
  elements(scope,'input:not([type=hidden],[type=file],[type=checkbox],[type=radio],[type=submit],[type=button],[type=range],[type=reset],[type=color]),select,textarea',f=>f.classList.add('u434-f'));
  elements(scope,'.du-btn,a[download],button[type=submit]',button);
  elements(scope,'details:not(.u424-it)',node=>{
    if(node.closest('.u044,.u060')||node.dataset.compare!==undefined)return;
    const q=node.querySelector(':scope>summary');
    if(!q)return;
    node.classList.remove('du-collapse','du-collapse-arrow','bg-base-200');
    node.classList.add('u424-it');
    q.classList.remove('du-collapse-title');
    q.classList.add('u424-q');
    const pane=node.querySelector(':scope>.du-collapse-content');
    if(pane){pane.classList.remove('du-collapse-content');pane.classList.add('u424-body');}
    const marker=el('i','u424-pm');
    marker.setAttribute('aria-hidden','true');q.append(marker);
  });
}

function tableHints(root,signal){
  const desc=({'zh-TW':'左右滑動查看更多欄位','ja-JP':'横にスクロールして続きを表示'})[root.lang]||'左右滑动查看更多列';
  const boxes=new Map();
  const ro=new ResizeObserver(entries=>{
    for(const {target} of entries){
      const box=target.closest('[data-slot=table-container]');
      const hint=boxes.get(box);
      if(hint)hint.hidden=box.scrollWidth<=box.clientWidth+2;
    }
  });
  for(const box of root.querySelectorAll('[data-slot=table-container]')){
    const table=box.querySelector('table');
    if(!table)continue;
    const label=el('div','table-hint');label.hidden=true;
    label.textContent='↔ '+desc;box.before(label);
    boxes.set(box,label);
    if(table.tHead?.rows[0]?.cells.length>=5&&!table.querySelector('[colspan],[rowspan]')&&
      [...table.rows].every(row=>(row.cells[0]?.textContent.length||0)<=10))box.dataset.pinColumn='';
    if(table.tHead?.rows.length===1){
      const rows=[...table.tBodies].flatMap(body=>Array.from(body.rows));
      const cols=Array.from(table.tHead.rows[0].cells);
      if(rows.length&&rows.every(r=>r.cells.length===cols.length)){
        cols.forEach((head,i)=>{
          const cells=rows.map(r=>r.cells[i]);
          if(cells.every(c=>/^(?:[+-]?[\d,.]+\s*(?:[%％]|只|隻|次|抽|人|份|枚|匹|回)?|[—–-])$/.test(c.textContent.trim()))){
            head.classList.add('numeric');cells.forEach(c=>c.classList.add('numeric'));
          }
        });
      }
    }
    ro.observe(box);ro.observe(table);
  }
  signal.addEventListener('abort',()=>{ro.disconnect();for(const h of boxes.values())h.remove();},{once:true});
}
export function controls(root,signal){
  // Buttons for one function use the same motion, whichever route owns them.
  for(const [kind,selector] of [
    [416,'.segment.realms,[data-realms],.map-title>div'],
    [39,'[data-draw-switch]>nav,.segment.language,[data-languages],.atlas-locale [role=group]'],
    [43,'.pagination,.pager:not(:has(.pagination))'],
    [48,'.segment:not(.period),.du-tabs,.press-tabs,.map-floors,[data-strip]']
  ])for(const group of root.querySelectorAll(selector))switcher(group,kind,signal);
  tableHints(root,signal);
  decorate(root);
  // Only visit newly mounted controls, never text nodes or input values.
  const selector='input,select,textarea,details,.du-btn,[download],button[type=submit]';
  const mutations=new MutationObserver(changes=>{
    const nodes=new Set();
    for(const change of changes){
      if(change.target.matches?.('.u002-btn')&&!change.target.querySelector('.u002-fill'))nodes.add(change.target);
      for(const node of change.addedNodes){
        if(node.nodeType===1&&node.isConnected&&(node.matches(selector)||node.querySelector(selector)))nodes.add(node);
      }
    }
    for(const node of nodes)decorate(node);
  });
  mutations.observe(root,{subtree:true,childList:true});
  signal.addEventListener('abort',()=>mutations.disconnect(),{once:true});
  const press=(e,on)=>e.target.closest('.u433-row')?.classList.toggle('is-press',on);
  root.addEventListener('pointerdown',e=>press(e,true),{signal});
  for(const type of ['pointerup','pointerout','pointercancel'])root.addEventListener(type,e=>press(e,false),{signal});
  for(const type of ['keydown','keyup'])root.addEventListener(type,e=>{if(e.key===' ')press(e,type==='keydown');},{signal});
  root.addEventListener('click',e=>{
    const submit=e.target.closest('.u005-btn');
    if(submit){submit.classList.add('fly');setTimeout(()=>submit.classList.remove('fly'),310);}
  },{signal});
  const tracking='.u002-btn,.u228-c,.u425-cd';
  root.addEventListener('pointermove',e=>{
    if(e.pointerType==='touch'||reduce())return;
    const m=e.target.closest(tracking);
    if(!m)return;
    const r=m.getBoundingClientRect(),x=e.clientX-r.left,y=e.clientY-r.top;
    if(m.matches('.u002-btn')){
      const dx=x-r.width/2,dy=y-r.height/2;
      const f=Math.max(0,1-Math.hypot(dx,dy)/(Math.max(r.width,r.height)*.7));
      m.style.translate=(dx*.12*f).toFixed(1)+'px '+(dy*.22*f).toFixed(1)+'px';
      m.style.setProperty('--x',x+'px');m.style.setProperty('--y',y+'px');
    }else if(m.matches('.u425-cd')){
      m.style.setProperty('--mx',x+'px');m.style.setProperty('--my',y+'px');
    }else{
      m.style.setProperty('--cx',x+'px');m.style.setProperty('--cy',y+'px');m.style.setProperty('--o','1');
    }
  },{signal,passive:true});
  root.addEventListener('pointerout',e=>{
    const m=e.target.closest(tracking);
    if(!m||(e.relatedTarget instanceof Node&&m.contains(e.relatedTarget)))return;
    m.style.removeProperty('translate');m.style.setProperty('--o','0');
  },{signal,passive:true});
}
