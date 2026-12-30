// Visual checkmarks, camera and chart focus. Coordinates, routes, groups,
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
  // Local visibility only. Unmatched controls keep their original
  // names, values and submission order in the native form.
  const bins=document.querySelector('#stockroom .bin-search');
  if (bins) {
    const input=bins.querySelector('[type=search]'),filled=bins.querySelector('[type=checkbox]');
    const groups=Array.from(input.form.querySelectorAll('.stock-bin'),group=>({
      group,open:group.open,rows:Array.from(group.querySelectorAll('.stock-grid [id]'),row=>({
        row,hay:row.firstElementChild.textContent.toLowerCase(),fields:row.querySelectorAll('input')
      }))
    }));
    let narrowed=false;
    function reveal() {
      const needle=input.value.trim().toLowerCase(),filter=!!needle||filled.checked;
      let shown=0;
      for (const entry of groups) {
        const {group,rows}=entry;
        if (!narrowed) entry.open=group.open;
        const before=shown;
        for (const {row,fields,hay} of rows) {
          row.hidden=!hay.includes(needle)||(filled.checked&&![...fields].some(e=>e.value));
          if (!row.hidden) shown++;
        }
        group.hidden=before===shown;
        group.open=filter?!group.hidden:entry.open;
      }
      narrowed=filter;
      bins.querySelector('output').textContent=shown;
    }
    bins.hidden=false;
    input.addEventListener('input',reveal);filled.addEventListener('change',reveal);
    input.addEventListener('keydown',e=>{
      if (e.key==='Enter') {
        e.preventDefault();
        input.form.querySelector('.stock-bin:not([hidden]) .stock-grid [id]:not([hidden]) input')?.focus();
      }
    });
    input.form.addEventListener('invalid',e=>{
      const bin=e.target.closest('.stock-bin');
      if (bin) {input.value='';filled.checked=false;reveal();bin.open=true;}
    },true);
    reveal();
  }
  // The native comparison list is the source of coordinates and links.
  // A projected point and the corresponding price line share focus.
  const field=document.querySelector('#board .market-plane canvas');
  if (field && field.getContext('2d')) {
    const ctx=field.getContext('2d'),root=field.closest('#board');
    const detail=root.querySelector('.market-plane output');
    const pts=Array.from(root.querySelectorAll('.market-lines li[data-x]'),row=>({
      row,x:+row.dataset.x,y:+row.dataset.y,z:+row.dataset.family,
      dye:getComputedStyle(row).getPropertyValue('--dye').trim()||'#238477'
    }));
    const lines=new Map();
    for (const p of pts) {
      const id=p.row.dataset.set;
      if (!id) continue;
      if (!lines.has(id)) lines.set(id,[]);
      lines.get(id).push(p);
    }
    for (const track of lines.values()) track.sort((a,b)=>+a.row.dataset.grade-Number(b.row.dataset.grade));
    const still=matchMedia('(prefers-reduced-motion: reduce)');
    const maxX=Math.max(1,...pts.map(p=>p.x)),maxY=Math.max(1,...pts.map(p=>p.y));
    const minY=Math.min(0,...pts.map(p=>p.y));
    let w=0,h=0,active,request=0,shift=0,focus=0,fade=still.matches?1:0;
    const lift=t=>Math.sign(t)*Math.sqrt(Math.abs(t));
    const span=lift(maxY)-lift(minY);
    const deep=lines.size>0;
    const dx=()=>deep?Math.min(29,w*.038)+shift:0;
    const dy=()=>deep?Math.min(9,h*.025):0;
    const point=(x,y,z)=>[45+(w-87-4*dx())*lift(x)/lift(maxX)+dx()*z,
        h-40-(h-83-4*dy())*(lift(y)-lift(minY))/span-z*dy()];
    function line(x,y,X,Y) {
      ctx.beginPath();ctx.moveTo(x,y);ctx.lineTo(X,Y);ctx.stroke();
    }
    function paint() {
      request=0;
      shift=still.matches?0:shift+(focus-shift)*.18;
      fade=still.matches?1:Math.min(1,fade+.065);
      const color=getComputedStyle(root).color;
      ctx.clearRect(0,0,w,h);
      ctx.strokeStyle=color;ctx.fillStyle=color;
      ctx.font='12px system-ui,sans-serif';ctx.textAlign='left';
      ctx.globalAlpha=.9;ctx.fillText(field.dataset.y,5,17);
      const end=point(maxX,0,0)[0];
      ctx.textAlign='right';ctx.fillText(field.dataset.x,w-25,h-4);
      for (let i=0;i<=4;i++) {
        const tick=lift(minY)+span*i/4,n=Math.round(tick*Math.abs(tick));
        const [x,y]=point(0,n,0);
        ctx.globalAlpha=.72;ctx.fillText(n,x-6,y+4);
        ctx.globalAlpha=.13;line(x,y,end,y);
        if (deep) {
          line(end,y,end+dx()*4,y-dy()*4);
          ctx.globalAlpha=.045;line(end+dx()*4,y-dy()*4,x+dx()*4,y-dy()*4);
        }
        const q=Math.round(maxX*i*i/16),r=point(q,minY,0)[0];
        ctx.textAlign='center';ctx.globalAlpha=.7;ctx.fillText(q,r,h-20);
        ctx.textAlign='right';ctx.globalAlpha=.07;line(r,h-40,r,39+4*dy());
        if (deep) {
          line(r,h-40,r+4*dx(),h-40-4*dy());
          line(r+4*dx(),h-40-4*dy(),r+4*dx(),40);
        }
      }
      const zero=point(0,0,0)[1];
      ctx.globalAlpha=.38;line(45,zero,end,zero);
      for (const p of pts) {
        const depth=p.row.dataset.grade ? +p.row.dataset.grade-1 : 0;
        [p.left,p.top]=point(p.x,p.y,depth);
        p.top=zero+(p.top-zero)*(1-(1-fade)**3);
      }
      for (const track of lines.values()) {
        const focusLine=track.includes(active);
        ctx.globalAlpha=(focusLine ? .93 : .24)*fade;
        ctx.lineWidth=focusLine?2.2:1;
        ctx.strokeStyle=track[0].dye;
        ctx.beginPath();ctx.moveTo(track[0].left,track[0].top);
        for (let i=1;i<track.length;i++) {
          const a=track[i-1],b=track[i];
          const mid=(a.left+b.left)/2;
          ctx.bezierCurveTo(mid,a.top,mid,b.top,b.left,b.top);
        }
        ctx.stroke();
      }
      ctx.lineWidth=1;
      for (const p of pts) {
        const r=p===active?5.3:3.0+.16*(p.z-2.5);
        ctx.globalAlpha=p===active ? .99 : .69*fade;
        ctx.fillStyle=p.dye;
        ctx.beginPath();ctx.arc(p.left,p.top,r,0,Math.PI*2);ctx.fill();
      }
      if (active) {
        const {left:x,top:y,dye}=active;
        ctx.globalAlpha=.67;ctx.strokeStyle=dye;ctx.setLineDash([3,4]);
        const [baseX,baseY]=point(active.x,active.y,0);
        line(45,baseY,baseX,baseY);line(baseX,baseY,baseX,h-40);
        line(baseX,baseY,x,y);ctx.setLineDash([]);
        if (active.row.dataset.grade) {
          ctx.globalAlpha=.98;
          ctx.textAlign='right';
          ctx.fillText('★ '+active.row.dataset.grade,w-12,17);
        }
        ctx.globalAlpha=1;ctx.beginPath();ctx.arc(x,y,9,0,Math.PI*2);ctx.stroke();
        const label=active.row.firstElementChild.textContent;
        ctx.font='600 13px system-ui,sans-serif';
        const left=x>w/2;
        const anchor=left?x-15:x+15;
        ctx.textAlign=left?'right':'left';
        ctx.fillStyle=color;
        const top=Math.max(34,y-9);
        ctx.strokeStyle=getComputedStyle(root).getPropertyValue('--efu-card-bg').trim()||'#fff';
        ctx.lineWidth=3.5;ctx.lineJoin='round';
        ctx.strokeText(label,anchor,top,left?x-31:w-anchor-6);ctx.lineWidth=1;
        ctx.fillText(label,anchor,top,left?x-31:w-anchor-6);
        ctx.fillStyle=dye;ctx.beginPath();ctx.arc(x,y,5,0,Math.PI*2);ctx.fill();
      }
      if (fade<1 || (!still.matches && Math.abs(shift-focus)>.01)) draw();
    }
    function draw() {if (!request) request=requestAnimationFrame(paint);}
    function show(p) {
      if (active!==p) {
        if (active) active.row.classList.remove('focused');
        active=p;
        p.row.classList.add('focused');
        detail.replaceChildren(...Array.from(p.row.children,e=>e.cloneNode(true)));
      }
      draw();
    }
    function nearest(e) {
      const bounds=field.getBoundingClientRect();
      const x=e.clientX-bounds.left,y=e.clientY-bounds.top;
      focus=(x/w-.5)*6;
      let best=Infinity,match=pts[0];
      for (const p of pts) {
        const d=(p.left-x)**2+(p.top-y)**2;
        if (d<best) {best=d;match=p;}
      }
      if (best<42**2) show(match);
      else draw();
    }
    function size() {
      const ratio=Math.min(devicePixelRatio,2);
      w=field.clientWidth;h=field.clientHeight;
      field.width=w*ratio;field.height=h*ratio;
      ctx.setTransform(ratio,0,0,ratio,0,0);draw();
    }
    if (pts.length) {
      field.hidden=detail.hidden=false;
      new ResizeObserver(size).observe(field);size();show(pts[0]);
      field.addEventListener('pointermove',e=>{if (e.pointerType==='mouse') nearest(e);});
      field.addEventListener('click',nearest);
      field.addEventListener('pointerleave',()=>{focus=0;draw();});
      for (const p of pts) {
        p.row.addEventListener('pointermove',e=>{if (e.pointerType==='mouse') show(p);});
        p.row.addEventListener('focusin',()=>show(p));
      }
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

  const marks=deck.dataset.walk?'kibo-walk-'+deck.dataset.walk+'.':'kibo-map-ink.';
  ink(deck,marks,field=>{
    const row=field.closest('[data-loc]');
    pin(row.dataset.loc).classList.toggle('is-faded',!row.querySelector('[data-ink]:not(:checked)'));
  });
  // The public map supplies the interval. A browser clock changes only the
  // local display and, if requested, the marks in this area's own notebook.
  const clock=deck.dataset.walk&&document.querySelector('#walkboard .walk-clock');
  if (clock) {
    const save=first('[data-save]'),out=clock.querySelector('time'),status=clock.querySelector('[role=status]');
    const start=clock.querySelector('[data-finish]'),stop=clock.querySelector('[data-clock-clear]');
    const reset=clock.querySelector('[data-auto-clear]'),key=marks+'due';
    let end=0,timer=0;
    function storeClock() {
      if (!save.checked) return;
      try {
        if (end) localStorage.setItem(key,end+'|'+(reset.checked?1:0));
        else localStorage.removeItem(key);
      } catch {}
    }
    function tick() {
      clearTimeout(timer);
      const left=Math.max(0,Math.ceil((end-Date.now())/1000));
      stop.hidden=!end;
      start.hidden=!!left;
      status.textContent=end&&!left?clock.dataset.ready:'';
      out.textContent=left?[Math.floor(left/3600),Math.floor(left/60)%60,left%60]
        .map(n=>String(n).padStart(2,'0')).join(':'):'';
      if (left) timer=setTimeout(tick,1000);
      else if (end && reset.checked) {
        reset.checked=false;
        if (save.checked) try {
          for (const k of Object.keys(localStorage))
            if (k.startsWith(marks)&&/^\d+$/.test(k.slice(marks.length))) localStorage.removeItem(k);
        } catch {}
        for (const field of all('[data-ink]:checked')) {
          field.checked=false;
          field.dispatchEvent(new Event('change',{bubbles:true}));
        }
        storeClock();
      }
    }
    function readClock() {
      if (save.checked) try {
        const [t,auto]=(localStorage.getItem(key)||'').split('|');
        end=Number.isSafeInteger(+t)&&+t>0?+t:0;
        reset.checked=auto==='1';
      } catch {}
      tick();
    }
    start.addEventListener('click',()=>{end=Date.now()+Number(clock.dataset.seconds)*1000;storeClock();tick();});
    stop.addEventListener('click',()=>{end=0;storeClock();tick();});
    reset.addEventListener('change',storeClock);
    save.addEventListener('change',storeClock);
    window.addEventListener('storage',e=>{if (e.key===key || !e.key) readClock();});
    window.addEventListener('pageshow',e=>{if (e.persisted) readClock();});
    document.addEventListener('visibilitychange',()=>{if (!document.hidden) readClock();});
    clock.hidden=false;
    readClock();
  }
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

// All combat data is server-rendered. This optional plot only projects
// the samples and moves a readout. The full hit log remains keyboard usable.
(() => {
  const chart=document.querySelector('#rot-trace');
  if (!chart) return;
  const c=chart.querySelector('canvas'),ctx=c.getContext('2d');
  if (!ctx) return;
  const pts=c.dataset.points.split(';').map(p=>p.split(',').map(Number));
  if (pts.length<2 || !pts.every(p=>p.length===5 && p.every(Number.isFinite))) return;
  const captions=[...chart.querySelectorAll('figcaption span')],out=chart.querySelector('output');
  const colors=captions.map(el=>getComputedStyle(el).getPropertyValue('--pen').trim());
  const keys=captions.map(el=>el.textContent);
  const end=pts.at(-1)[0],top=[end,Math.max(1,pts.at(-1)[1]),Math.max(1,Number(c.dataset.stance)),100];
  let width,height,x0,x1,pos=pts.length-1,progress=1;
  const short=n=>Number(n.toFixed(n>100?0:n>10?1:2)).toLocaleString();
  const x=(p,k)=>x0+(x1-x0)*p[0]/end+(k-2)*Math.min(12,width/40);
  const y=(p,k)=>height-36-(k-1)*9-(height-72)*Math.min(1,p[k]/top[k]);
  function paint() {
    if (width<50 || !end) return;
    const ink=getComputedStyle(chart).color;
    ctx.clearRect(0,0,width,height);
    ctx.fillStyle=ctx.strokeStyle=ink;
    ctx.lineWidth=1;ctx.font='12px system-ui';ctx.textAlign='center';ctx.lineJoin='round';
    const n=width<430?3:6;
    for (let i=0;i<=n;i++) {
      const s=i*end/n,a=x([s],1),b=x([s],3);
      ctx.beginPath();ctx.moveTo(a,height-36);ctx.lineTo(b,height-54);ctx.lineTo(b,18);
      ctx.globalAlpha=.11;ctx.stroke();ctx.globalAlpha=.78;
      ctx.fillText(short(s)+'s',a+2,height-12);
    }
    for(let i=0;i<=4;i++){
      const yy=height-54-(height-72)*i/4;
      ctx.beginPath();ctx.moveTo(x([0],3),yy);ctx.lineTo(x([end],3),yy);
      ctx.globalAlpha=.11;ctx.stroke();
    }
    ctx.save();
    ctx.beginPath();ctx.rect(0,0,progress*width,height);ctx.clip();
    for(let k=3;k>=1;k--){
      const color=colors[k-1],line=new Path2D();
      let a=x(pts[0],k),b=y(pts[0],k);line.moveTo(a,b);
      for(let i=1;i<pts.length;i++){
        const xp=x(pts[i],k),yp=y(pts[i],k);
        if (k===3 && pts[i-1][4]!==pts[i][4]) line.moveTo(xp,yp);
        else if(k!==3 || Math.abs(yp-b)>height*.18) {
          line.lineTo(xp,b);line.lineTo(xp,yp);
        } else line.lineTo(xp,yp);
        a=xp;b=yp;
      }
      ctx.globalAlpha=.14;ctx.strokeStyle=color;
      ctx.save();ctx.translate(0,3);ctx.lineWidth=2;ctx.stroke(line);ctx.restore();
      ctx.lineWidth=k===1?2.5:1.8;ctx.globalAlpha=.96;ctx.stroke(line);
      const p=pts[pos];
      ctx.beginPath();ctx.arc(x(p,k),y(p,k),7,0,2*Math.PI);ctx.fillStyle=color;ctx.globalAlpha=.16;ctx.fill();
      ctx.beginPath();ctx.arc(x(p,k),y(p,k),3.5,0,2*Math.PI);ctx.globalAlpha=1;ctx.fill();
    }
    ctx.restore();ctx.globalAlpha=1;
  }
  function select(i) {
    pos=Math.max(0,Math.min(pts.length-1,i));
    const p=pts[pos];
    out.textContent=Number(p[0].toFixed(2))+' s　'+keys.map((t,j)=>t+(j===2?' #'+p[4]:'')+' '+short(p[j+1])).join(' · ');
    paint();
  }
  function size(){
    width=c.clientWidth;height=c.clientHeight;
    const d=Math.min(2,devicePixelRatio||1);
    c.width=Math.round(width*d);c.height=Math.round(height*d);ctx.setTransform(d,0,0,d,0,0);
    x0=35;x1=width-27;select(pos);
  }
  function focus(e){
    const offset=e.clientX-c.getBoundingClientRect().left;
    let i=0;
    for(let j=1;j<pts.length;j++) if(Math.abs(x(pts[j],2)-offset)<Math.abs(x(pts[i],2)-offset))i=j;
    select(i);
  }
  c.addEventListener('pointermove',focus,{passive:true});
  c.addEventListener('pointerdown',focus,{passive:true});
  c.addEventListener('keydown',e=>{
    if(!['Home','End','ArrowRight','ArrowLeft'].includes(e.key))return;
    e.preventDefault();select(e.key==='Home'?0:e.key==='End'?pts.length-1:pos+(e.key==='ArrowLeft'?-1:1));
  });
  chart.hidden=false;size();
  if(typeof ResizeObserver!=='undefined')new ResizeObserver(size).observe(c);
  else addEventListener('resize',size,{passive:true});
  if(!matchMedia('(prefers-reduced-motion: reduce)').matches && 'IntersectionObserver' in window) {
    const io=new IntersectionObserver(es=>{
      if(!es[0].isIntersecting)return;
      io.disconnect();
      const start=performance.now();
      function reveal(now){progress=1-Math.pow(1-Math.min(1,Math.max(0,now-start)/570),3);paint();if(progress<1)requestAnimationFrame(reveal);}
      requestAnimationFrame(reveal);
    });
    io.observe(c);
  }
})();

// The server has already ordered and labelled this sheet. These controls only
// select checkboxes, submit the visible form and export its current appearance.
(() => {
  const form=document.getElementById('tier-maker');
  if (!form) return;
  const $=key=>form.querySelector('[data-'+key+']'),link=$('share'),result=$('board-result');
  const key='kibo.tiers.'+form.elements.region.value+'.'+form.elements.kind.value;
  const open=$('board-open'),save=$('board-save'),forget=$('board-forget');
  function restore(){
    try {
      const item=localStorage.getItem(key),url=item && new URL(item,location.href);
      const ok=url && url.origin===location.origin && url.pathname==='/atlas' &&
        url.searchParams.get('calc')==='tiers' && url.searchParams.get('kind')===form.elements.kind.value;
      if(ok)open.href=url.pathname+url.search+'#my-board';
      open.hidden=forget.hidden=!ok;
      save.hidden=false;
    } catch { save.hidden=true; }
  }
  restore();
  save.onclick=()=>{try{localStorage.setItem(key,link.getAttribute('href'));restore();result.textContent=result.dataset.saved;}catch{save.hidden=true;}};
  forget.onclick=()=>{try{localStorage.removeItem(key);restore();result.textContent=result.dataset.removed;}catch{forget.hidden=true;}};
  if(navigator.clipboard)link.onclick=async e=>{
    e.preventDefault();
    try { await navigator.clipboard.writeText(link.href);result.textContent=result.dataset.copy; }
    catch { result.textContent=link.href;const r=document.createRange();r.selectNodeContents(result);
      const sel=getSelection();sel.removeAllRanges();sel.addRange(r); }
  };
  let held;
  form.addEventListener('dragstart',e=>{
    held=e.target.closest('[data-tile] label')?.querySelector('input');
    if (!held) return;
    e.dataTransfer.effectAllowed='move';e.dataTransfer.setData('text/plain','');
  });
  const clear=()=>{for(const x of form.querySelectorAll('[data-drop]'))delete x.dataset.drop;};
  form.addEventListener('dragend',()=>{held=null;clear();});
  form.addEventListener('dragover',e=>{
    if (!held) return;
    const band=e.target.closest('.tier-band,.tier-bar button');
    if (!band || band.hasAttribute('data-drop')) { if (band) e.preventDefault();else clear();return; }
    e.preventDefault();clear();band.dataset.drop='';
  });
  form.addEventListener('drop',e=>{
    const target=e.target.closest('.tier-band')?.querySelector('[data-move]') || e.target.closest('.tier-bar button');
    if (!held || !target) return;
    e.preventDefault();held.checked=true;held=null;clear();form.requestSubmit(target);
  });
  const png=$('board-png');
  if (!HTMLCanvasElement.prototype.toBlob) return;
  png.hidden=false;
  png.onclick=async ()=>{
    png.disabled=true;
    try {
      const sheet=document.querySelector('#my-board');
      const lines=Array.from(sheet.querySelectorAll('.tier-band'),r=>({
        text:r.querySelector('button').textContent,ink:r.style.getPropertyValue('--ink'),
        tiles:Array.from(r.querySelectorAll('[data-tile]'))
      }));
      const canvas=document.createElement('canvas'),col=10,step=102;
      canvas.width=1190;canvas.height=138+lines.reduce((sum,r)=>sum+18+step*Math.max(1,Math.ceil(r.tiles.length/col)),0);
      const ctx=canvas.getContext('2d');
      const box=(x,y,w,h,color)=>{ctx.fillStyle=color;ctx.fillRect(x,y,w,h);};
      const text=(s,x,y,size,color,width,align='center')=>{
        ctx.textAlign=align;ctx.fillStyle=color;ctx.font='600 '+size+'px system-ui,sans-serif';ctx.fillText(s,x,y,width);
      };
      const draw=async (tile,x,y)=>{
        const img=tile.querySelector('img');
        if (img) {
          try {
            const picture=new Image();picture.crossOrigin='anonymous';picture.referrerPolicy='no-referrer';picture.src=img.src;
            await Promise.race([picture.decode(),new Promise(done=>setTimeout(done,4800))]);
            if(picture.naturalWidth)ctx.drawImage(picture,x-35,y+3,70,70);
          } catch {}
        }
        text(tile.querySelector('input').getAttribute('aria-label'),x,y+94,17,'#25394c',98);
      };
      box(0,0,canvas.width,canvas.height,'#fbfaf6');
      text(document.title.split(/[|｜]/).at(-1).trim(),40,38,18,'#286459',620,'left');
      text(sheet.querySelector('h3').textContent,40,81,29,'#25394c',900,'left');
      text(sheet.querySelector('small').textContent,1145,80,21,'#286459',170,'right');
      let y=108;
      const queue=[];
      for (const row of lines) {
        const h=18+step*Math.max(1,Math.ceil(row.tiles.length/col));
        box(28,y,1134,h-4,row.ink+'0d');box(28,y,118,h-4,row.ink+'27');box(28,y,4,h-4,row.ink);
        const name=Array.from(row.text);
        if(name.length>5){text(name.slice(0,5).join(''),86,y+h/2-9,21,'#24374a',100);text(name.slice(5).join(''),86,y+h/2+21,21,'#24374a',100);}
        else text(row.text,86,y+h/2+9,29,'#24374a',100);
        row.tiles.forEach((tile,i)=>queue.push([tile,195+i%col*step,y+4+Math.floor(i/col)*step]));
        y+=h;
      }
      await Promise.all(Array.from({length:6},async()=>{while(queue.length)await draw(...queue.shift());}));
      const blob=await new Promise(done=>canvas.toBlob(done));
      if(blob) {
        const a=document.createElement('a');a.download='AzurPromilia-'+form.elements.kind.value+'.png';
        a.href=URL.createObjectURL(blob);a.click();setTimeout(()=>URL.revokeObjectURL(a.href),30000);
        result.textContent=result.dataset.picture;
      }
    } finally { png.disabled=false; }
  };
})();

// Render a copy of the visible route. Pin positions and order come directly
// from the native page, including any changes of starting point.
(() => {
  const button=document.querySelector('[data-route-png]');
  if (!button || !HTMLCanvasElement.prototype.toBlob) return;
  const sheet=button.closest('#orchard'),map=sheet.querySelector('.map-scene img');
  if(!map)return;
  button.hidden=false;
  button.onclick=async()=>{
    button.disabled=true;
    try {
      await map.decode();
      const page=document.createElement('canvas'),c=page.getContext('2d');
      page.width=1280;page.height=1620;c.fillStyle='#fcfbf6';c.fillRect(0,0,page.width,page.height);
      c.fillStyle='#183e42';c.font='600 36px system-ui';c.fillText(map.alt,48,67,596);
      c.textAlign='right';c.font='500 23px system-ui';c.fillText('Project ALE  ·  '+sheet.querySelector('h3').textContent,1230,67,558);
      c.drawImage(map,30,100,1220,1220);
      const points=[...sheet.querySelectorAll('.map-pin')],loc=p=>{
        const [x,y]=p.dataset.at.split('%').join('').split(',').map(Number);return [30+12.2*x,100+12.2*y];
      };
      c.beginPath();
      for (const p of points)c.lineTo(...loc(p));
      c.lineWidth=8;c.strokeStyle='#355a66';c.stroke();
      c.lineWidth=4;c.strokeStyle='#fff1af';c.stroke();
      points.forEach((p,i)=>{
        const [x,y]=loc(p);
        c.beginPath();c.arc(x,y,22,0,Math.PI*2);c.fillStyle=i?'#17494b':'#913a25';c.fill();c.strokeStyle='white';c.lineWidth=3;c.stroke();
        c.fillStyle='white';c.textAlign='center';c.font='600 24px system-ui';c.fillText(i+1,x,y+8);
        c.textAlign='left';c.fillStyle='#153f47';c.font='600 27px system-ui';
        c.fillText((i+1)+'   '+p.title,55+610*(i%2),1385+Math.floor(i/2)*58,570);
      });
      const image=await new Promise(done=>page.toBlob(done));
      if (!image)throw Error();
      const a=document.createElement('a');
      a.href=URL.createObjectURL(image);a.download='AzurPromilia-'+map.alt+'.png';a.click();
      setTimeout(()=>URL.revokeObjectURL(a.href),30000);
    } catch {window.print();}
    finally {button.disabled=false;}
  };
})();
