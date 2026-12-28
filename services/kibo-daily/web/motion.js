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

  // Keep the game scene and the link available when an external site
  // declines a thumbnail. No retry, cross-origin canvas or substitute URL.
  all('.still img').forEach(img=>{
    const fallback=()=>img.classList.add('missing');
    img.addEventListener('error',fallback,{once:true});
    if (img.complete && !img.naturalWidth) fallback();
  });

  // Flip the actual printed digits in place. There is no intermediate
  // invented count. The original accessible text remains in the layout.
  const counters=new IntersectionObserver(entries=>{
    for(const {target,isIntersecting} of entries) {
      if(!isIntersecting) continue;
      counters.unobserve(target);
      if(calm.matches) continue;
      const node=[...target.childNodes].find(n=>n.nodeType===3&&/\d/.test(n.data));
      if(!node) continue;
      const print=document.createElement('span');
      print.className='digit-roll';
      const text=node.data;
      const content=[...text].map(ch=>{
        const el=document.createElement('span');
        el.textContent=ch;
        return el;
      });
      print.replaceChildren(...content);
      node.replaceWith(print);
      const runs=content.map((el,k)=>el.animate([
        {transform:'translateY(.84em) rotateX(-78deg)',opacity:.12},
        {transform:'translateY(-.06em) rotateX(8deg)',opacity:1,offset:.75},
        {transform:'none',opacity:1}
      ],{duration:440,delay:Math.min(410,k*42),easing:'cubic-bezier(.24,.65,.32,1)',fill:'backwards'}));
      Promise.allSettled(runs.map(a=>a.finished)).then(()=>print.replaceWith(node));
    }
  },{threshold:.55});
  all('.overview .metric p,.orbit figcaption strong,.draw-metrics strong,.article-meta .figure').forEach(n=>counters.observe(n));

  // The original letters keep their widths and accessible names. Scrambled
  // symbols are painted over them for the duration of the entrance only.
  function decode(node, duration) {
    if (!node || calm.matches || node.querySelector('.cipher')) return;
    const original = node.textContent;
    const glyphs = Array.from(original, ch => {
      const span = document.createElement('span');
      span.className = 'cipher';
      span.textContent = ch;
      return span;
    });
    node.replaceChildren(...glyphs);
    const signs = '✧△◇✦×+?⌁≋';
    let start;
    function step(now) {
      start ??= now;
      const elapsed = now - start;
      if (elapsed >= duration || calm.matches || document.hidden) {
        node.textContent = original;
        return;
      }
      const fixed = elapsed / duration * glyphs.length;
      glyphs.forEach((g,i) => {
        if (i < fixed || g.textContent === ' ') {
          g.lastElementChild?.remove();
          g.classList.remove('coded');
        } else {
          const symbol = g.lastElementChild || document.createElement('b');
          symbol.setAttribute('aria-hidden','true');
          symbol.dataset.mark = signs[(i*7+Math.floor(elapsed/60))%signs.length];
          if (!symbol.parentNode) g.append(symbol);
          g.classList.add('coded');
        }
      });
      setTimeout(() => requestAnimationFrame(step),55);
    }
    requestAnimationFrame(step);
  }
  const imprint = document.querySelector('.imprint span');
  decode(imprint,1200);
  const line = document.querySelector('.type-line span');
  if (line && !calm.matches) {
    let delay = 520;
    const text = line.textContent;
    line.replaceChildren(...Array.from(text, ch => {
      const letter = document.createElement('span');
      letter.textContent = ch;
      letter.style.animationDelay = delay+'ms';
      delay += /[、，。]/.test(ch) ? 500 : 100;
      return letter;
    }));
    line.style.setProperty('--finish',delay+'ms');
    line.classList.add('typing');
    setTimeout(() => { line.textContent=text; line.classList.remove('typing'); },delay+1300);
  }
  all('.site-page').forEach(link => {
    const play = () => decode(link.querySelector(':scope > span'),380);
    link.addEventListener('pointerenter', e => { if (e.pointerType==='mouse') play(); });
    link.addEventListener('focus', () => { if (link.matches(':focus-visible')) play(); });
  });
  all('.landscape input').forEach(input => input.addEventListener('change', () => decode(imprint,750)));

  // Track the section occupying the reading line, including after an anchor jump.
  const contents = new Map();
  for (const a of all('#card-toc .chapters a[href^="#"]')) {
    const section = document.getElementById(a.hash.slice(1));
    if (section) contents.set(section,a);
  }
  const reading = new IntersectionObserver(entries => {
    for (const {target,isIntersecting} of entries)
      contents.get(target).classList.toggle('reading',isIntersecting);
  }, {rootMargin:'-18% 0px -66% 0px'});
  for (const section of contents.keys()) reading.observe(section);

  const reveal = new IntersectionObserver(entries => {
    for (const {target,isIntersecting} of entries) if (isIntersecting) {
      reveal.unobserve(target);
      if (calm.matches) continue;
      target.animate([{clipPath:'inset(0 0 92% 0)',translate:'0 9px'},
                      {clipPath:'inset(-5% -5% -5% -5%)',translate:'0 0'}],
                     {duration:600,easing:'cubic-bezier(.22,1,.36,1)'});
    }
  });
  all('.panel-title h2,.press-heading h2,.study-heading h2,.footer-title').forEach(el => reveal.observe(el));


  // Curves use the same server-projected positions as the native HTML.
  // Paint only on entry, resize, and deliberate changes of selection.
  function brush(canvas) {
    const g=canvas.getContext('2d');
    const w=canvas.clientWidth,h=canvas.clientHeight;
    if (!w || !h || !g) return;
    const d=Math.min(2,devicePixelRatio || 1);
    canvas.width=Math.round(w*d);
    canvas.height=Math.round(h*d);
    g.scale(d,d);
    g.lineCap='round';
    g.lineJoin='round';
    return {g,w,h};
  }
  function pigment(g,w,h,stops) {
    const fill=g.createLinearGradient(0,0,w,h);
    stops.forEach((c,i)=>fill.addColorStop(i/(stops.length-1),c));
    return fill;
  }
  // Each band begins at its row, then terminates on the common percentage axis.
  function strands(map,canvas) {
    const draw=brush(canvas);
    if (!draw) return;
    const {g,w,h}=draw,right=w-34;
    const edge=canvas.getBoundingClientRect().top;
    const text=getComputedStyle(map).color;
    g.strokeStyle=g.fillStyle=text;
    g.lineWidth=.7;
    g.font='500 10px system-ui';
    g.textBaseline='middle';
    for(let k=0;k<=4;k++) {
      const y=10+(h-20)*k/4;
      g.globalAlpha=.13;
      g.beginPath();g.moveTo(10,y);g.lineTo(right+4,y);g.stroke();
      g.globalAlpha=.82;g.fillText((100-k*25)+'%',right+7,y);
    }
    g.globalAlpha=.4;
    g.beginPath();g.moveTo(right,10);g.lineTo(right,h-10);g.stroke();
    const parts=[...map.querySelectorAll('.orbit-part')].reverse();
    const selected=map.querySelector('.orbit-part:has(:checked)');
    for(const part of [...parts.filter(p=>p!==selected),selected]) {
      if (!part) continue;
      const ratio=parseFloat(part.style.getPropertyValue('--position'))/100;
      const hue=part.style.getPropertyValue('--ink');
      const row=part.querySelector('.key-row b').getBoundingClientRect();
      const a=row.top-edge+row.height/2,b=10+(1-ratio)*(h-20);
      const active=part===selected;
      const x0=3,x1=right*.39,x2=right*.64;
      const trace=(z,s)=>g.bezierCurveTo(x1,a+z-s,x2,b+z+s,right,b+z);
      g.globalAlpha=active ? 1 : .76;
      g.beginPath();g.moveTo(x0,a);
      trace(0,5);
      g.bezierCurveTo(x2,b+7,x1,a+14,x0,a+1);
      g.closePath();
      g.fillStyle=pigment(g,right,0,[hue,hue+'91',hue+'12',hue+'d5']);g.fill();
      g.strokeStyle=hue;g.lineWidth=active ? 2.2 : 1.1;
      g.beginPath();g.moveTo(x0,a);trace(0,5);g.stroke();
      g.lineWidth=.7;g.strokeStyle='#ffffffb0';g.beginPath();g.moveTo(x0,a+1);trace(1,4);g.stroke();
      g.fillStyle=hue;g.beginPath();g.arc(right,b,active ? 3.3 : 2,0,Math.PI*2);g.fill();
      if (active) {
        g.strokeStyle=hue;g.lineWidth=1;
        g.beginPath();g.arc(right,b,6,0,Math.PI*2);g.stroke();
      }
    }
  }
  // The top is a projected strip of the measured edge, not a second series.
  // Start a new path at every gap. Isolated points remain ordinary HTML dots.
  function relief(plot,canvas) {
    const draw=brush(canvas);
    if (!draw) return;
    const {g,w,h}=draw,css=getComputedStyle(plot);
    const get=k=>css.getPropertyValue(k).trim();
    const sea=get('--crest'),sky=get('--skyline'),deep=get('--deep-water');
    const steps=[...plot.querySelectorAll('.water em')];
    const stride=w/Number(get('--slots')),depth=Math.min(21,stride*.75);
    const shift=depth*.49;
    const stroke=pigment(g,w,h,[sea,deep,sky,sea]);
    const air=pigment(g,0,h,[sea+'c9',deep+'82',sky+'30',deep+'00']);
    const silk=pigment(g,w,0,[sea+'ab',sky+'cc','#fcf2ccbd',sea+'a9',deep+'c2']);
    let i=0;
    const x=step=>(Number(step.style.getPropertyValue('--slot'))+.5)*stride;
    const y=(step,k)=>parseFloat(step.style.getPropertyValue(k))*h/100;
    while(i<steps.length) {
      const begin=i++;
      while(i<steps.length && x(steps[i])-x(steps[i-1])<stride*1.1) i++;
      const end=i-1;
      const trace=(back=0)=>{
        const dx=shift*back,dy=-depth*back;
        for(let j=begin;j<=end;j++) {
          const a=steps[j],mid=x(a)+stride*.5+dx;
          g.bezierCurveTo(mid,y(a,'--a')+dy,mid,y(a,'--b')+dy,x(a)+stride+dx,y(a,'--b')+dy);
        }
      };
      const outline=()=>{
        g.beginPath();g.moveTo(x(steps[begin]),y(steps[begin],'--a'));trace();
      };
      outline();g.lineTo(x(steps[end])+stride,h);g.lineTo(x(steps[begin]),h);g.closePath();
      g.fillStyle=air;g.fill();
      g.save();g.clip();
      for(let k=1;k<14;k++) {
        g.setTransform(canvas.width/w,0,0,canvas.height/h,0,k*h/15*canvas.height/h);
        outline();g.strokeStyle=sea+'58';g.lineWidth=.55;g.stroke();
      }
      g.restore();
      outline();g.lineTo(x(steps[end])+stride+shift,y(steps[end],'--b')-depth);
      for(let j=end;j>=begin;j--) {
        const a=steps[j],mid=x(a)+stride*.5+shift;
        g.bezierCurveTo(mid,y(a,'--b')-depth,mid,y(a,'--a')-depth,x(a)+shift,y(a,'--a')-depth);
      }
      g.closePath();g.fillStyle=silk;g.fill();
      for(const fraction of [.16,.36,.61,.83,1]) {
        g.beginPath();g.moveTo(x(steps[begin])+shift*fraction,y(steps[begin],'--a')-depth*fraction);
        trace(fraction);g.strokeStyle=fraction===1 ? sea : '#fff9';g.lineWidth=.72;g.stroke();
      }
      outline();g.strokeStyle=stroke;g.lineWidth=2.2;g.stroke();
    }
  }
  function illustrate(node,painter) {
    const canvas=document.createElement('canvas');
    canvas.setAttribute('aria-hidden','true');
    canvas.className='projection';
    if (!canvas.getContext('2d')) return;
    (node.querySelector('.water') || node).append(canvas);
    let near=false,frame=0;
    const draw=()=>{
      if (!near || frame || document.hidden) return;
      frame=requestAnimationFrame(()=>{
        frame=0;
        if (!near) return;
        painter(node,canvas);
        node.classList.add('painted');
      });
    };
    new IntersectionObserver(([entry])=>{
      near=entry.isIntersecting;
      if (near) draw();
    },{rootMargin:'120px'}).observe(node);
    new ResizeObserver(draw).observe(canvas);
    node.addEventListener('change',draw);
    document.addEventListener('visibilitychange',draw);
    matchMedia('(prefers-color-scheme:dark)').addEventListener('change',draw);
    document.fonts.ready.then(draw);
  }
  all('.orbit .sky-map').forEach(el=>illustrate(el,strands));
  all('.current:has(.water em)').forEach(el=>illustrate(el,relief));

  // Use the same series identifier across the composition and the daily
  // replay. Rank order and the order of the key can differ every day.
  for (const map of all('.sky-map')) {
    const replay=document.querySelector('.replay');
    if (!replay) break;
    const guide=()=>{
      const key=map.querySelector('.orbit-part:has(:checked)').dataset.series;
      for (const el of replay.querySelectorAll('.thread,.lane'))
        el.classList.toggle('guided',el.matches('.thread-'+key+',.series-'+key));
    };
    map.addEventListener('change',guide);
    guide();
  }

  // The radios own tab state. Paint a travelling stroke only while changing
  // between labels; no layout or keyboard behaviour depends on this layer.
  for (const tabs of all('.book-tabs')) {
    let last=tabs.querySelector('input[type=radio]:checked')?.nextElementSibling;
    tabs.addEventListener('change',e=>{
      if (e.target.type!=='radio') return;
      const from=last,to=last=e.target.nextElementSibling;
      if (!from || calm.matches) return;
      const ink=document.createElement('span');
      ink.className='tab-ink';
      ink.setAttribute('aria-hidden','true');
      tabs.querySelector('.tab-ink')?.remove();
      const mark=label=>({left:label.offsetLeft+'px',width:label.offsetWidth+'px',
        top:label.offsetTop+label.offsetHeight-2+'px'});
      tabs.prepend(ink);
      const move=ink.animate([mark(from),mark(to)],{duration:390,easing:'cubic-bezier(.18,.85,.24,1)'});
      move.onfinish=move.oncancel=()=>ink.remove();
    });
  }

  // Details reveal their contents from the fold without intercepting the
  // native summary, changing its target size or delaying an anchor jump.
  for (const panel of all('.report-data details.more,.report-data details.daily,.report-data details:has(>.draw-scroll)')) {
    panel.addEventListener('toggle',()=>{
      if (calm.matches || !panel.open) return;
      for (const el of panel.children) if (el.tagName!=='SUMMARY')
        el.animate([{opacity:.5,transform:'perspective(820px) rotateX(-8deg)',transformOrigin:'top'},
                    {opacity:1,transform:'none',transformOrigin:'top'}],
                   {duration:380,easing:'cubic-bezier(.2,.76,.32,1)'});
    });
  }

  const surface = '.daily table,.ledger table,table.cohorts,table.notice-grid,.calendar table,.hour-table,.draw-scroll,' +
    '.orbit,.current,.hour-plot,.tile,.reel,.recent-post-item,.site-page,#page-header.post-bg,.archive-cover,.slide,.home-center-left';
  let active, column, cells = [], frame = 0, x, y;


  // Keep the feedback inside the pressed control. Never intercept a click.
  document.addEventListener('pointerdown', e => {
    if (calm.matches || !e.isPrimary || e.button !== 0) return;
    const el = e.target.closest('.segment a,.filters button,.filmstrip label,.filmstrip button,.to-story,.press-tabs a');
    if (!el) return;
    const r = el.getBoundingClientRect();
    const layer = document.createElement('span');
    layer.className = 'wash';
    layer.setAttribute('aria-hidden','true');
    el.querySelector('.wash')?.remove();
    el.append(layer);
    const origin = (e.clientX-r.left)+'px '+(e.clientY-r.top)+'px';
    const splash = layer.animate([
      {clipPath:'circle(0 at '+origin+')',opacity:.32},
      {clipPath:'circle(130% at '+origin+')',opacity:0}
    ],{duration:520,easing:'cubic-bezier(.2,.6,.3,1)'});
    splash.onfinish = splash.oncancel = () => layer.remove();
  },{passive:true});

  addEventListener('pageswap', e => {
    if (!calm.matches && document.activeElement?.closest('.to-dark,.to-light'))
      e.viewTransition?.types?.add('nightfall');
  });

  function highlight(target) {
    const cell = target?.closest('td,th');
    const table = cell?.closest('.daily table,.ledger table,table.cohorts,table.notice-grid,.calendar table');
    const header = table?.rows[0].cells[cell.cellIndex];
    if (column === header) return;
    column = header;
    for (const c of cells) c.classList.remove('lit-col');
    cells = [];
    if (!header) return;
    for (const row of table.rows) {
      const c = row.cells[cell.cellIndex];
      if (c && c.colSpan === 1) {
        cells.push(c);
        c.classList.add('lit-col');
      }
    }
  }

  // Reveal the selected artwork in strips without replacing the link or
  // delaying the radio's native selection. Only animate the painted layer.
  const blinds = size => 'polygon('+Array.from({length:6},(_,i)=>{
    const l=100*i/6, r=l+size*100/6;
    return l+'% 0,'+l+'% 100%,'+r+'% 100%,'+r+'% 0';
  }).join(',')+')';
  for (const dot of all('.home-center-indicators input[id^="select-"]')) {
    dot.addEventListener('change', () => {
      if (calm.matches) return;
      const edition = dot.closest('.home-center-left');
      const story = '.story-'+dot.id.slice(7);
      edition.querySelector('.home-center-banner-item'+story+' img')?.animate(
        [{clipPath:blinds(.08)},{clipPath:blinds(1)}],
        {duration:490,easing:'cubic-bezier(.22,1,.36,1)'});
    });
  }

  // The magnified crop is the very same image, clipped to its original frame.
  let lens;
  function magnify(image) {
    if (lens?.previousElementSibling !== image) {
      lens?.remove();
      lens = null;
      if (!image) return;
      lens = image.cloneNode(false);
      lens.alt = '';
      lens.setAttribute('aria-hidden','true');
      lens.classList.add('lens');
      image.after(lens);
    }
    if (!lens) return;
    const r = image.getBoundingClientRect();
    lens.style.setProperty('--focus', (x-r.left)/r.width*100+'% '+(y-r.top)/r.height*100+'%');
  }

  function paint() {
    frame = 0;
    const r = active.getBoundingClientRect();
    if (!r.width || !r.height) return;
    const u = (x-r.left)/r.width, v = (y-r.top)/r.height;
    const style = active.style;
    style.setProperty('--mx',u*100+'%');
    style.setProperty('--my',v*100+'%');
    style.setProperty('--rx',(0.5-v)*6+'deg');
    style.setProperty('--ry',(u-0.5)*8+'deg');
    style.setProperty('--pull-x',(u-0.5)*7+'px');
    style.setProperty('--pull-y',(v-0.5)*5+'px');
    active.classList.add('lit');
    if (active.matches('.recent-post-item'))
      magnify(active.querySelector('.post_cover:hover .post_bg:not(.lens)'));
  }
  function reset() {
    cancelAnimationFrame(frame);
    frame = 0;
    if (!active) return;
    magnify(null);
    active.classList.remove('lit');
    for (const k of ['--mx','--my','--rx','--ry','--pull-x','--pull-y'])
      active.style.removeProperty(k);
    active = null;
  }
  function clear() {
    reset();
    highlight(null);
  }
  document.addEventListener('pointermove', e => {
    if (document.hidden || e.pointerType !== 'mouse' || !mouse.matches) return;
    highlight(e.target);
    if (calm.matches) return;
    const next = e.target.closest(surface);
    if (next !== active) reset();
    if (!next) return;
    active = next;
    x = e.clientX;
    y = e.clientY;
    if (!frame) frame = requestAnimationFrame(paint);
  }, {passive:true});
  document.addEventListener('focusin', e => highlight(e.target));
  document.addEventListener('focusout', () => highlight(null));
  document.addEventListener('pointerleave',clear);
  document.addEventListener('visibilitychange',clear);
  window.addEventListener('blur',clear);
  window.addEventListener('scroll',clear,{passive:true});
  calm.addEventListener('change',clear);
})();
