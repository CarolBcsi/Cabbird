// LeiBox / Bencho. Only the official news strip and a recorded evolution
// pair supply images. Original links always work without this optional chunk.
import {mountImageAccordion} from './vendor/leibox/ImageAccordionEngine.js';
import {mountImageCompare} from './vendor/leibox/ImageCompareEngine.js';

function disposeOnLeave(ctrl,signal) {
  signal.addEventListener('abort',()=>ctrl.destroy(),{once:true});
}
function comparison(path,signal,locale) {
  const links=[...path.querySelectorAll(':scope > a')];
  const current=links.findIndex(a=>a.matches('[aria-current=step]'));
  if(current<0||links.length<2)return;
  const start=Math.min(links.length-2,current);
  const [left,right]=links.slice(start,start+2);
  // A branch may have alternatives side by side. The cost node is the
  // link between a pair, never compare two siblings as an evolution.
  const cost=left.nextElementSibling;
  if(!cost?.matches('.atlas-cost')||cost.nextElementSibling!==right)return;
  const [beforeSrc,afterSrc]=[left,right].map(a=>a.querySelector('img')?.getAttribute('src'));
  const [one,two]=[left,right].map(a=>a.querySelector('b')?.textContent.trim());
  if(!one||!two||beforeSrc===afterSrc||![beforeSrc,afterSrc].every(x=>/^\/icons\/\d+\.webp$/.test(x)))return;
  // daisyUI native details collapse. No download on an unopened comparison.
  const item=document.createElement('details');
  item.className='du-collapse du-collapse-arrow bg-base-200 not-prose';
  const summary=document.createElement('summary');
  summary.className='du-collapse-title font-medium';
  const label=locale==='ja-JP'?'進化前後を比較':locale==='zh-TW'?'對比進化前後':'对比进化前后';
  summary.textContent=label+' · '+one+' → '+two;
  const host=document.createElement('div');
  host.className='du-collapse-content min-w-0';
  item.append(summary,host);
  path.after(item);
  let ctrl;
  const pending=document.createElement('span');
  pending.className='du-loading du-loading-spinner';
  pending.setAttribute('role','status');
  pending.setAttribute('aria-label',label);
  item.addEventListener('toggle',async()=>{
    if(!item.open||ctrl||signal.aborted)return;
    if(host.hasAttribute('aria-busy'))return;
    host.setAttribute('aria-busy','true');
    host.append(pending);
    // Prefer the high-resolution game portraits already used in rankings.
    // A missing portrait falls back to the original icon for that species.
    async function source(src) {
      const img=new Image();
      img.src=src.replace('/icons/','/game/portraits/');
      try {await img.decode();return img.src} catch {
        img.src=src;
        await img.decode();
        return img.src;
      }
    }
    try {
      const [a,b]=await Promise.all([source(beforeSrc),source(afterSrc)]);
      if(signal.aborted||!item.open)return;
      ctrl=mountImageCompare(host,{beforeSrc:a,afterSrc:b,labels:false});
    } catch {
      item.remove();
      return;
    } finally {
      pending.remove();
      host.removeAttribute('aria-busy');
    }
    const slider=ctrl.root.querySelector('[role=slider]');
    slider.setAttribute('aria-label',summary.textContent);
    for(const img of ctrl.root.querySelectorAll('img')){
      img.addEventListener('error',()=>{ctrl.destroy();item.remove()},{once:true,signal});
    }
    disposeOnLeave(ctrl,signal);
  },{signal});
}

async function gallery(group,signal) {
  const source=group.querySelector(':scope > .slides');
  if(!source)return;
  const cards=[...source.querySelectorAll('a.slide[href^="#"]')];
  if(cards.length<2||cards.length>5)return;
  const images=cards.map(a=>a.querySelector('img'));
  if(images.some(img=>!img))return;
  const load=async()=>{
    for(const img of images)img.loading='eager';
    await Promise.all(images.map(img=>img.decode()));
    if(signal.aborted||!group.isConnected||images.some(img=>!img.naturalWidth))return;
    const data=cards.map((a,i)=>({name:a.textContent.trim(),src:images[i].currentSrc}));
    if(new Set(data.map(i=>i.src)).size!==data.length||data.some(i=>!i.name))return;
    const host=document.createElement('div');
    host.className='not-prose min-w-0';
    source.before(host);
    const ctrl=mountImageAccordion(host,{images:data});
    disposeOnLeave(ctrl,signal);
    ctrl.root.querySelector('[role=group]').setAttribute('aria-label',group.getAttribute('aria-label'));
    // Keep all edition links. The matching title follows the preview.
    const menu=document.createElement('ul');
    menu.className='slides du-menu w-full not-prose';
    source.replaceWith(menu);
    for(const [i,button] of ctrl.root.querySelectorAll('button').entries()){
      const card=cards[i],li=document.createElement('li');
      menu.append(li);
      li.append(card);
      images[i].remove();
      card.className='slide break-words no-styling';
      const highlight=()=>{
        for(const a of cards)a.classList.toggle('du-menu-focus',a===card);
      };
      for(const key of ['pointerenter','focus','click'])button.addEventListener(key,highlight,{signal});
      card.addEventListener('focus',highlight,{signal});
      button.addEventListener('click',e=>{if(e.pointerType==='mouse')card.click()},{signal});
    }
  };
  const observer=new IntersectionObserver(entries=>{
    if(!entries.some(e=>e.isIntersecting))return;
    observer.disconnect();
    load().catch(()=>{});
  },{rootMargin:'180px'});
  signal.addEventListener('abort',()=>observer.disconnect(),{once:true});
  observer.observe(group);
}
export function enhance(root,signal) {
  if(signal.aborted||!root.isConnected)return;
  for(const path of root.querySelectorAll('#evolution + .stages'))comparison(path,signal,root.lang);
  for(const group of root.querySelectorAll('.spotlight'))gallery(group,signal);
}
