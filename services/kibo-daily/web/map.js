// Only visual checkmarks and camera movement. Coordinates, routes, groups,
// numbers and links are delivered in the document. No network requests.
(() => {
  'use strict';
  // This stores visual checkmarks only after the reader opts in. No
  // locations, pointer coordinates or account information are collected.
  function ink(root,base,paint) {
    const save=root.querySelector('[data-save]');
    if (!save) return;
    const controls=root.querySelector('.ink-settings')||save.closest('label');
    const folio=root.querySelector('[data-folio]'),error=root.querySelector('[data-ink-error]');
    const checks=root.querySelectorAll('[data-ink]');
    const prefix=()=>base+(folio?folio.value+'.':'');
    const key=field=>prefix()+field.dataset.ink;
    const fail=()=>{
      save.checked=false;
      if (error) {
        error.hidden=false;
        save.closest('label').hidden=true;
        if (folio) folio.closest('label').hidden=true;
      } else controls.hidden=true;
    };
    const remember=field=>{
      if (!save.checked) return;
      if (field.checked) localStorage.setItem(key(field),field.dataset.stroke||'1');
      else localStorage.removeItem(key(field));
    };
    const load=(clear=false)=>{
      controls.hidden=false;
      try {
        save.checked=localStorage.getItem(prefix()+'yes')==='1';
        for (const check of checks) {
          if (save.checked) check.checked=localStorage.getItem(key(check))===(check.dataset.stroke||'1');
          else if (clear) check.checked=false;
        }
      } catch {fail();}
      checks.forEach(paint);
    };
    if (folio) try {
      const current=localStorage.getItem(base+'active');
      if (current && Array.from(folio.options).some(o=>o.value===current) &&
          localStorage.getItem(base+current+'.yes')==='1') folio.value=current;
    } catch {}
    load();
    for (const check of checks) check.addEventListener('change',()=>{
      try {remember(check);} catch {fail();}
      paint(check);
    });
    folio?.addEventListener('change',()=>{
      load(true);
      try {
        if (save.checked) localStorage.setItem(base+'active',folio.value);
        else localStorage.removeItem(base+'active');
      } catch {fail();}
    });
    save.addEventListener('change',()=>{
      try {
        if (save.checked) {
          localStorage.setItem(prefix()+'yes','1');
          if (folio) localStorage.setItem(base+'active',folio.value);
          checks.forEach(remember);
        } else {
          for (const k of Object.keys(localStorage)) if (k.startsWith(prefix())) localStorage.removeItem(k);
          if (folio && localStorage.getItem(base+'active')===folio.value) localStorage.removeItem(base+'active');
        }
      } catch {fail();}
    });
    window.addEventListener('pageshow',event=>{if (event.persisted) load();});
    window.addEventListener('storage',event=>{
      if (!event.key || event.key.startsWith(prefix())) load(true);
    });
  }
  const journal=document.querySelector('[data-journal]');
  if (journal) ink(journal,'kibo-honor.'+journal.dataset.journal+'.',()=>{});
  const agenda=document.querySelector('[data-agenda]');
  if (agenda) {
    ink(agenda,'kibo-check.'+agenda.dataset.agenda+'.',()=>{});
    for (const pair of agenda.querySelectorAll('.shop-checks')) {
      pair.addEventListener('change',event=>{
        if (!event.target.checked) return;
        for (const field of pair.querySelectorAll('[data-ink]:checked')) if (field!==event.target) {
          field.checked=false;
          field.dispatchEvent(new Event('change'));
        }
      });
    }
    for (const group of agenda.querySelectorAll('[data-sheet]')) {
      group.addEventListener('reset',()=>queueMicrotask(()=>{
        for (const check of group.querySelectorAll('[data-ink]')) check.dispatchEvent(new Event('change'));
      }));
    }
  }
  const deck=document.querySelector('.map-deck');
  if (!deck) return;
  const first=q=>deck.querySelector(q), all=q=>deck.querySelectorAll(q);
  const box=first('.map-window'),scene=first('.map-scene'),panel=first('.map-opt');
  const smaller=first('[data-zoom=out]'),bigger=first('[data-zoom=in]');
  const fullscreen=first('[data-zoom=wide]'),roll=first('.map-list');
  const paintMotion=!matchMedia('(prefers-reduced-motion: reduce)').matches;
  const clamp=(v,a,b)=>Math.min(b,Math.max(a,v));
  const pointers=new Map();
  let x=0,y=0,z=1,d=0,h=0,skip=false,raf=0,drawn=0;
  const leaders=Array.from(all('[data-arrow]'),line=>{
    const marker=first('a[data-loc="'+line.dataset.arrow+'"]');
    const [a,b]=marker.dataset.at.split(',').map(Number);
    return {line,marker,a,b,dx:parseFloat(marker.style.getPropertyValue('--ux'))-a,
      dy:parseFloat(marker.style.getPropertyValue('--uy'))-b,length:parseFloat(line.style.width)};
  });
  function labelScale() {
    if (drawn===z*d) return;
    drawn=z*d;
    const factor=Math.min(1,298/drawn);
    for(const {line,marker,a,b,dx,dy,length} of leaders) {
      line.style.width=(length*factor)+'%';
      marker.style.setProperty('--ux',(a+dx*factor)+'%');
      marker.style.setProperty('--uy',(b+dy*factor)+'%');
    }
  }
  function size() {
    d=box.clientWidth; h=box.clientHeight;
    frame();
  }
  function frame() {
    x=clamp(x,d*(1-z),0); y=clamp(y,h*(1-z),0);
    if (!raf) raf=requestAnimationFrame(() => {
      raf=0;
      scene.style.transform='translate('+x+'px,'+y+'px) scale('+z+')';
      scene.style.setProperty('--inverse',1/z);
      labelScale();
      smaller.disabled=z<1.001;
      bigger.disabled=z>7.999;
    });
  }
  function zoom(level,cx=d/2,cy=h/2) {
    const next=clamp(level,1,8);
    x=cx-(cx-x)*next/z; y=cy-(cy-y)*next/z;
    z=next;
    frame();
  }
  function command(what) {
    if (what==='home') zoom(1);
    if (what==='in') zoom(z*1.5);
    if (what==='out') zoom(z/1.5);
    if (what==='wide') {
      if (document.fullscreenElement===deck) document.exitFullscreen().catch(()=>{});
      else deck.requestFullscreen().catch(()=>{fullscreen.hidden=true;});
    }
  }
  for (const btn of all('[data-zoom]')) btn.addEventListener('click',()=>command(btn.dataset.zoom));
  if (!document.fullscreenEnabled || !deck.requestFullscreen) fullscreen.hidden=true;
  document.addEventListener('fullscreenchange',()=>{
    fullscreen.setAttribute('aria-pressed',String(document.fullscreenElement===deck));
    size();
  });
  box.addEventListener('keydown',e=>{
    if (e.altKey||e.metaKey||e.ctrlKey) return;
    switch (e.key) {
      case '+':case '=': command('in');break;
      case '-': command('out');break;
      case '0':case 'Home': command('home');break;
      case 'ArrowLeft':x+=56;break;
      case 'ArrowRight':x-=56;break;
      case 'ArrowUp':y+=56;break;
      case 'ArrowDown':y-=56;break;
      default:return;
    }
    frame();e.preventDefault();
  });
  function pos(e) {
    const b=box.getBoundingClientRect();
    return {x:e.clientX-b.left,y:e.clientY-b.top};
  }
  box.addEventListener('wheel',e=>{
    if (e.metaKey||e.ctrlKey||!e.deltaY) return;
    if (z===1 && e.deltaY>0) return;
    if (!box.matches(':focus-within') && z===1 && !document.fullscreenElement) return;
    e.preventDefault();
    const a=pos(e);
    zoom(z*Math.exp(-.0025*e.deltaY),a.x,a.y);
  },{passive:false});
  const span=(a,b)=>Math.max(1,Math.hypot(a.x-b.x,a.y-b.y));
  box.addEventListener('pointerdown',e=>{
    if (e.button!==0 || pointers.size>=2) return;
    if (!pointers.size) skip=false;
    const a=pos(e);
    pointers.set(e.pointerId,{...a,start:a});
    if (!e.target.closest('a')) box.focus({preventScroll:true});
  });
  box.addEventListener('pointermove',e=>{
    const p=pointers.get(e.pointerId);
    if (!p) return;
    const a=pos(e);
    if (!skip && span(a,p.start)<5 && pointers.size===1) return;
    if (!skip) {
      skip=true;box.classList.add('dragging');
      for (const id of pointers.keys()) if (!box.hasPointerCapture(id)) box.setPointerCapture(id);
    }
    if (pointers.size>1) {
      const other=[...pointers.values()].find(t=>t!==p);
      zoom(z*span(a,other)/span(p,other),(p.x+other.x)/2,(p.y+other.y)/2);
      x+=(a.x-p.x)/2;y+=(a.y-p.y)/2;
    } else {x+=a.x-p.x;y+=a.y-p.y;}
    p.x=a.x;p.y=a.y;
    frame();
  });
  const end=e=>{
    pointers.delete(e.pointerId);
    if (!pointers.size) box.classList.remove('dragging');
  };
  for (const type of ['pointerup','pointercancel']) window.addEventListener(type,end,{passive:true});
  window.addEventListener('blur',()=>{pointers.clear();box.classList.remove('dragging');});
  box.addEventListener('click',e=>{
    if (skip && e.detail) {e.preventDefault();e.stopImmediatePropagation();skip=false;}
  },true);
  box.addEventListener('dblclick',e=>{
    if (e.target.closest('a')) return;
    const a=pos(e);
    zoom(z>=4 ? 1:z*2,a.x,a.y);
  });
  const collate=key=>first('.map-list [data-loc="'+key+'"]');
  const pin=key=>first('.map-scene [data-loc="'+key+'"]');
  let hot,chosen;
  function highlight(key) {
    if (hot===key) return;
    if (hot) {pin(hot)?.classList.remove('is-lit');collate(hot)?.classList.remove('is-lit');}
    if (key) {pin(key)?.classList.add('is-lit');collate(key)?.classList.add('is-lit');}
    hot=key;
  }
  function center(node) {
    const r=node.getBoundingClientRect(),b=box.getBoundingClientRect();
    if (r.left<b.left || r.right>b.right || r.top<b.top || r.bottom>b.bottom) {
      x+=b.left+d/2-r.left-r.width/2;
      y+=b.top+h/2-r.top-r.height/2;
      frame();
    }
  }
  for (const tag of all('[data-loc]')) {
    const id=tag.dataset.loc;
    tag.addEventListener('pointerenter',()=>highlight(id));
    tag.addEventListener('pointerleave',()=>highlight(chosen));
    tag.addEventListener('focusin',()=>{highlight(id);center(pin(id));});
    const button=pin(id),li=collate(id);
    if (tag===button && button.matches('.map-pin')) {
      button.addEventListener('click',e=>{
        if (e.ctrlKey||e.metaKey||e.shiftKey) return;
        e.preventDefault();chosen=id;highlight(id);
        roll.scrollTop+=li.getBoundingClientRect().top-roll.getBoundingClientRect().top;
        const r=li.getBoundingClientRect();
        if (r.top>innerHeight-145 || r.bottom<90) deck.querySelector('.map-log').scrollIntoView({block:'center',behavior:paintMotion?'smooth':'instant'});
        li.querySelector('a')?.focus({preventScroll:true});
      });
    }
  }

  ink(deck,'kibo-map-ink.',field=>{
    const row=field.closest('[data-loc]');
    pin(row.dataset.loc).classList.toggle('is-faded',!row.querySelector('[data-ink]:not(:checked)'));
  });
  if ('IntersectionObserver' in window) {
    const io=new IntersectionObserver(entries=>deck.classList.toggle('map-awake',entries[0].isIntersecting));
    io.observe(deck);
  }
  panel.hidden=false;
  box.dataset.ready='1';
  size();
  if ('ResizeObserver' in window) new ResizeObserver(size).observe(box);
  else window.addEventListener('resize',size,{passive:true});
})();
