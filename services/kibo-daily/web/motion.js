// Presentation only. No tracking, storage or dependency on the reporting API.
(() => {
  'use strict';
  const calm = matchMedia('(prefers-reduced-motion: reduce)');
  const mouse = matchMedia('(any-pointer: fine)');
  const all = selector => document.querySelectorAll(selector);
  // Reveal only the selected, server-prepared player. Removing the frame
  // also stops playback on close, when reading a different item or on return.
  const screens = all('details.clip-player');
  if (screens.length) {
    const show = el => {
      const panel = el.querySelector('.clip-frame');
      if (!el.open) {
        panel.replaceChildren();
        el.classList.remove('film-ready');
      } else if (!panel.firstChild) {
        const frame = el.querySelector('template').content.firstElementChild.cloneNode(true);
        frame.addEventListener('load', () => {
          if (el.open && panel.contains(frame)) el.classList.add('film-ready');
        }, {once:true});
        panel.append(frame);
      }
    };
    screens.forEach(el => {
      el.addEventListener('toggle', () => show(el));
      if (el.open) show(el);
    });
    addEventListener('hashchange', () => screens.forEach(el => {
      if (el.open && el.closest('.local-edition:not(:target)')) el.open = false;
    }));
    addEventListener('pagehide', () => screens.forEach(el => {
      if (el.open) { el.open=false; show(el); }
    }));
  }
  // The opening scene can rest on a single frame without interrupting a
  // reader's slide show or date replay. One timer, only while in view.
  // Return navigation on deliberate upward scroll. Never move an open
  // control, or move focus when space is reclaimed for the article.
  // The grip only changes the height of the native search sheet. Never
  // capture a gesture that starts on a field, a result, or the document.
  const sheet=document.querySelector('.atlas-finder');
  if (sheet) {
    const grip=sheet.querySelector('label[for=finder-height]');
    const toggle=sheet.querySelector('#finder-height');
    let drag,skip=false;
    const release=(e,commit)=>{
      if(!drag||e.pointerId!==drag.id)return;
      const offset=e.clientY-drag.y;
      skip=drag.moved;
      if(commit&&Math.abs(offset)>26)toggle.checked=offset<0;
      drag=undefined;
      sheet.classList.remove('resizing');
      sheet.style.removeProperty('--sheet-y');
    };
    grip?.addEventListener('pointerdown',e=>{
      if(!e.isPrimary||e.button!==0||drag)return;
      skip=false;
      drag={id:e.pointerId,y:e.clientY,moved:false};
      grip.setPointerCapture(e.pointerId);
    });
    grip?.addEventListener('pointermove',e=>{
      if(!drag||e.pointerId!==drag.id)return;
      const offset=drag.y-e.clientY;
      if(!drag.moved&&Math.abs(offset)<6)return;
      drag.moved=true;
      if(calm.matches)return;
      sheet.classList.add('resizing');
      sheet.style.setProperty('--sheet-y',offset+'px');
    });
    grip?.addEventListener('pointerup',e=>release(e,true));
    for(const ev of ['pointercancel','lostpointercapture'])
      grip?.addEventListener(ev,e=>release(e,false));
    grip?.addEventListener('click',e=>{
      if(skip&&e.detail)e.preventDefault();
      skip=false;
    });
  }
  const nav=document.querySelector('#nav');
  if (nav) {
    let origin=scrollY, shown=false;
    function reach() {
      const now=scrollY;
      if (now<=320 || calm.matches) {
        nav.classList.remove('reading-nav','recalled');
        shown=false;
        origin=now;
        return;
      }
      if (!nav.classList.contains('reading-nav')) {
        nav.classList.add('reading-nav');
        shown=['#view','#entries','#sources'].includes(location.hash);
        nav.classList.toggle('recalled',shown);
        origin=now;
      }
      if (nav.matches(':has(:focus-visible,details[open],#nav-toggle:checked)') ||
          mouse.matches && nav.matches(':hover')) { origin=now; return; }
      const delta=now-origin;
      if (shown ? delta>60:delta< -42) {
        shown=!shown;
        nav.classList.toggle('recalled',shown);
        origin=now;
      } else if (shown ? delta<0:delta>0) origin=now;
    }
    // Keep navigation reachable after jumping directly into an article.
    document.addEventListener('pointermove',e=>{
      if (!shown && e.pointerType==='mouse' && e.clientY<=12 && nav.classList.contains('reading-nav')) {
        origin=scrollY;
        shown=true;
        nav.classList.add('recalled');
      }
    },{passive:true});
    const menu=nav.querySelector('#nav-toggle'), languages=nav.querySelector('.language');
    const collapse=()=>{
      if (menu) menu.checked=false;
      if (languages) languages.open=false;
    };
    menu?.addEventListener('change',()=>{if(menu.checked&&languages)languages.open=false;});
    languages?.addEventListener('toggle',()=>{if(languages.open&&menu)menu.checked=false;});
    document.addEventListener('keydown',e=>{
      if (e.key!=='Escape' || (!menu?.checked && !languages?.open)) return;
      const button=menu?.checked?menu:languages.querySelector('summary');
      collapse();
      button?.focus({preventScroll:true});
    });
    document.addEventListener('click',e=>{
      if(!nav.contains(e.target) || e.target.closest('.site-page')) collapse();
    });
    window.addEventListener('pagehide',collapse);
    window.addEventListener('scroll',reach,{passive:true});
    window.addEventListener('pageshow',reach);
    calm.addEventListener('change',reach);
    reach();
  }

  const cover = document.querySelector('.landscape,.post-bg,.archive-cover');
  let settling;
  function wakeCover() {
    if (settling || !cover || calm.matches || document.hidden || cover.classList.contains('resting')) return;
    cover.classList.remove('settled');
    settling=setTimeout(() => {
      cover.classList.add('settled');
      settling=0;
    },8500);
  }
  function syncCover() {
    clearTimeout(settling);
    settling=0;
    wakeCover();
  }
  cover?.addEventListener('pointermove',wakeCover,{passive:true});
  cover?.addEventListener('change',syncCover);
  calm.addEventListener('change',syncCover);
  const sleep = () => {
    document.documentElement.classList.toggle('resting',document.hidden);
    syncCover();
  };
  document.addEventListener('visibilitychange', sleep);
  sleep();
  const players = new WeakMap();
  const visible = new IntersectionObserver(entries => {
    for (const e of entries) {
      const sleeping=!e.isIntersecting || (e.target===cover && e.intersectionRatio<.12);
      if (sleeping===e.target.classList.contains('resting')) continue;
      e.target.classList.toggle('resting', sleeping);
      if (e.target===cover) syncCover();
      players.get(e.target)?.();
    }
  },{threshold:[0,.12]});
  all('.orbit,.replay,.hour-plot,.hour-chart,.slides,.post-bg,.archive-cover,.landscape,.ridge,' +
      '.home-center-content,.overview,.byline,.card-info,.region').forEach(node => visible.observe(node));

  // A duplicate strip of the illustrated index below it. The named links
  // remain still and usable without animation, JS or a pointing device.
  for (const reel of all('.egg-reel')) {
    reel.hidden=false;
    visible.observe(reel);
  }

  // Compare the two portraits already shown on the evolution path.
  // Keep the path intact if an art provider is offline.
  for (const panel of all('.stage-compare')) {
    const source=[...panel.previousElementSibling.querySelectorAll('img')];
    const images=[...panel.querySelectorAll('img')];
    const names=panel.querySelectorAll('nav a'), cut=panel.querySelector('input[type=range]');
    const divide=()=>panel.style.setProperty('--cut',cut.value+'%');
    function display() {
      const pair=panel.querySelector('input:checked')?.dataset;
      const left=Number(pair?.before || 0), right=Number(pair?.after || 1);
      images.forEach((image,i)=>{
        image.hidden=names[i].hidden=i!==left && i!==right;
        image.className=i===left?'earlier':'later';
      });
      cut.setAttribute('aria-label',panel.querySelector('small').textContent+' · '+
        names[left].textContent+' / '+names[right].textContent);
      divide();
    }
    function ready() {
      if (images.length!==source.length || !source.every(image=>image.naturalWidth)) return;
      panel.hidden=false;
      display();
    }
    for (const photo of source) if (!photo.complete) photo.addEventListener('load',ready,{once:true});
    for (const img of images) img.addEventListener('error',()=>{ panel.hidden=true; },{once:true});
    cut.addEventListener('input',divide);
    panel.addEventListener('change',display);
    ready();
  }

  // Advance the server-rendered frames one at a time. A single wake-up at
  // the next cut replaces dozens of continuously interpolated hidden layers.
  // Native radios, date order and the CSS-only player are left untouched.
  function project(root,frames,control,period,hold,onScene) {
    if (!control || frames.length<2 || !(period>0)) return;
    let timer,deadline,remaining=period,index=-1;
    const show=next=>{
      frames[index]?.forEach(node=>node.classList.remove('in-frame'));
      index=next;
      frames[index]?.forEach(node=>node.classList.add('in-frame'));
      onScene?.(frames[index]?.[0]);
    };
    function sync() {
      if (timer) {
        clearTimeout(timer);
        timer=0;
        remaining=Math.max(0,deadline-performance.now());
      }
      if (!control.checked || calm.matches) {
        root.classList.remove('paging');
        show(-1);
        remaining=period;
        return;
      }
      if (index<0) {
        show(0);
        root.classList.add('paging');
      }
      if (document.hidden || root.classList.contains('resting') ||
          (hold ? hold.checked : (mouse.matches && root.matches(':hover')) || root.matches(':has(a:focus-visible)'))) return;
      deadline=performance.now()+remaining;
      timer=setTimeout(()=>{
        timer=0;
        remaining=period;
        show((index+1)%frames.length);
        sync();
      },remaining);
    }
    players.set(root,sync);
    document.addEventListener('visibilitychange',sync);
    calm.addEventListener('change',sync);
    root.addEventListener('change',sync);
    if (hold) root.addEventListener('reset',()=>requestAnimationFrame(sync));
    else for (const event of ['pointerenter','pointerleave','focusin','focusout'])
      root.addEventListener(event,sync);
    sync();
  }
  for (const root of all('.replay')) {
    const frames=[...root.querySelectorAll('.moment')].map((scene,i)=>
      [scene,...root.querySelectorAll('label[for="still-'+i+'"]')]);
    for (const edge of root.querySelectorAll('.thread em')) {
      const frame=frames[Number(edge.style.getPropertyValue('--slot'))+1];
      if (!frame) continue;
      edge.append(document.createElement('span'));
      frame.push(edge);
    }
    const beat=parseFloat(getComputedStyle(root).getPropertyValue('--beat'));
    // Preserve the eye's place when changing days. Match the server's
    // series keys, even on a tie. No interpolated counts or additional days.
    const radios=[...root.querySelectorAll('input[id^="still-"]')];
    let old;
    const key=el=>[...el.classList].find(c=>c.startsWith('series-'));
    const active=new Map();
    function reorder(scene) {
      scene??=frames[radios.findIndex(r=>r.checked)]?.[0];
      if (scene===old) return;
      const from=old;
      old=scene;
      const slide=from && scene && !calm.matches && !document.hidden &&
        !root.classList.contains('resting') && root.querySelector('#breakdown:checked');
      const shifts=[];
      if (slide) for (const row of scene.querySelectorAll('.lane')) {
        const prev=from.querySelector('.'+key(row));
        if (!prev || !row.animate) continue;
        const dy=prev.getBoundingClientRect().top-row.getBoundingClientRect().top;
        if (Math.abs(dy)>1) shifts.push([row,dy]);
      }
      for (const anim of active.values()) anim.cancel();
      active.clear();
      for (const [row,dy] of shifts) {
        const anim=row.animate([{translate:'0 '+dy+'px',opacity:.56},{translate:'0 0',opacity:1}],
          {duration:450,easing:'cubic-bezier(.19,.73,.3,1)'});
        active.set(row,anim);
        anim.onfinish=()=>{ if (active.get(row)===anim) active.delete(row); };
      }
    }
    project(root,frames,root.querySelector('#follow'),beat*1000,root.querySelector('#hold'),reorder);
  }
  for (const root of all('.home-center-content')) {
    const frames=[...root.querySelectorAll('.home-center-banner-item')].map((scene,i)=>
      root.querySelectorAll('.story-'+(i+1)+',label[for=select-'+(i+1)+']'));
    project(root,frames,root.querySelector('#auto-focus'),6000);
  }

  // Keep the native navigation and submit buttons intact. Only paint a
  // wait state if the request outlasts a tap. A returned page clears it.
  const search='form:is(.atlas-search,.cal,.lookup,.incubator,.draw-dates,.study-form),.atlas-finder form';
  let pending,late,stale;
  function idle() {
    clearTimeout(late);
    clearTimeout(stale);
    pending?.remove();
    pending=null;
  }
  document.addEventListener('submit',e=>{
    idle();
    if (!e.target.matches(search) || calm.matches) return;
    const b=e.submitter||e.target.querySelector('button:not([type=button])');
    if (!b) return;
    late=setTimeout(()=>{
      if (e.defaultPrevented || calm.matches || document.hidden) return;
      pending=document.createElement('i');
      pending.className='turning-page';
      pending.setAttribute('aria-hidden','true');
      b.append(pending);
      stale=setTimeout(idle,9000);
    },160);
  });
  window.addEventListener('pageshow',idle);
  window.addEventListener('pagehide',idle);
  window.addEventListener('focus',idle);
  document.addEventListener('input',idle);
  document.addEventListener('keydown',e=>{if(e.key==='Escape')idle();});

  // A single-column stack, only while the entire illustration, credits and
  // actions fit. Long translations, enlarged text and keyboard navigation
  // retain the ordinary document flow.
  for (const pile of all('.plans.team,.plans.build')) {
    const cards=Array.from(pile.children);
    if (cards.length<2 || !window.ResizeObserver || !CSS.supports('overflow','clip')) continue;
    for (const card of cards) {
      const frame=document.createElement('div');
      frame.className='page-track';
      card.before(frame);
      frame.append(card);
    }
    const measure=()=>{
      const fits=!calm.matches && cards.every(card=>
        card.offsetWidth>pile.clientWidth*.94 && card.offsetHeight<innerHeight-230);
      pile.classList.toggle('layered',fits);
    };
    const sizes=new ResizeObserver(measure);
    for(const card of cards)sizes.observe(card);
    window.addEventListener('resize',measure,{passive:true});
    calm.addEventListener('change',measure);
    measure();
  }

  // Keep the game scene and the link available when an external site
  // declines a thumbnail. Only use the server-paired second photo.
  all('.still img,.atlas img,.egg-tile img,.breeder img,.recent-post-item img').forEach(img=>{
    if (!img.complete && !calm.matches) {
      const done=()=>img.classList.remove('unfolding-image');
      img.addEventListener('load',done,{once:true});
      img.addEventListener('error',done,{once:true});
      img.classList.add('unfolding-image');
    }
    const fallback=()=>{
      const url=img.dataset.altSrc;
      if(!url) return img.classList.add('missing');
      delete img.dataset.altSrc;
      img.addEventListener('error',()=>img.classList.add('missing'),{once:true});
      img.src=url;
    };
    if (img.complete && !img.naturalWidth) fallback();
    else img.addEventListener('error',fallback,{once:true});
  });

  // The tray is a second view of printed cells. No measurements, selection or
  // ordering leave this document. The source table itself never moves.
  // Preserve the order including temporarily absent cards. Independent
  // notices allow undo in any order. Drop expired entries from that order.
  for (const list of all('.staff-list')) {
    const holder=list.previousElementSibling,rail=holder.querySelector('.staff-picked');
    const stack=list.parentElement.closest('fieldset')?.querySelector('.staff-stack');
    if (!rail || !stack) continue;
    const order=[],removed=new Map();
    function dismiss(card) {
      const notice=removed.get(card);
      if(!notice)return;
      clearTimeout(notice.timer);
      notice.row.remove();
      removed.delete(card);
      order.splice(order.indexOf(card),1);
    }
    function offer(card,label,restore) {
      if(removed.size>=3)dismiss(removed.keys().next().value);
      const row=document.createElement('div'),text=document.createElement('span'),undo=document.createElement('button');
      row.className='staff-restore';
      text.textContent=label+' · '+stack.dataset.removed;
      undo.type='button';undo.textContent=stack.dataset.undo;
      undo.setAttribute('aria-label',undo.textContent+' · '+label);
      row.append(text,undo);
      stack.append(row);
      function apply() {
        if (!removed.has(card))return;
        const i=order.indexOf(card);
        dismiss(card);
        order.splice(i,0,card);
        restore(order.slice(i+1).find(item=>item.isConnected));
      }
      undo.onclick=apply;
      // A genuine tap immediately after a swipe can lose its click during
      // scrolling. Accept only a touch both started and released on undo.
      undo.addEventListener('touchend',e=>{
        if(e.touches.length||e.changedTouches.length!==1||!e.cancelable)return;
        const r=undo.getBoundingClientRect(),p=e.changedTouches[0];
        if(p.clientX<r.left||p.clientX>r.right||p.clientY<r.top||p.clientY>r.bottom)return;
        e.preventDefault();apply();
      },{passive:false});
      const notice={row};
      removed.set(card,notice);
      const expire=()=>{
        if(row.matches(':focus-within')||(mouse.matches && row.matches(':hover')))
          notice.timer=setTimeout(expire,1700);
        else dismiss(card);
      };
      notice.timer=setTimeout(expire,9000);
    }
    const button=(title,mark)=>{
      const b=document.createElement('button');
      b.type='button';b.title=title;b.setAttribute('aria-label',title);b.textContent=mark;
      return b;
    };
    const shift=(card,at)=>{
      const siblings=[...rail.children],from=siblings.indexOf(card);
      if(at===from||at<0||at>=siblings.length)return;
      const offset=siblings.map(el=>el.getBoundingClientRect().left);
      const active=document.activeElement;
      rail.insertBefore(card,at>from?siblings[at].nextSibling:siblings[at]);
      const ordered=[...rail.children];
      for(let i=0;i<order.length;i++)if(!removed.has(order[i]))order[i]=ordered.shift();
      if(card.contains(active))active.focus({preventScroll:true});
      if(!calm.matches)siblings.forEach((el,i)=>{
        const delta=offset[i]-el.getBoundingClientRect().left;
        if(delta&&el.animate)el.animate([{translate:delta+'px 0'},{translate:'0 0'}],{duration:270,easing:'ease-out'});
      });
    };
    for(const row of list.querySelectorAll('tbody tr')) {
      const name=row.cells[0], label=name.textContent.trim();
      const add=button(list.dataset.add+' · '+label,'+');
      add.className='staff-add';
      name.append(add);
      const face=document.createElement('div'), card=document.createElement('div');
      card.className='pinned-pet'; face.className='pin-front';
      const grip=button(list.dataset.grip+' · '+label,'⠿'), drop=button(list.dataset.drop+' · '+label,'−');
      grip.className='pin-grip';
      const caption=document.createElement('strong');
      caption.textContent=label;
      face.append(grip,caption,drop);
      const art=name.querySelector('img');
      if (art) face.append(art.cloneNode());
      for(const field of row.querySelectorAll('.staff-range')){
        const text=document.createElement('div');
        text.className='staff-range';
        text.setAttribute('title',list.querySelector('thead tr').cells[field.cellIndex].innerText);
        for(const part of field.children)text.append(part.cloneNode(true));
        face.append(text);
      }
      const action=button(list.dataset.drop+' · '+label,list.dataset.remove);
      action.className='pin-extra';action.inert=true;
      card.append(action,face);
      function reveal(open){
        card.classList.toggle('peek',open);action.inert=!open;
      }
      function put(before,focus){
        reveal(false);
        holder.hidden=false;
        rail.insertBefore(card,before?.parentNode===rail?before:null);
        add.setAttribute('aria-pressed','true');add.textContent='−';
        add.title=list.dataset.drop+' · '+label;add.setAttribute('aria-label',add.title);
        if(focus)grip.focus({preventScroll:true});
        const x=card.offsetLeft;
        if(x<rail.scrollLeft||x+card.offsetWidth>rail.scrollLeft+rail.clientWidth)
          rail.scrollLeft=x;
        if(!calm.matches)card.animate?.([{opacity:0,scale:'.9'},{opacity:1,scale:'1'}],{duration:230});
      }
      function remove(){
        if(card.contains(document.activeElement))add.focus({preventScroll:true});
        card.remove();holder.hidden=!rail.children.length;
        add.setAttribute('aria-pressed','false');add.textContent='+';
        add.title=list.dataset.add+' · '+label;add.setAttribute('aria-label',add.title);
        offer(card,label,next=>put(next,true));
      }
      add.setAttribute('aria-pressed','false');
      add.onclick=()=>{
        if(card.isConnected)return remove();
        dismiss(card);
        order.push(card);
        put(null,false);
      };
      action.onclick=drop.onclick=remove;
      grip.onkeydown=e=>{
        if(e.key!=='ArrowLeft'&&e.key!=='ArrowRight')return;
        e.preventDefault();
        shift(card,[...rail.children].indexOf(card)+(e.key==='ArrowLeft'?-1:1));
        grip.focus({preventScroll:true});
        card.scrollIntoView({block:'nearest',inline:'nearest'});
      };
      let drag;
      const finish=(e,commit)=>{
        if(!drag||e.pointerId!==drag.id)return;
        const dx=e.clientX-drag.x, move=drag.move,open=drag.open;
        drag=null;card.classList.remove('in-hand');face.style.removeProperty('translate');
        if(!commit)return reveal(open);
        if(move) {
          const start=[...rail.children].indexOf(card);
          shift(card,Math.max(0,Math.min(rail.children.length-1,start+Math.round(dx/(card.offsetWidth+10)))));
        } else if(dx< -card.offsetWidth*.63){
          reveal(false);
          if(calm.matches||!face.animate)return remove();
          const end=face.animate([{translate:dx+'px 0'},{translate:'-106% 0',opacity:0}],{duration:155});
          end.onfinish=()=>{if(card.isConnected)remove();};
        } else reveal(open?dx<23:dx< -28);
      };
      face.onpointerdown=e=>{
        if(!e.isPrimary||e.button||e.target===drop)return;
        drag={id:e.pointerId,x:e.clientX,move:e.target===grip,open:card.classList.contains('peek')};
        face.setPointerCapture(e.pointerId);
        card.classList.add('in-hand');
      };
      face.onpointermove=e=>{
        if(drag&&e.pointerId===drag.id)face.style.translate=(e.clientX-drag.x)+'px 0';
      };
      face.onpointerup=e=>finish(e,true);
      face.onlostpointercapture=face.onpointercancel=e=>finish(e,false);
    }
  }

  // A single response at the checked row. Never fire when reloading saved marks.
  document.getElementById('journal')?.addEventListener('change', e => {
    const check=e.target;
    if (calm.matches || !e.isTrusted || !check.matches('.honor-line [data-ink]:checked')) return;
    const host=check.parentElement;
    if (!host.animate || !host.offsetWidth || host.offsetParent===null) return;
    host.querySelectorAll('.ink-star').forEach(star=>star.remove());
    for (let i=0;i<7;i++) {
      const a=i*2*Math.PI/7, r=i%2?27:32;
      const star=document.createElement('i');
      star.className='ink-star';
      star.setAttribute('aria-hidden','true');
      star.textContent=i%2?'✦':'✧';
      host.append(star);
      const flight=star.animate([
        {transform:'translate(0,0) scale(.2)',opacity:0},
        {opacity:1,offset:.2},
        {transform:'translate('+Math.round(Math.cos(a)*r)+'px,'+Math.round(Math.sin(a)*r)+'px) rotate(64deg) scale(.68)',opacity:0}
      ],{duration:390+18*i,easing:'cubic-bezier(.22,.61,.36,1)'});
      flight.onfinish=flight.oncancel=()=>star.remove();
    }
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
  // Section order can change at a breakpoint. Use the rendered position,
  // and a thin reading line so neighbouring headings never light together.
  if (contents.size) {
    let reading, last;
    function watchSections() {
      reading?.disconnect();
      const line=Math.round(innerHeight*.29);
      reading=new IntersectionObserver(()=>{
        let next, top=-Infinity;
        for (const [block,link] of contents) {
          const r=block.getBoundingClientRect();
          if (r.height && r.top<=line+1 && r.top>top) { next=link; top=r.top; }
        }
        if (last===next) return;
        last?.classList.remove('reading');
        next?.classList.add('reading');
        if (last && next && next.offsetWidth && !calm.matches)
          next.animate([{translate:'0 '+(last.offsetTop-next.offsetTop)+'px'},{translate:'0 0'}],
            {duration:380,easing:'cubic-bezier(.2,.83,.26,1)',pseudoElement:'::after'});
        last=next;
      },{rootMargin:-line+'px 0px '+(line+1-innerHeight)+'px 0px'});
      for (const section of contents.keys()) reading.observe(section);
    }
    watchSections();
    window.addEventListener('resize',watchSections);
  }

  const reveal = new IntersectionObserver(entries => {
    for (const {target,isIntersecting} of entries) if (isIntersecting) {
      reveal.unobserve(target);
      if (calm.matches) continue;
      target.animate([{clipPath:'inset(0 0 92% 0)',translate:'0 9px'},
                      {clipPath:'inset(-5% -5% -5% -5%)',translate:'0 0'}],
                     {duration:600,easing:'cubic-bezier(.22,1,.36,1)'});
    }
  });
  all('.panel-title h2,.press-heading h2,.study-heading h2,.atlas h2,.footer-title').forEach(el => reveal.observe(el));

  // Use real line boxes so a wrapped title reveals at the printed line breaks.
  // The heading remains a single, selectable string in all three languages.
  const title=document.querySelector('.chapter-copy h1');
  if (title && !calm.matches) {
    const range=document.createRange();
    range.selectNodeContents(title);
    const rows=[...range.getClientRects()];
    if (rows.length>1) {
      const bottom=title.getBoundingClientRect().bottom;
      const frames=[{clipPath:'inset(0 -5% 100%)'}];
      for(const row of rows.slice(0,-1)) frames.push({clipPath:'inset(0 -5% '+(bottom-row.bottom)+'px)'});
      frames.push({clipPath:'inset(0 -5% -10%)'});
      title.animate(frames,{duration:760,easing:'cubic-bezier(.16,.66,.33,1)'});
    }
  }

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
  // A single glint follows an existing cubic. Give the compositor a short
  // flight once, without animating the canvas or bridging an unpublished day.
  function glint(canvas,hue,points) {
    if (calm.matches || document.hidden) return;
    const star=document.createElement('span');
    star.className='seam-light';
    star.setAttribute('aria-hidden','true');
    star.style.color=hue;
    star.style.left=canvas.offsetLeft+'px';
    star.style.top=canvas.offsetTop+'px';
    const frames=[];
    for (let k=0;k+3<points.length;k+=3) {
      const [a,b,c,d]=points.slice(k,k+4);
      const n=points.length>16 ? 10 : 32;
      for (let j=k ? 1 : 0;j<=n;j++) {
        const t=j/n,s=1-t;
        const at=i=>s*s*s*a[i]+3*s*s*t*b[i]+3*s*t*t*c[i]+t*t*t*d[i];
        frames.push({transform:'translate('+at(0)+'px,'+at(1)+'px)'});
      }
    }
    frames[0].opacity=frames.at(-1).opacity=0;
    frames[2].opacity=frames.at(-3).opacity=1;
    canvas.after(star);
    const light=star.animate(frames,{duration:Math.min(2100,900+frames.length*5),easing:'cubic-bezier(.3,.05,.65,.98)'});
    light.onfinish=light.oncancel=()=>star.remove();
  }
  // Each band begins at its row, then terminates on the common percentage axis.
  function strands(map,canvas) {
    const draw=brush(canvas);
    if (!draw) return;
    const {g,w,h}=draw;
    const edge=canvas.getBoundingClientRect().top;
    const text=getComputedStyle(map).color;
    g.strokeStyle=g.fillStyle=text;
    g.lineWidth=.7;
    g.font='500 10px system-ui';
    g.textBaseline='middle';
    const right=w-Math.ceil(g.measureText('100%').width)-11;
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
      g.bezierCurveTo(x2,b+11,x1,a+18,x0,a+1);
      g.closePath();
      g.fillStyle=pigment(g,right,0,[hue,hue+'91',hue+'12',hue+'d5']);g.fill();
      g.strokeStyle=hue;g.lineWidth=active ? 2.2 : 1.1;
      g.beginPath();g.moveTo(x0,a);trace(0,5);g.stroke();
      g.lineWidth=.7;g.strokeStyle='#ffffffb0';g.beginPath();g.moveTo(x0,a+1);trace(1,4);g.stroke();
      g.fillStyle=hue;g.beginPath();g.arc(right,b,active ? 3.3 : 2,0,Math.PI*2);g.fill();
      if (active) {
        g.strokeStyle=hue;g.lineWidth=1.2;
        g.beginPath();g.moveTo(right-6,b);g.lineTo(right,b-6);g.lineTo(right+6,b);
        g.lineTo(right,b+6);g.closePath();g.stroke();
        glint(canvas,hue,[[x0,a],[x1,a-5],[x2,b+5],[right,b]]);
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
    const stride=w/Number(get('--slots')),depth=Math.min(27,h*.101);
    // The front edge stays on the printed scale. Each receding section
    // converges towards the same horizon, within half a sample interval.
    const spread=Math.min(depth,stride*.85);
    const scale=z=>1/(1+z*spread/(w*1.28));
    const projectX=(px,z)=>w*.62+(px-w*.62)*scale(z);
    const projectY=(py,z)=>(py-depth*z)*scale(z);
    const stroke=pigment(g,w,h,[sea,deep,sky,sea]);
    const strata=pigment(g,w,0,[deep,sea,sky,deep]);
    const silk=pigment(g,w,0,[sea+'ab',sky+'cc','#fcf2ccbd',sea+'a9',deep+'c2']);
    let i=0;
    const x=step=>(Number(step.style.getPropertyValue('--slot'))+.5)*stride;
    const y=(step,k)=>parseFloat(step.style.getPropertyValue(k))*h/100;
    while(i<steps.length) {
      const begin=i++;
      while(i<steps.length && x(steps[i])-x(steps[i-1])<stride*1.1) i++;
      const end=i-1;
      const path=[[x(steps[begin]),y(steps[begin],'--a')]];
      for(let j=begin;j<=end;j++) {
        const a=steps[j],mid=x(a)+stride*.5,target=y(a,'--b');
        path.push([mid,y(a,'--a')],[mid,target],[x(a)+stride,target]);
      }
      const trace=(back=0,reverse=false)=>{
        const step=reverse ? -1 : 1;
        const start=reverse ? path.length-1 : 0;
        const px=j=>projectX(path[j][0],back),py=j=>projectY(path[j][1],back);
        if (reverse) g.lineTo(px(start),py(start));
        else { g.beginPath();g.moveTo(px(start),py(start)); }
        for(let j=start+step;j>=0 && j<path.length;j+=3*step) {
          g.bezierCurveTo(px(j),py(j),px(j+step),py(j+step),px(j+step*2),py(j+step*2));
        }
      };
      // A short contour shadow follows the same edge. A two-sample run
      // on a sparse calendar must never turn into a filled column.
      g.save();
      for(let k=1;k<=5;k++) {
        g.translate(0,k===1 ? 2 : 3);
        trace();g.strokeStyle=strata;g.globalAlpha=.38*(1-k/6);g.lineWidth=k===1 ? 2.7 : .94;g.stroke();
      }
      g.restore();
      trace();trace(1,true);
      g.closePath();g.fillStyle=silk;g.fill();
      for(const fraction of [.16,.36,.61,.83,1]) {
        trace(fraction);g.strokeStyle=fraction===1 ? sea : '#fff9';g.lineWidth=.72;g.stroke();
      }
      trace();g.strokeStyle=stroke;g.lineWidth=2.2;g.stroke();
      glint(canvas,sea,path);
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
        if (!near || document.hidden) return;
        node.querySelectorAll('.seam-light').forEach(star=>star.remove());
        painter(node,canvas);
        node.classList.add('painted');
      });
    };
    new IntersectionObserver(([entry])=>{
      near=entry.isIntersecting;
      if (near) draw();
      else node.querySelectorAll('.seam-light').forEach(star=>star.remove());
    }).observe(node);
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
    const guide=key=>{
      key??=map.querySelector('.orbit-part:has(:checked)').dataset.series;
      for (const el of replay.querySelectorAll('.thread,.lane'))
        el.classList.toggle('guided',el.matches('.thread-'+key+',.series-'+key));
    };
    map.addEventListener('change',()=>guide());
    for (const lane of replay.querySelectorAll('.lane')) {
      lane.addEventListener('pointerenter',e=>{
        if (e.pointerType==='mouse') guide([...lane.classList].find(c=>c.startsWith('series-')).slice(7));
      });
      lane.addEventListener('pointerleave',()=>guide());
    }
    guide();
  }

  // Match printed labels within a single chart, never by row order. This
  // leaves old unsplit buckets and unpublished dates without a counterpart.
  const peers=new WeakMap();
  function link(nodes,key) {
    const groups=new Map();
    for(const el of nodes) {
      const name=key(el);
      if (!name) continue;
      if (!groups.has(name)) groups.set(name,[]);
      groups.get(name).push(el);
      peers.set(el,groups.get(name));
    }
  }
  for(const chart of all('.hour-plot:not(.daily-swell)'))
    link(chart.querySelectorAll('[data-point],.hour-table li,.draw-history li,.notice-days details>p'),
      el=>(el.dataset.point || (el.tagName==='P' ? el.textContent : el.querySelector('strong')?.textContent))?.split(' · ')[0]);
  for(const axes of all('#axes')) {
    // Match only the same printed grade in this six-axis table. The
    // overall grade and the crown distribution have their own samples.
    link(axes.querySelectorAll('.heat .level,details tbody tr'),el=>el.firstElementChild?.textContent);
    for (const row of axes.querySelectorAll('details tbody tr')) row.tabIndex=0;
  }
  for(const section of all('#trend,#draw-days'))
    link(section.querySelectorAll('.daily-swell [data-point],.ledger tbody tr,input[id^=still-],label[for^=still-]'),
      el=>el.dataset.point?.split(' · ')[0] || el.querySelector('time')?.dateTime ||
          (el.control || el).getAttribute('aria-label'));

  // Keep dense dots at their exact horizontal positions. Locally separate
  // neighbours across three tracks and let the entire row act as a lens.
  const tracks=new WeakMap();
  const arrange=new ResizeObserver(entries=>{
    for(const {target,contentRect} of entries) {
      const ends=[-Infinity,-Infinity,-Infinity];
      const points=Array.from(target.children,dot=>{
        const x=contentRect.width*parseFloat(dot.style.left)/100;
        const r=dot.offsetWidth/2+1;
        let row=ends.findIndex(edge=>edge<=x-r);
        if (row<0) row=ends.indexOf(Math.min(...ends));
        ends[row]=x+r;
        return {dot,x,dy:[0,-11,11][row]};
      });
      tracks.set(target,points);
      for (const p of points) p.dot.style.setProperty('--nest',p.dy+'px');
    }
  });
  for(const dots of all('.q-dots')) {
    const label=dots.parentNode;
    const cells=label.parentNode.querySelectorAll('.q-detail[data-kind="'+label.htmlFor.slice(7)+'"] dl>div');
    link([...dots.children,...cells],el=>el.title?.split(' · ')[0] || el.firstElementChild?.textContent);
    arrange.observe(dots);
    dots.classList.add('separated');
  }
  for(const spread of all('.field-layout'))
    link(spread.querySelectorAll('[data-spot]'),el=>el.dataset.spot);
  let marked,tooltip;
  let nearby=[];
  function illuminatePins(points) {
    for(const pin of nearby) {
      pin.classList.remove('near');
      pin.style.removeProperty('--bearing');
      pin.style.removeProperty('--lag');
    }
    nearby=[];
    if (!points) return;
    const target=Array.from(points).find(p=>p.matches('a[data-spot]'));
    if (!target) return;
    const x=target.offsetLeft, y=target.offsetTop;
    const radius=Math.min(115, target.parentElement.clientWidth*.215);
    const rays=[];
    for(const p of target.parentElement.querySelectorAll('a[data-spot]')) {
      if (p===target) continue;
      const dx=p.offsetLeft-x,dy=p.offsetTop-y,distance=Math.hypot(dx,dy);
      if (distance<radius) rays.push([p,dx,dy,distance]);
    }
    for(const [p,dx,dy,distance] of rays) {
      nearby.push(p);
      if (!calm.matches) {
        p.style.setProperty('--bearing',Math.atan2(dy,dx)+'rad');
        p.style.setProperty('--lag',Math.round(distance*2.4)+'ms');
      }
      p.classList.add('near');
    }
  }
  function follow(target,x,y) {
    const dots=target?.closest('.q-dots');
    let item=target?.closest('[data-spot],[data-point],.hour-table li,.draw-history li,.ledger tbody tr,' +
      'input[id^=still-],label[for^=still-],.q-detail dl>div,.notice-days details>p,#axes .level,#axes details tbody tr');
    if (dots && x!=null) {
      const r=dots.getBoundingClientRect();
      let nearest=18;
      for (const p of tracks.get(dots)||[]) {
        const d=Math.hypot(x-r.left-p.x,y-r.top-r.height/2-p.dy);
        if (d<nearest) { nearest=d; item=p.dot; }
      }
    }
    const next=peers.get(item);
    if (next===marked) return;
    if (tooltip) { delete tooltip.dataset.probe;tooltip=null; }
    for(const el of marked||[]) el.classList.remove('traced');
    marked=next;
    if (nearby.length || item?.hasAttribute("data-spot")) illuminatePins(next);
    if (!next) return;
    for(const el of next) el.classList.add('traced');
    if (dots) {
      tooltip=dots.closest('.quantity').querySelector('figcaption span');
      tooltip.dataset.probe=item.title;
    }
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
    // The star travels to the native "marked days" filter only after the
    // row is checked. No synthetic confirmation or persistent bookmark.
    tabs.closest('.ledger').addEventListener('change',e=>{
      if (calm.matches || !e.target.checked || !e.target.matches('tbody input[type=checkbox]')) return;
      const start=e.target.getBoundingClientRect(),end=tabs.querySelector('[for=bookmarks]').getBoundingClientRect();
      if (!end.width || end.top<0 || end.bottom>innerHeight) return;
      const star=document.createElement('span');
      star.className='bookmark-star';
      star.setAttribute('aria-hidden','true');
      document.body.append(star);
      const x=start.left+start.width/2,y=start.top+start.height/2;
      const to=end.left+end.width/2,up=end.top+end.height/2;
      const move=(a,b)=>'translate('+a+'px,'+b+'px)';
      const drop=star.animate([
        {transform:move(x,y)+' scale(.6)',opacity:0},
        {transform:move(x+(to-x)*.3,y+(up-y)*.65)+' scale(1.25) rotate(70deg)',opacity:1,offset:.37},
        {transform:move(to,up)+' scale(.4) rotate(175deg)',opacity:0}
      ],{duration:530,easing:'cubic-bezier(.2,.68,.37,1)'});
      drop.onfinish=drop.oncancel=()=>star.remove();
    });
  }

  // Details reveal their contents from the fold without intercepting the
  // native summary, changing its target size or delaying an anchor jump.
  for (const panel of all('.report-data details.more,.report-data details.daily,.report-data details:has(>.draw-scroll),details.atlas-skill')) {
    panel.addEventListener('toggle',()=>{
      if (calm.matches || !panel.open) return;
      for (const el of panel.children) if (el.tagName!=='SUMMARY')
        el.animate([{opacity:.5,transform:'perspective(820px) rotateX(-8deg)',transformOrigin:'top'},
                    {opacity:1,transform:'none',transformOrigin:'top'}],
                   {duration:380,easing:'cubic-bezier(.2,.76,.32,1)'});
    });
  }

  const surface = '.orbit,.hour-chart,.tile,.reel,.recent-post-item,.site-page,#page-header.post-bg,' +
    '.archive-cover,.slide,.home-center-left,.landscape,.metric,.notice-lead,.plates a,.egg-tile,.atlas-card,.atlas-focus,.dock details>div,.atlas-finder,.forge-face';
  let active, column, cells = [], frame = 0, x, y;


  // Keep the feedback inside the pressed control. Never intercept a click.
  document.addEventListener('pointerdown', e => {
    if (e.isPrimary) follow(e.target,e.clientX,e.clientY);
    if (calm.matches || !e.isPrimary || e.button !== 0) return;
    const el = e.target.closest('.segment a,.filters button,.filmstrip label,.filmstrip button,.to-story,.press-tabs a,.atlas-nav a');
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
  // Let the browser handle links, scroll restoration and its own history.
  // Direction is used only for the presentation of the incoming article.
  addEventListener('pagereveal', e => {
    if (!e.viewTransition?.types || calm.matches || !document.querySelector('.atlas')) return;
    const nav=window.navigation?.activation;
    if (!nav?.from || nav.from.index<0 || nav.entry.index<0) return;
    if (nav.navigationType==='traverse' && nav.from.index>nav.entry.index)
      e.viewTransition.types.add('return-page');
    else if (document.querySelector('.atlas :is(.atlas-focus,.entry-spread,.reading-shelf)'))
      e.viewTransition.types.add('enter-page');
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
  function magnify(image,x,y) {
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

  // One small reflection, never a chain of pointer positions. Remove the
  // element and its transform as soon as the last movement fades away.
  const gleam=document.createElement('span');
  gleam.className='pointer-glint';
  gleam.setAttribute('aria-hidden','true');
  let fade;
  function shine(x,y) {
    if (!gleam.isConnected) {
      document.body.append(gleam);
      fade=gleam.animate([{opacity:.82,scale:1},{opacity:0,scale:.14,rotate:'65deg'}],
        {duration:560,easing:'ease-out'});
      fade.onfinish=()=>{gleam.remove();gleam.style.removeProperty('translate');};
    } else fade.currentTime=0;
    gleam.style.translate=x+'px '+y+'px';
  }
  function paint() {
    frame = 0;
    const px=x,py=y;
    x=y=undefined;
    shine(px,py);
    if (!active) return;
    const r = active.getBoundingClientRect();
    if (!r.width || !r.height) return;
    const u = (px-r.left)/r.width, v = (py-r.top)/r.height;
    const style = active.style;
    if (!active.classList.contains('lit') && active.matches('.atlas-card,.egg-tile')) {
      const sides=[u*r.width,v*r.height,(1-u)*r.width,(1-v)*r.height];
      const edge=sides.indexOf(Math.min(...sides));
      style.setProperty('--arrival',['0 100% 0 0','0 0 100% 0','0 0 0 100%','100% 0 0 0'][edge]);
    }
    style.setProperty('--mx',u*100+'%');
    style.setProperty('--my',v*100+'%');
    style.setProperty('--rx',(0.5-v)*6+'deg');
    style.setProperty('--ry',(u-0.5)*8+'deg');
    style.setProperty('--pull-x',(u-0.5)*7+'px');
    style.setProperty('--pull-y',(v-0.5)*5+'px');
    active.classList.add('lit');
    if (active.matches('.recent-post-item'))
      magnify(active.querySelector('.post_cover:hover .post_bg:not(.lens)'),px,py);
  }
  function reset() {
    cancelAnimationFrame(frame);
    frame = 0;
    if (!active) return;
    magnify(null);
    active.classList.remove('lit');
    for (const k of ['--mx','--my','--rx','--ry','--pull-x','--pull-y','--arrival'])
      active.style.removeProperty(k);
    active = null;
  }
  function clear() {
    reset();
    highlight(null);
    follow(null);
    fade?.cancel();
    gleam.remove();
    gleam.style.removeProperty('translate');
    x=y=undefined;
  }
  document.addEventListener('pointermove', e => {
    if (document.hidden || e.pointerType !== 'mouse' || !mouse.matches) return;
    highlight(e.target);
    follow(e.target,e.clientX,e.clientY);
    if (calm.matches) return;
    const next = e.target.closest(surface);
    if (next !== active) reset();
    active = next;
    x = e.clientX;
    y = e.clientY;
    if (!frame) frame = requestAnimationFrame(paint);
  }, {passive:true});
  document.addEventListener('focusin', e => {
    highlight(e.target);
    if (e.target.matches(':focus-visible')) follow(e.target);
  });
  document.addEventListener('focusout', e => {
    highlight(null);
    if (marked?.includes(e.target)) follow(null);
  });
  document.addEventListener('pointerleave',e=>{if(e.pointerType==='mouse')clear();});
  document.addEventListener('visibilitychange',clear);
  window.addEventListener('blur',clear);
  window.addEventListener('scroll',()=>{
    if (!active && !frame && !marked && !column && !gleam.isConnected) return;
    const focus=document.activeElement;
    if (marked?.includes(focus) && focus.matches(':focus-visible')) reset();
    else clear();
  },{passive:true});
  calm.addEventListener('change',clear);
})();
