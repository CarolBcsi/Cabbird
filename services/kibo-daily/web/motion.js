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

  // A small transparent surface moves with the comet. Its cost doesn't depend on
  // the display size and it sleeps once the last point has dissolved.
  const canvas = document.createElement('canvas');
  canvas.className = 'comet';
  canvas.setAttribute('aria-hidden','true');
  const g = canvas.getContext('2d');
  const trail = [], dust = [], pulses = [];
  const tau = Math.PI * 2;
  let frame = 0, x = 0, y = 0, active, pending, last = 0;
  if (g) {
    canvas.hidden=true;
    const scale = Math.min(devicePixelRatio, 1.5);
    canvas.width = 720 * scale;
    canvas.height = 480 * scale;
    g.scale(scale,scale);
    document.body.append(canvas);
  }
  function star(p,t) {
    const life = 1-(t-p.t)/p.span;
    if (life<=0) return;
    const r = p.r * life, travel = 1-life;
    g.save();
    g.translate(p.x+travel*p.dx,p.y+travel*p.dy);
    g.rotate(travel*1.55);
    g.globalAlpha = Math.min(1,1.8*life);
    g.fillStyle = p.gold ? '#fff4b3' : '#ebffff';
    g.shadowColor = p.gold ? '#ec9138' : '#38afff';
    g.shadowBlur = 5;
    g.strokeStyle = p.gold ? '#eea9659a' : '#3492f49a';
    g.lineWidth = .7;
    g.beginPath();
    g.moveTo(0,-r*1.4);
    g.quadraticCurveTo(r*.13,-r*.14,r,0);
    g.quadraticCurveTo(r*.13,r*.14,0,r*1.4);
    g.quadraticCurveTo(-r*.13,r*.14,-r,0);
    g.quadraticCurveTo(-r*.13,-r*.14,0,-r*1.4);
    g.fill();
    g.stroke();
    g.restore();
  }
  function scatter(now, burst) {
    const angle=Math.random()*tau, radius=burst ? 26+Math.random()*47 : 12+Math.random()*26;
    if (dust.length>=36) dust.shift();
    dust.push({x,y,t:now,r:1.8+Math.random()*4,span:360+Math.random()*320,
      dx:radius*Math.cos(angle),dy:radius*Math.sin(angle)-(burst ? 0:15),gold:Math.random()<.28});
  }
  function tick(t) {
    frame=0;
    if (calm.matches || document.hidden) return;
    if (pending) {
      const r=pending.getBoundingClientRect();
      const u=Math.max(0,Math.min(1,(x-r.left)/r.width)), v=Math.max(0,Math.min(1,(y-r.top)/r.height));
      pending.style.setProperty('--mx',u*100+'%');
      pending.style.setProperty('--my',v*100+'%');
      pending.style.setProperty('--rx',(0.5-v)*6+'deg');
      pending.style.setProperty('--ry',(u-0.5)*8+'deg');
      pending=null;
    }
    if (!g) return;
    while (trail.length && t-trail[0].t>260) trail.shift();
    while (pulses.length && t-pulses[0].t>530) pulses.shift();
    for (let j=dust.length-1;j>=0;--j) if (t-dust[j].t>dust[j].span) dust.splice(j,1);
    g.clearRect(0,0,720,480);
    if (!trail.length && !dust.length && !pulses.length) {
      canvas.hidden=true;
      return;
    }
    canvas.hidden=false;
    const left=Math.round(x)-360,top=Math.round(y)-240;
    canvas.style.transform='translate3d('+left+'px,'+top+'px,0)';
    g.save();
    g.translate(-left,-top);
    g.lineCap='round';
    for (let i=1;i<trail.length;i++) {
      const a=trail[i-1],b=trail[i],life=Math.max(0,1-(t-b.t)/260);
      g.globalAlpha=life*.9;
      for (const [width,color] of [[11,'#47b7ff24'],[4,'#449cff83'],[1.65,'#eeffff']]) {
        g.lineWidth=width*life;
        g.strokeStyle=color;
        g.beginPath();
        g.moveTo(a.x,a.y);
        g.lineTo(b.x,b.y);
        g.stroke();
      }
    }
    for (const p of pulses) {
      const age=Math.max(0,(t-p.t)/530);
      g.globalAlpha=(1-age)**2;
      g.lineWidth=1.7;
      g.strokeStyle='#41c3ff';
      g.beginPath();g.arc(p.x,p.y,6+65*(1-(1-age)**3),0,tau);g.stroke();
      g.strokeStyle='#f7ffff';
      g.beginPath();g.arc(p.x,p.y,2+54*(1-(1-age)**3),0,tau);g.stroke();
    }
    for (const p of dust) star(p,t);
    g.restore();
    frame=requestAnimationFrame(tick);
  }
  function pointer(e) {
    if (calm.matches || document.hidden || e.isPrimary===false) return;
    const click=e.type==='pointerdown';
    if (!click && (!mouse.matches || e.pointerType==='touch')) return;
    const now=performance.now();
    x=e.clientX; y=e.clientY;
    if (click) {
      if (e.button!==0) return;
      if (pulses.length>=3) pulses.shift();
      pulses.push({x,y,t:now});
      for (let i=0;i<10;i++) scatter(now,true);
    } else {
      const prev=trail[trail.length-1];
      if (prev && Math.hypot(x-prev.x,y-prev.y)>260) trail.length=0;
      if (trail.length>=32) trail.shift();
      trail.push({x,y,t:now});
      if (now-last>31) { scatter(now,false); last=now; }
      const el=e.target.closest('.orbit,.current,.hour-plot,.tile,.reel,.front-card,.chapter-art,.slide,.recent-post-item,.ridge');
      if (active!==el) {
        if (active) active.classList.remove('lit');
        if (el) el.classList.add('lit');
        active=el;
      }
      pending=el;
    }
    if (!frame) frame=requestAnimationFrame(tick);
  }
  function clear() {
    if (active) active.classList.remove('lit');
    active=pending=null;
    dust.length=trail.length=pulses.length=0;
    cancelAnimationFrame(frame);frame=0;canvas.hidden=true;
  }
  document.addEventListener('pointermove',pointer,{passive:true});
  document.addEventListener('pointerdown',pointer,{passive:true});
  document.addEventListener('pointerleave',clear);
  document.addEventListener('visibilitychange',clear);
  window.addEventListener('blur',clear);
  calm.addEventListener('change',clear);
})();
