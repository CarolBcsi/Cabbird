// Presentation only. No storage, requests or dependency on the reporting API.
(() => {
  'use strict';
  const calm = matchMedia('(prefers-reduced-motion: reduce)');
  const mouse = matchMedia('(any-pointer: fine)');
  const all = selector => document.querySelectorAll(selector);
  const visible = new IntersectionObserver(entries => {
    for (const e of entries) e.target.classList.toggle('resting', !e.isIntersecting);
  }, {rootMargin: '80px'});
  all('.orbit,.replay,.hour-plot,.current,.slides,.chapter-art,.landscape,.ridge').forEach(node => visible.observe(node));

  // Donglang cursor-follower and image-trail, using already decoded journal art.
  const ring=document.createElement('div');
  ring.className='comet';
  ring.setAttribute('aria-hidden','true');
  ring.hidden=true;
  document.body.append(ring);
  const pool=[];
  let last, index=0, timer;
  function clear() {
    clearTimeout(timer);
    ring.hidden=true;
    last=null;
    for (const stamp of pool) stamp.getAnimations().forEach(a=>a.cancel());
  }
  function stampAt(x,y,area) {
    const pictures=Array.from(area.querySelectorAll('.avatar img,.still img,.post_cover img,.slide img,#post-cover'))
      .filter(el=>el.complete && el.naturalWidth);
    if (!pictures.length) return;
    const item=pool[index%6] || document.createElement('canvas');
    if (!item.parentNode) {
      item.className='journal-stamp';
      item.width=item.height=128;
      item.setAttribute('aria-hidden','true');
      pool.push(item);
      document.body.append(item);
    }
    const ctx=item.getContext('2d');
    if (!ctx) return;
    const art=pictures[index%pictures.length];
    const size=Math.min(art.naturalWidth,art.naturalHeight);
    ctx.clearRect(0,0,128,128);
    ctx.drawImage(art,(art.naturalWidth-size)/2,(art.naturalHeight-size)/2,size,size,0,0,128,128);
    item.style.translate=x+'px '+y+'px';
    item.style.rotate=((index%2 ? -1 : 1)*(2+index%3))+'deg';
    item.getAnimations().forEach(a=>a.cancel());
    item.animate([{opacity:1,scale:'.75'},{opacity:0,scale:'1'}],
      {duration:650,easing:'cubic-bezier(.22,1,.36,1)'});
    index++;
  }
  document.addEventListener('pointermove',e=>{
    if (!mouse.matches || calm.matches || e.pointerType!=='mouse') return;
    const x=e.clientX, y=e.clientY;
    ring.style.translate=x+'px '+y+'px';
    ring.style.scale=e.target.closest('a,button,label,summary,select,input')?'1.6':'1';
    ring.hidden=false;
    const area=e.target.closest('.chapter-art,#page-header,.tiles,.reels,.slides');
    if (!area) last=null;
    else if (!last || Math.hypot(x-last.x,y-last.y)>=48) {
      last={x,y};
      stampAt(x,y,area);
    }
    clearTimeout(timer);
    timer=setTimeout(clear,900);
  },{passive:true});
  for (const type of ['pointerleave','visibilitychange']) document.addEventListener(type,clear);
  window.addEventListener('blur',clear);
  calm.addEventListener('change',clear);
})();
