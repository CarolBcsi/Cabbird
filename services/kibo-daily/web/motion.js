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

  const surface = '.daily table,table.cohorts,.calendar table,.hour-table,.draw-scroll,' +
    '.orbit,.current,.hour-plot,.tile,.reel,.recent-post-item,.site-page,#page-header.post-bg,.archive-cover,.slide,.home-center-left';
  let active, column, cells = [], frame = 0, x, y;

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
