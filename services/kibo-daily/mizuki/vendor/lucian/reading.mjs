// Lucian UX/UI Prompt · MIT (c) 2026 Seokwoooo · https://lucianlabs.dev/uxui-prompt/
// Retain the game links, controls and original Astro filter attributes.
const reduce=()=>matchMedia('(prefers-reduced-motion: reduce)').matches;
const make=(name,cls)=>{const o=document.createElement(name);o.className=cls;return o;};
const titles={
  'zh-CN':['切换视图','网格视图','列表视图','阅读进度','未找到匹配的公告'],
  'zh-TW':['切換檢視','網格檢視','列表檢視','閱讀進度','找不到相符的公告'],
  'ja-JP':['表示切替','グリッド','リスト','読了率','該当するお知らせはありません']
};

// #237 · Masked headline reveal and pen stroke
export function headline(el,signal){
  if(el.matches('.u237')||!el.textContent.trim()||el.querySelector('form,a,button,input,select'))return;
  const cp=make('span','u237-cp'),ln=make('span','u237-ln'),inn=make('span','u237-in');
  inn.style.setProperty('--i',0);
  inn.append(...el.childNodes);ln.append(inn);cp.append(ln);el.append(cp);
  el.classList.add('u237');
  cp.insertAdjacentHTML('beforeend',`<svg class="u237-u" viewBox="0 0 210 22" aria-hidden="true"><path d="M3 14c30-8 62-9 96-5s70 6 108-4"/></svg>`);
  const stroke=cp.querySelector('.u237-u');
  const measure=()=>stroke.style.width=Math.min(cp.clientWidth,Math.max(80,inn.offsetWidth+10))+'px';
  const ro=new ResizeObserver(measure);
  ro.observe(inn);measure();
  const show=()=>{cp.classList.add('is-in');el.classList.add('is-drawn');};
  let timer;
  if(reduce())show();
  else{
    void cp.offsetWidth;
    cp.classList.add('is-in');
    timer=setTimeout(()=>{if(el.isConnected)el.classList.add('is-drawn');},950);
  }
  signal.addEventListener('abort',()=>{ro.disconnect();clearTimeout(timer);show();},{once:true});
}

// #308 · Grid / list morph. Reuse the actual equipment, gallery and tool images.
const views=`<div class="u308-vs" role="group" aria-label="View">
    <button class="u308-v" type="button" aria-pressed="true" aria-label="Grid view"><svg viewBox="0 0 16 16" aria-hidden="true"><rect x="2" y="2" width="5" height="5" rx="1"/><rect x="9" y="2" width="5" height="5" rx="1"/><rect x="2" y="9" width="5" height="5" rx="1"/><rect x="9" y="9" width="5" height="5" rx="1"/></svg></button>
    <button class="u308-v" type="button" aria-pressed="false" aria-label="List view"><svg viewBox="0 0 16 16" aria-hidden="true"><path d="M2 4h12M2 8h12M2 12h12"/></svg></button>
  </div>`;
function gallery(g,labels,signal,blurUp){
  const root=g.parentElement;
  if(g.classList.contains('u308-g'))return;
  const items=[...g.children].flatMap(it=>{
    const ph=it.querySelector(':scope>div:has(img)');
    if(!ph)return [];
    let tx=ph.nextElementSibling;
    if(!tx){
      tx=make('span','u308-tx');
      tx.innerHTML='<b></b><span></span>';
      tx.querySelector('b').textContent=ph.querySelector('h3')?.textContent||ph.querySelector('img').alt;
      tx.querySelector('span').textContent=ph.querySelector('p')?.textContent||it.dataset.tags||'';
      it.append(tx);
    }
    it.classList.add('u308-it');ph.classList.add('u308-ph');tx.classList.add('u308-caption');
    if(!reduce())blurUp(ph,signal);
    return [{it,ph,tx}];
  });
  if(items.length<2)return;
  root.classList.add('u308');g.classList.add('u308-g');
  const hd=make('div','u308-hd'),filters=root.querySelector('.filter-tabs');
  if(filters&&filters.parentElement.parentElement===root){
    filters.parentElement.classList.add('u308-hd');
    filters.insertAdjacentHTML('afterend',views);
  }else{
    hd.innerHTML=views;g.before(hd);
  }
  const group=root.querySelector('.u308-vs');
  const vs=[...group.querySelectorAll('.u308-v')];
  [group,...vs].forEach((btn,i)=>{btn.setAttribute('aria-label',labels[i]);btn.title=labels[i];});
  function rel(el) {
    var r = el.getBoundingClientRect(), rr = root.getBoundingClientRect(), k = root.offsetWidth / (rr.width || 1);
    return { x: (r.left - rr.left) * k, y: (r.top - rr.top) * k, w: r.width * k, h: r.height * k };
  }
  function selectView(list) {
    root.classList.toggle('is-list', list);
    vs.forEach(function (b, i) { b.setAttribute('aria-pressed', String((i === 1) === list)); });
  }
  // Restore a history entry without replaying an intentional view change.
  if(history.state?.dailyReturn?.list)selectView(true);
  function setView(list) {
    var before = items.map(function (o) { return rel(o.ph); });
    selectView(list);
    if (reduce())return;
    let visible=0;
    items.forEach(function (o, i) {
      var a = before[i], b = rel(o.ph);
      if (!a.w || !b.w || !b.h || b.y>innerHeight*2) return;
      // Stagger the displayed items only, even near the end of a filtered catalog.
      const order=Math.min(visible++,12);
      var sx = a.w / b.w, sy = a.h / b.h;
      o.ph.animate([{ transform: 'translate(' + (a.x - b.x) + 'px,' + (a.y - b.y) + 'px) scale(' + sx + ',' + sy + ')', borderRadius: (list ? 14 / sx : 10 / sx) + 'px' }, { transform: 'none' }], { duration: 560, delay: order * 25, easing: 'cubic-bezier(.3,1.15,.4,1)', fill: 'backwards' });
      if (list) o.tx.animate([{ opacity: 0, transform: 'translateX(-10px)' }, { opacity: 1, transform: 'none' }], { duration: 320, delay: 300 + order * 30, fill: 'backwards' });
    });
  }
  vs.forEach(function (b, i) { b.addEventListener('click', function () { if ((i === 1) !== root.classList.contains('is-list')) setView(i === 1); }, {signal}); });
  // #292 · Apply the gallery's spring and stagger after a native Mizuki filter.
  if(filters)filters.addEventListener('click',e=>{
    if(reduce()||!e.isTrusted||!e.target.closest('button'))return;
    const before=items.map(o=>rel(o.it));
    requestAnimationFrame(()=>{
      if(signal.aborted)return;
      const after=items.map(o=>rel(o.it));
      let n=0;
      items.forEach(({it},i)=>{
        const a=before[i],b=after[i];
        if(!b.w||b.y>innerHeight*2)return;
        const transform=a.w?'translate('+(a.x-b.x)+'px,'+(a.y-b.y)+'px)':'scale(0)';
        it.animate([{transform,opacity:a.w?1:0},{transform:'none',opacity:1}],
          {duration:600,delay:Math.min(12,n++)*35,easing:'cubic-bezier(.3,1.25,.4,1)',fill:'backwards'});
      });
    });
  },{signal,capture:true});
}

// #370 · Scroll-lit timeline. The document is the scroller on an article page.
function historyLine(tl,signal){
  const evs=[...tl.children].filter(el=>el.matches('.timeline-entry,.moment-card,.archive-event'));
  if(!evs.length||tl.querySelector('.u370-ln'))return;
  tl.classList.add('u370-tl');
  tl.insertAdjacentHTML('afterbegin','<span class="u370-ln" aria-hidden="true"><i></i></span>');
  const ln=tl.querySelector('.u370-ln');
  evs.forEach(el=>{
    el.classList.add('u370-ev');
    let dot=el.querySelector(':scope>.timeline-node');
    if(!dot){dot=make('span','u370-dot');el.prepend(dot);}
    dot.classList.add('u370-dot');
    dot.setAttribute('aria-hidden','true');
    el.querySelector(':scope>.timeline-card,:scope>.p-5,:scope>.archive-title')?.classList.add('u370-cd');
  });
  let raf=0,tops=[];
  function draw(){
    raf=0;
    const rect=ln.getBoundingClientRect();
    const done=reduce()||window.scrollY+innerHeight>=document.documentElement.scrollHeight-24;
    const tip=done?rect.height+32:innerHeight*.6-rect.top;
    const p=Math.max(0,Math.min(1,tip/Math.max(1,rect.height)));
    ln.style.setProperty('--p',p.toFixed(4));
    evs.forEach((el,i)=>{el.classList.toggle('on',tops[i]+18<=tip);});
  }
  function sync(){if(!raf)raf=requestAnimationFrame(draw);}
  function resize(){
    const top=ln.getBoundingClientRect().top;
    tops=evs.map(el=>el.getBoundingClientRect().top-top);
    sync();
  }
  const ro=new ResizeObserver(resize);ro.observe(tl);
  const mo=new MutationObserver(resize);
  evs.forEach(el=>mo.observe(el,{attributes:true,attributeFilter:['hidden','style']}));
  window.addEventListener('scroll',sync,{passive:true,signal});
  window.addEventListener('resize',resize,{passive:true,signal});
  tl.closest('.card-base')?.querySelector('.filter-tabs')?.addEventListener('click',()=>queueMicrotask(resize),{signal});
  resize();
  signal.addEventListener('abort',()=>{cancelAnimationFrame(raf);ro.disconnect();mo.disconnect();},{once:true});
}

// #058 · article reading progress
function readPost(root,labels,signal){
  const meta=root.querySelector(':scope>.flex');
  if(!meta||root.classList.contains('u058'))return;
  root.classList.add('u058');
  root.prepend(make('span','u058-bar'));
  meta.insertAdjacentHTML('beforeend','<span class="u058-ring" role="progressbar" aria-label="Reading progress" aria-valuemin="0" aria-valuemax="100"><svg viewBox="0 0 48 48" aria-hidden="true"><circle class="t" cx="24" cy="24" r="20"/><circle class="p" cx="24" cy="24" r="20" pathLength="100"/></svg><span aria-hidden="true">0%</span><i aria-hidden="true"><svg viewBox="0 0 24 24"><path d="M6 12.5l4 4L18 8"/></svg></i></span>');
  const ring=meta.querySelector('.u058-ring'),pct=ring.querySelector('span');
  ring.setAttribute('aria-label',labels[3]);
  let raf=0;
  function draw(){
    raf=0;
    const b=root.getBoundingClientRect();
    const max=b.height-innerHeight+88;
    const p=max>0?Math.max(0,Math.min(1,(88-b.top)/max)):1;
    root.style.setProperty('--p',p.toFixed(4));
    ring.style.setProperty('--p',p.toFixed(4));
    pct.textContent=Math.round(p*100)+'%';
    ring.setAttribute('aria-valuenow',Math.round(p*100));
    root.classList.toggle('is-done',p>.985);
  }
  const sync=()=>{if(!raf)raf=requestAnimationFrame(draw);};
  const ro=new ResizeObserver(sync);ro.observe(root);
  window.addEventListener('scroll',sync,{passive:true,signal});
  window.addEventListener('resize',sync,{passive:true,signal});
  signal.addEventListener('abort',()=>{cancelAnimationFrame(raf);ro.disconnect();},{once:true});
  draw();
}

export function reading(main,signal,{controls,blurUp,underline,switcher}){
  const labels=titles[document.documentElement.lang]||titles['zh-CN'];
  const region=main.querySelector('#content-wrapper')||main;
  region.dataset.journal='';
  const title=region.querySelector('#post-container>.relative.onload-animation>div,h1');
  if(title)headline(title,signal);
  for(const a of region.querySelectorAll('.custom-md a:not(.anchor):not(:has(img))'))underline(a);
  for(const g of region.querySelectorAll('#projects-grid,#albums-grid,#devices-container'))gallery(g,labels,signal,blurUp);
  for(const group of region.querySelectorAll('.filter-tabs,.category-scroll'))switcher(group,48,signal);
  for(const list of region.querySelectorAll('#timeline-list,#diary-list'))historyLine(list,signal);
  for(const group of region.querySelectorAll('.filter-container:has(.filter-tag)'))switcher(group,39,signal);
  for(const card of region.querySelectorAll('.friend-card')){
    card.classList.add('u228-c');
    card.firstElementChild?.classList.add('u228-in');
    const copy=card.querySelector('.copy-link-btn');
    copy?.classList.add('du-btn','du-btn-sm','du-btn-ghost');
    const go=card.querySelector('a.flex-1');
    go?.classList.add('du-btn','du-btn-sm','du-btn-primary');
    const photo=card.querySelector('img');
    if(photo)blurUp(photo.parentElement,signal);
  }
  for(const b of region.querySelectorAll('button[data-brand]')){
    b.addEventListener('click',e=>{
      // Mizuki re-creates the entire gallery even for a click on the active tab.
      if(b.classList.contains('active'))e.stopImmediatePropagation();
    },{capture:true,signal});
  }
  const post=region.querySelector('#post-container');
  if(post)readPost(post,labels,signal);
  const none=region.querySelector('#timeline-list ~ #no-results p');
  if(none&&/^No matching/i.test(none.textContent.trim()))none.textContent=labels[4];
  for(const el of region.querySelectorAll('.project-card a.btn-regular,.timeline-card a.btn-regular')){
    el.classList.add('du-btn','du-btn-sm','du-btn-soft');
  }
  for(const img of region.querySelectorAll('#post-cover,.album-photo'))blurUp(img,signal);
  controls(region,signal);
}
