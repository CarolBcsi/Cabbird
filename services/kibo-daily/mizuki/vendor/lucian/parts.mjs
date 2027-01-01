// Lucian UX/UI Prompt. MIT (c) 2026 Seokwoooo. See LICENSE.
import {controls,switcher} from './controls.mjs';
import {reading,headline} from './reading.mjs';
import {media} from './media.mjs';
import {insights} from './insights.mjs';
import {shell} from './shell.mjs';
export {priceTrace} from './trace.mjs';
// Each port keeps the published transition, removes example data and uses
// the daily route lifetime instead of document.currentScript.
const element=(tag,classes)=>{
  const node=document.createElement(tag);
  node.className=classes;
  return node;
};

/* Lucian UX/UI Prompt #008 · MIT License (c) 2026 Seokwoooo · https://lucianlabs.dev/uxui-prompt/#008 — Copy button that turns into a check */
const copyMarkup="<div class=\"u008-box\">\n    <code class=\"u008-code\"><span class=\"u008-cmd\"></span></code>\n    <button class=\"u008-btn\" type=\"button\" aria-label=\"\">\n      <svg class=\"u008-cp\" viewBox=\"0 0 24 24\" aria-hidden=\"true\"><rect x=\"8.5\" y=\"8.5\" width=\"11\" height=\"11\" rx=\"2.5\"/><path d=\"M15.5 8.5V6.5a2 2 0 0 0-2-2h-7a2 2 0 0 0-2 2v7a2 2 0 0 0 2 2h2\"/></svg>\n      <svg class=\"u008-ok\" viewBox=\"0 0 24 24\" aria-hidden=\"true\"><path d=\"M5.5 12.5l4.2 4.2L18.5 8\"/></svg>\n    </button>\n    <span class=\"u008-tip\" role=\"status\"></span>\n  </div>";
function gift(code,signal,lang){
  const [copy,success,manual]=lang==='ja-JP'?['コードをコピー','コピーしました','選択したコードをコピーしてください']:
    lang==='zh-TW'?['複製兌換碼','已複製','請手動複製選取的文字']:['复制兑换码','已复制','请手动复制选中的文字'];
  const root=element('div','ux u008 not-prose my-3');
  root.innerHTML=copyMarkup;
  const cmd=root.querySelector('.u008-cmd'),btn=root.querySelector('.u008-btn'),tip=root.querySelector('.u008-tip');
  let t=0;
  cmd.textContent=code.textContent;
  const head=code.parentElement;
  head.before(root);
  code.remove();
  if(!head.textContent.trim())head.remove();
  else head.textContent=head.textContent.trim().replace(/^·\\s*/,'');
  btn.setAttribute('aria-label',copy+' '+cmd.textContent);
  btn.addEventListener('click',async function(){
    root.classList.remove('is-copied');
    clearTimeout(t);
    try {
      await navigator.clipboard.writeText(cmd.textContent);
    } catch {
      if(signal.aborted)return;
      const range=document.createRange();
      range.selectNodeContents(cmd);
      const selection=window.getSelection();
      selection.removeAllRanges();
      selection.addRange(range);
      tip.className='du-alert';
      tip.textContent=manual;
      root.append(tip);
      return;
    }
    if(signal.aborted)return;
    tip.className='u008-tip';
    btn.after(tip);
    void root.offsetWidth;
    root.classList.add('is-copied');
    tip.textContent=success;
    t=setTimeout(function(){if(root.isConnected){root.classList.remove('is-copied');tip.textContent='';}},1800);
  },{signal});
  signal.addEventListener('abort',()=>clearTimeout(t),{once:true});
}

/* Lucian UX/UI Prompt #044 · MIT License (c) 2026 Seokwoooo · https://lucianlabs.dev/uxui-prompt/#044 — FAQ accordion */
const faqMarkup="<div class=\"u044-it\">\n    <button class=\"u044-q\" type=\"button\" aria-expanded=\"true\"><span class=\"u044-n\">01</span><span class=\"u044-t\"></span><span class=\"u044-pm\" aria-hidden=\"true\"></span></button>\n    <div class=\"u044-body\" role=\"region\"><div><div class=\"u044-a\"></div></div></div>\n  </div>";
function faq(scope,signal){
  const details=[...scope.querySelectorAll(':scope > details')].filter(detail=>
    detail.querySelector('summary')&&detail.querySelector('.du-collapse-content')&&!detail.id);
  if(!details.length)return;
  const root=element('div','ux u044 not-prose');
  details[0].before(root);
  details.forEach((detail,i)=>{
    const tmp=document.createElement('template');
    tmp.innerHTML=faqMarkup;
    const it=tmp.content.firstElementChild;
    it.querySelector('.u044-n').textContent=String(i+1).padStart(2,'0');
    it.querySelector('.u044-t').textContent=detail.querySelector('summary').textContent;
    it.querySelector('.u044-a').append(...detail.querySelector('.du-collapse-content').childNodes);
    it.classList.toggle('open',detail.open);
    root.append(it);
    detail.remove();
  });
  var items = Array.prototype.slice.call(root.querySelectorAll('.u044-it'));
  var qs = items.map(function (it) { return it.querySelector('.u044-q'); });
  var uid = 'u044-' + Math.random().toString(36).slice(2, 7);
  items.forEach(function (it, i) {
    var q = qs[i], body = it.querySelector('.u044-body');
    q.id = uid + '-q' + i; body.id = uid + '-a' + i;
    q.setAttribute('aria-controls', body.id); body.setAttribute('aria-labelledby', q.id);
  });
  function set(it, open) {
    it.classList.toggle('open', open);
    it.querySelector('.u044-q').setAttribute('aria-expanded', String(open));
    it.querySelector('.u044-body').inert = !open;
  }
  items.forEach(function (it, i) {
    set(it, it.classList.contains('open'));
    qs[i].addEventListener('click', function () {
      var willOpen = !it.classList.contains('open');
      items.forEach(function (o) { if (o !== it) set(o, false); });
      set(it, willOpen);
    },{signal});
    qs[i].addEventListener('keydown', function (e) {
      var n = e.key === 'ArrowDown' ? i + 1 : e.key === 'ArrowUp' ? i - 1 : e.key === 'Home' ? 0 : e.key === 'End' ? qs.length - 1 : -2;
      if (n === -2) return;
      e.preventDefault();
      qs[(n + qs.length) % qs.length].focus();
    },{signal});
  });
}

/* Lucian UX/UI Prompt #047 · MIT License (c) 2026 Seokwoooo · https://lucianlabs.dev/uxui-prompt/#047 — Period segmented control */
function period(seg,signal) {
  const opts=[...seg.querySelectorAll(':scope > a')];
  if(![3,4].includes(opts.length))return;
  seg.style.setProperty('--periods',String(opts.length));
  let cur=opts.findIndex(o=>o.getAttribute('aria-current')==='true');
  if(cur<0)return;
  const knob=element('span','u047-knob');
  knob.setAttribute('aria-hidden','true');
  seg.classList.remove('filter-tabs');
  seg.classList.add('ux','u047-seg');
  seg.prepend(knob);
  opts.forEach(o=>{
    o.classList.remove('filter-tabs-item');
    o.classList.add('u047-opt','flex','items-center','justify-center','text-center');
  });
  function place(dir) {
    var o = opts[cur];
    seg.classList.toggle('go-r', dir > 0);
    seg.classList.toggle('go-l', dir < 0);
    knob.style.setProperty('--l', o.offsetLeft + 'px');
    knob.style.setProperty('--r', (seg.clientWidth - o.offsetLeft - o.offsetWidth) + 'px');
  }
  function select(i, focus, first) {
    if (i === cur && !first) return;
    var dir = first ? 0 : i > cur ? 1 : -1;
    cur = i;
    opts.forEach(function (o, k) { if(k===i)o.setAttribute('aria-current','true');else o.removeAttribute('aria-current'); });
    if (focus) opts[i].focus();
    place(dir);
  }
  opts.forEach(function(o,i){
    o.addEventListener('click',function(e){
      if (e.button===0 && !e.metaKey && !e.altKey && !e.ctrlKey && !e.shiftKey)select(i);
    },{signal});
    o.addEventListener('keydown',function(e) {
      const d=e.key==='ArrowRight'||e.key==='ArrowDown'?1:e.key==='ArrowLeft'||e.key==='ArrowUp'?-1:0;
      if (d){e.preventDefault();opts[(i+d+opts.length)%opts.length].focus();}
    },{signal});
  });
  select(cur,false,true);
  const resize=new ResizeObserver(()=>place(0));
  resize.observe(seg);
  signal.addEventListener('abort',()=>resize.disconnect(),{once:true});
}

/* Lucian UX/UI Prompt #050 · MIT License (c) 2026 Seokwoooo · https://lucianlabs.dev/uxui-prompt/#050 — Spotlight-tilt news card */
function article(card,signal){
  const btn=card.querySelector('.u050-btn'),dot=card.querySelector('.u050-dot');
  const url=card.querySelector('a[href]')?.getAttribute('href');
  if(!btn||!dot||!url)return;
  const words={'zh-TW':['標為已讀','已讀','未讀'],'ja-JP':['既読にする','既読','未読']}[card.closest('[lang]')?.lang]||['标为已读','已读','未读'];
  const storage='kibo:articles:read';
  const list=()=>{
    try{
      const rows=JSON.parse(localStorage.getItem(storage)||'[]');
      return Array.isArray(rows)?rows.filter(x=>typeof x==='string'&&x.startsWith('/')).slice(-80):[];
    }catch{return [];}
  };
  const toggle=on=>{
    card.classList.toggle('is-read',on);
    btn.setAttribute('aria-pressed',String(on));
    btn.lastChild.textContent=words[on?1:0];
    dot.setAttribute('aria-label',words[on?1:2]);
  };
  const key=[url,card.querySelector('.u050-foot span').textContent].join('|');
  btn.hidden=false;
  toggle(list().includes(key));
  btn.addEventListener('click',()=>{
    const on=!card.classList.contains('is-read');
    toggle(on);
    const rows=list().filter(k=>k!==key);
    if(on)rows.push(key);
    try{localStorage.setItem(storage,JSON.stringify(rows.slice(-80)));}catch{}
  },{signal});
}
function tilt(card,signal){
  const container=card.parentElement.closest('.u050');
  const root=container||element('div','ux u050');
  if(!container){card.before(root);root.append(card);}
  card.classList.add('u050-card');
  const glare=element('div','u050-glare');
  glare.setAttribute('aria-hidden','true');
  if(!card.querySelector(':scope>.u050-glare'))card.append(glare);
  var rm = window.matchMedia('(prefers-reduced-motion: reduce)').matches;
  root.addEventListener('pointermove', function (e) {
    if (e.pointerType === 'touch') return;
    var r = root.getBoundingClientRect(), x = (e.clientX - r.left) / r.width, y = (e.clientY - r.top) / r.height;
    root.classList.add('is-live');
    root.style.setProperty('--mx', (x * 100).toFixed(1) + '%');
    root.style.setProperty('--my', (y * 100).toFixed(1) + '%');
    if (rm) return;
    root.style.setProperty('--tx', (x - 0.5).toFixed(3)); root.style.setProperty('--ty', (y - 0.5).toFixed(3));
    root.style.setProperty('--ry', ((x - 0.5) * 14).toFixed(2) + 'deg');
    root.style.setProperty('--rx', ((0.5 - y) * 10).toFixed(2) + 'deg');
  }, {signal});
  root.addEventListener('pointerleave', function () {
    root.classList.remove('is-live');
    ['--rx', '--ry'].forEach(function (k) { root.style.setProperty(k, '0deg'); });
    ['--tx', '--ty'].forEach(function (k) { root.style.setProperty(k, 0); });
  }, {signal});
}

/* Lucian UX/UI Prompt #098 · MIT License (c) 2026 Seokwoooo · https://lucianlabs.dev/uxui-prompt/#098 — Live metric with rolling digits */
function rolling(num,signal){
  const original=num.textContent;
  if(!/^[0-9,.% ]+[^0-9]{0,2}$/.test(original)||original.length>16)return;
  const box=element('span','ux u098-num');
  box.setAttribute('aria-hidden','true');
  const text=element('span','sr-only');
  text.textContent=original;
  const host=num;host.replaceChildren(text,box);
  let t=0, shown='';
  function done(){
    clearTimeout(t);
    host.textContent=original;
  }
  num=box;
  function digits(str, fresh) {
    var cols = num.querySelectorAll('.u098-col');
    var same = !fresh && shown.replace(/\d/g, '0') === str.replace(/\d/g, '0');
    if (!same) {
      num.innerHTML = '';
      str.split('').forEach(function (ch, i) {
        var s = document.createElement('span');
        if (/\d/.test(ch)) {
          s.className = 'u098-col'; s.style.setProperty('--d', 0); s.style.setProperty('--i', i);
          s.innerHTML = '<span>0</span><span>1</span><span>2</span><span>3</span><span>4</span><span>5</span><span>6</span><span>7</span><span>8</span><span>9</span>';
        } else { s.className = 'u098-sym' + (ch === 'M' || ch === '%' ? ' sm' : ''); s.textContent = ch; }
        num.appendChild(s);
      });
      void num.offsetWidth;
      cols = num.querySelectorAll('.u098-col');
    }
    var j = 0;
    str.split('').forEach(function (ch) { if (/\d/.test(ch)) cols[j++].style.setProperty('--d', ch); });
    shown = str;
  }
  digits(original,true);
  t=setTimeout(done,950+original.length*45);
  signal.addEventListener('abort',done,{once:true});
}

/* Lucian UX/UI Prompt #251 · MIT License (c) 2026 Seokwoooo · https://lucianlabs.dev/uxui-prompt/#251 — Staggered scroll-in feature cards */
function reveal(root,signal,rm){
  const sc=null;
  root.querySelectorAll('.atlas-list').forEach(group=>{
    for(const [i,c] of [...group.children].entries()){
      if(!c.matches('a.atlas-card,.u050')||!c.querySelector('img'))continue;
      // Retain the existing theme card, data and image size. Import the
      // reveal track, not the demonstration scroll box or example icons.
      c.classList.add('u251-cd');
      c.setAttribute('data-rv','');
      c.style.setProperty('--d',(i%2)*0.09+'s');
      if(!c.matches('.u050'))c.querySelector('img').classList.add('u251-ic');
      group.classList.add('ux');
    }
  });
  var R = Array.prototype.slice.call(root.querySelectorAll('[data-rv]'));
  if (rm || !('IntersectionObserver' in window)) { R.forEach(function (el) { el.classList.add('is-in'); }); return; }
  var io = new IntersectionObserver(function (es) {
    es.forEach(function (e) {
      if (e.isIntersecting) { e.target.classList.add('is-in'); io.unobserve(e.target); }
    });
  }, { root: sc, threshold: 0, rootMargin: "80px" });
  R.forEach(function (el) { io.observe(el); });
  signal.addEventListener('abort',()=>{
    io.disconnect();
    R.forEach(el=>el.classList.add('is-in'));
  },{once:true});
}

/* Lucian UX/UI Prompt #258 · MIT License (c) 2026 Seokwoooo · https://lucianlabs.dev/uxui-prompt/#258 — Blur-up photo loading */
function blurUp(el,signal) {
  const img=el.querySelector('img');
  if(!img||img.complete)return;
  el.classList.add('u258-tl','is-lq');
  el.setAttribute('aria-busy','true');
  const done=()=>{
    el.classList.remove('is-lq');
    el.removeAttribute('aria-busy');
  };
  for(const event of ['load','error'])img.addEventListener(event,done,{signal,once:true});
  signal.addEventListener('abort',done,{once:true});
  if(img.complete)done();
}

/* Lucian UX/UI Prompt #373 · MIT License (c) 2026 Seokwoooo · https://lucianlabs.dev/uxui-prompt/#373 — Five underline hovers */
function underline(a){
  a.classList.add('ux','u373-a','u373-1');
}

export function enhance(main,root,signal) {
  if(signal.aborted||!main.isConnected)return;
  shell(main,root,signal);
  if(!root){
    reading(main,signal,{controls,blurUp,underline,switcher});
    const archive=main.querySelector('#post-list-container[data-journal]');
    if(archive){
      const rm=matchMedia('(prefers-reduced-motion: reduce)').matches;
      for(const card of archive.querySelectorAll('.journal-article .u050-card')){
        article(card,signal);
        if(!rm)tilt(card,signal);
      }
      if(!rm)reveal(archive,signal,rm);
    }
    return;
  }
  const cover=root.querySelector('.journal-cover h1,.journal-cover h2');
  if(cover)headline(cover,signal);
  const rm=matchMedia('(prefers-reduced-motion: reduce)').matches;
  for(const code of root.querySelectorAll('.gift-code h4 code'))gift(code,signal,root.lang);
  for(const scope of root.querySelectorAll('section.about'))faq(scope,signal);
  for(const seg of root.querySelectorAll('.segment.period'))period(seg,signal);
  media(main,root,signal);
  insights(root,signal);
  controls(root,signal);
  for(const card of root.querySelectorAll('.journal-article .u050-card')){
    article(card,signal);
    if(!rm)tilt(card,signal);
  }
  if(rm)return;
  for(const card of root.querySelectorAll('.atlas-card[data-portrait]'))tilt(card,signal);
  for(const card of root.querySelectorAll('.reels .album-card')){
    blurUp(card.firstElementChild,signal);
    tilt(card,signal);
  }
  for(const num of root.querySelectorAll('.stat-card [data-metric]'))rolling(num,signal);
  reveal(root,signal,rm);
  root.querySelectorAll('.gap-rows a,.scope .text-link,.panel-title a.text-link,.article-meta-wrap a.text-link').forEach(underline);
}
