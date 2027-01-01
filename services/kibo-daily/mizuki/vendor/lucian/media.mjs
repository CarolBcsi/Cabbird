// Lucian UX/UI Prompt. MIT (c) 2026 Seokwoooo. See LICENSE.
// Artwork, labels and destinations come from the current server-rendered edition.
const messages={
  'zh-CN':['对比进化前后','进化前','进化后','查看详情','加载中…'],
  'zh-TW':['對比進化前後','進化前','進化後','查看詳情','載入中…'],
  'ja-JP':['進化前後を比較','進化前','進化後','詳しく見る','読み込み中…'],
  'en-US':['Compare evolution','Before','After','Read more','Loading…']
};

/* Lucian UX/UI Prompt #060 · MIT License (c) 2026 Seokwoooo · https://lucianlabs.dev/uxui-prompt/#060 — Day–night compare slider */
function slider(art,names,label,words,signal){
  const root=document.createElement('div');
  root.className='ux u060';
  root.tabIndex=0;
  root.setAttribute('role','slider');
  root.setAttribute('aria-label',label);
  root.setAttribute('aria-valuemin','0');
  root.setAttribute('aria-valuemax','100');
  root.innerHTML='<div class="u060-l u060-day" aria-hidden="true"></div>'+
    '<div class="u060-l u060-night" aria-hidden="true"></div>'+
    '<span class="u060-line" aria-hidden="true"></span>'+
    '<span class="u060-hd" aria-hidden="true"><svg viewBox="0 0 24 24"><path d="M9 6l-5 6 5 6M15 6l5 6-5 6"/></svg></span>'+
    '<span class="u060-tag d" aria-hidden="true"></span><span class="u060-tag n" aria-hidden="true"></span>'+
    '<div class="u060-cap" aria-hidden="true"><em></em></div>';
  const [tagD,tagN]=root.querySelectorAll('.u060-tag');
  const pctEl=root.querySelector('.u060-cap em');
  const rm=matchMedia('(prefers-reduced-motion: reduce)');
  root.querySelector('.u060-day').append(art[0]);
  root.querySelector('.u060-night').append(art[1]);
  tagD.textContent=names[0];
  tagN.textContent=names[1];
  let x=50,raf=0,pointer=null;
  function set(v){
    x=Math.max(0,Math.min(100,v));
    const shown=Math.round(x);
    root.style.setProperty('--x',x.toFixed(2)+'%');
    root.setAttribute('aria-valuenow',String(shown));
    pctEl.textContent=words[1]+' '+shown+'% · '+words[2]+' '+(100-shown)+'%';
    root.setAttribute('aria-valuetext',pctEl.textContent);
    tagD.classList.toggle('fade',x<30);
    tagN.classList.toggle('fade',x>70);
  }
  function glide(to){
    cancelAnimationFrame(raf);
    to=Math.max(0,Math.min(100,to));
    if(rm.matches){set(to);return;}
    let v=0;
    function step(){
      if(signal.aborted||!root.isConnected)return;
      v+=(to-x)*.14-v*.38;
      set(x+v);
      if(Math.abs(to-x)>.05||Math.abs(v)>.05)raf=requestAnimationFrame(step);
      else set(to);
    }
    step();
  }
  function pctAt(e){
    const r=root.getBoundingClientRect();
    return (e.clientX-r.left)/r.width*100;
  }
  root.addEventListener('pointerdown',e=>{
    if(e.button!==0||!e.isPrimary)return;
    pointer=e.pointerId;
    root.setPointerCapture(pointer);
    root.classList.add('drag');
    glide(pctAt(e));
  },{signal});
  root.addEventListener('pointermove',e=>{
    if(e.pointerId!==pointer)return;
    cancelAnimationFrame(raf);
    set(pctAt(e));
  },{signal});
  function up(e){
    if(e.pointerId!==pointer)return;
    pointer=null;
    root.classList.remove('drag');
  }
  for(const event of ['pointerup','pointercancel','lostpointercapture'])root.addEventListener(event,up,{signal});
  root.addEventListener('dblclick',()=>glide(50),{signal});
  root.addEventListener('keydown',e=>{
    const d=e.key==='ArrowRight'?5:e.key==='ArrowLeft'?-5:0;
    if(!d&&e.key!=='Home'&&e.key!=='End')return;
    e.preventDefault();
    glide(e.key==='Home'?0:e.key==='End'?100:x+d);
  },{signal});
  signal.addEventListener('abort',()=>cancelAnimationFrame(raf),{once:true});
  set(50);
  return root;
}

async function portrait(src){
  const img=new Image();
  img.alt='';
  img.draggable=false;
  img.className='no-lightbox';
  img.referrerPolicy='no-referrer';
  img.src=src.replace('/icons/','/game/portraits/');
  try{await img.decode();}
  catch{img.src=src;await img.decode();}
  return img;
}

/* Lucian UX/UI Prompt #044 · MIT License (c) 2026 Seokwoooo · https://lucianlabs.dev/uxui-prompt/#044 — FAQ accordion */
function comparison(path,words,signal){
  if(path.nextElementSibling?.matches('details.u044-it'))return;
  const links=[...path.querySelectorAll(':scope > a')];
  const current=links.findIndex(a=>a.matches('[aria-current=step]'));
  if(current<0||links.length<2)return;
  const start=Math.min(links.length-2,current);
  const pair=links.slice(start,start+2);
  // Only compare a recorded edge. Adjacent alternatives may be siblings.
  const cost=pair[0].nextElementSibling;
  if(!cost?.matches('.atlas-cost')||cost.nextElementSibling!==pair[1])return;
  const src=pair.map(a=>a.querySelector('img')?.getAttribute('src'));
  const names=pair.map(a=>a.querySelector('b')?.textContent.trim());
  if(!names.every(Boolean)||src[0]===src[1]||!src.every(x=>/^\/icons\/\d+\.webp$/.test(x)))return;
  const item=document.createElement('details');
  item.className='ux u044-it not-prose';
  item.innerHTML='<summary class="u044-q"><span class="u044-t"></span><span class="u044-pm" aria-hidden="true"></span></summary>'+
    '<div class="u044-a"></div>';
  const label=words[0]+' · '+names.join(' → ');
  item.querySelector('.u044-t').textContent=label;
  const host=item.querySelector('.u044-a');
  item.addEventListener('toggle',async()=>{
    item.classList.toggle('open',item.open);
    if(!item.open||host.childElementCount)return;
    const pending=document.createElement('span');
    pending.setAttribute('role','status');
    pending.textContent=words[4];
    host.append(pending);
    try{
      const art=await Promise.all(src.map(portrait));
      if(signal.aborted||!item.isConnected)return;
      host.replaceChildren(slider(art,names,label,words,signal));
    }catch{
      // The original stage links and their icons remain usable.
      item.remove();
    }
  },{signal});
  path.after(item);
  signal.addEventListener('abort',()=>item.remove(),{once:true});
}

/* Lucian UX/UI Prompt #389 · MIT License (c) 2026 Seokwoooo · https://lucianlabs.dev/uxui-prompt/#389 — Side-expanding photo panels */
function panels(source,cards,words,signal){
  let cur=0;
  // Retain the actual anchors and image nodes, including their no-referrer
  // policy. A route unmount never needs to clone or reload the artwork.
  const classes=[source,...cards,...source.querySelectorAll('img,span')].map(el=>[el,el.className]);
  function open(i){
    cur=i;
    cards.forEach((a,k)=>{
      a.classList.toggle('on',k===i);
      a.setAttribute('aria-expanded',String(k===i));
    });
  }
  for(const [i,a] of cards.entries()){
    const title=a.querySelector('span');
    const target=document.getElementById(a.hash.slice(1));
    const info=document.createElement('span');
    info.className='u389-ds';
    info.innerHTML='<span></span><i></i>';
    const header=target?.querySelector('header');
    info.firstElementChild.textContent=(header?.querySelector('time')||header)?.textContent.trim()||'';
    info.lastElementChild.textContent=words[3];
    a.className='slide u389-p no-styling';
    title.className='u389-lb';
    a.querySelector('img').className='no-lightbox';
    a.append(info);
    // A touch on a folded panel previews it. A second touch follows the
    // original anchor, as do clicks on an open panel and keyboard Enter.
    let preview=false;
    a.addEventListener('pointerenter',e=>{if(e.pointerType==='mouse')open(i);},{signal});
    a.addEventListener('pointerdown',e=>{preview=e.pointerType!=='mouse'&&cur!==i;},{signal});
    a.addEventListener('pointercancel',()=>{preview=false;},{signal});
    a.addEventListener('focus',()=>open(i),{signal});
    a.addEventListener('click',e=>{
      if(preview&&e.detail){
        // Also keep the page-level hash router from following the preview.
        e.preventDefault();
        e.stopPropagation();
      }
      preview=false;
      open(i);
    },{signal});
    a.addEventListener('keydown',e=>{
      const d=e.key==='ArrowRight'?1:e.key==='ArrowLeft'?-1:0;
      if(!d)return;
      e.preventDefault();
      const n=Math.max(0,Math.min(cards.length-1,i+d));
      open(n);
      cards[n].focus();
    },{signal});
  }
  source.className='slides ux u389 not-prose';
  open(Math.max(0,cards.indexOf(document.activeElement)));
  signal.addEventListener('abort',()=>{
    for(const [el,name] of classes)el.className=name;
    for(const a of cards){
      a.removeAttribute('aria-expanded');
      a.querySelector('.u389-ds')?.remove();
    }
  },{once:true});
}

function gallery(group,words,signal){
  const source=group.querySelector(':scope > .slides:not(.u389)');
  if(!source)return;
  const cards=[...source.querySelectorAll(':scope > a.slide[href^="#"]')];
  if(cards.length<2||cards.length>5||cards.length!==source.childElementCount)return;
  if(cards.some(a=>!a.querySelector('span')?.textContent.trim()||!a.querySelector('img')))return;
  const images=cards.map(a=>a.querySelector('img'));
  const observer=new IntersectionObserver(entries=>{
    if(!entries.some(e=>e.isIntersecting))return;
    observer.disconnect();
    for(const img of images)img.loading='eager';
    Promise.all(images.map(img=>img.decode())).then(()=>{
      if(signal.aborted||!source.isConnected||source.classList.contains('u389'))return;
      if(images.some(img=>!img.naturalWidth)||new Set(images.map(img=>img.currentSrc)).size!==images.length)return;
      panels(source,cards,words,signal);
    }).catch(()=>{}); // A missing photo leaves the complete SSR carousel in place.
  },{rootMargin:'180px'});
  signal.addEventListener('abort',()=>observer.disconnect(),{once:true});
  observer.observe(group);
}

export function media(main,root,signal){
  if(!root?.isConnected||signal.aborted)return;
  const words=messages[root.lang]||messages['zh-CN'];
  if(typeof Image.prototype.decode!=='function')return;
  for(const path of root.querySelectorAll('#evolution + .stages'))comparison(path,words,signal);
  if(!window.IntersectionObserver)return;
  for(const group of root.querySelectorAll('.spotlight'))gallery(group,words,signal);
}
