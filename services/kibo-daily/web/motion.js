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

  const surface = '.daily table,table.cohorts,.calendar table,.hour-table,.draw-scroll,' +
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
    const table = cell?.closest('.daily table,table.cohorts,.calendar table');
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
  }
  function reset() {
    cancelAnimationFrame(frame);
    frame = 0;
    if (!active) return;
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
