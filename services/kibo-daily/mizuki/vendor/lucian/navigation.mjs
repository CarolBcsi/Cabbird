// Lucian UX/UI Prompt #413, #275, #219 and #027. MIT (c) 2026 Seokwoooo.
// https://lucianlabs.dev/uxui-prompt/ — see LICENSE in this directory.
// Bind the examples to Mizuki's live elements. Svelte still owns search,
// display preferences, the theme setting, and the mobile panel manager.
const $ = id => document.getElementById(id);
const reduced = () => matchMedia('(prefers-reduced-motion: reduce)').matches;
const routes = new Set(['/','/wild','/hatch','/draws','/memory','/rank','/notices','/news','/atlas']);
let current;

function watch(node, options, update, signal) {
  const observer = new MutationObserver(update);
  observer.observe(node, options);
  signal.addEventListener('abort', () => observer.disconnect(), {once:true});
}

// #413 Product dropdown. Keep the Astro children, accessible names and URLs.
function dropdown(box, index, signal, exclusive) {
  const mobile = box.hasAttribute('data-mobile-dropdown');
  const button = box.querySelector(mobile ? '[data-mobile-dropdown-trigger]' : '[data-dropdown-trigger]');
  const panel = box.querySelector(mobile ? '[data-mobile-submenu]' : '[data-dropdown-menu]');
  const list = panel?.querySelector('.dropdown-content') ?? panel;
  const items = [...(list?.querySelectorAll('a[href]') || [])];
  if (!button || !panel || !items.length) return;
  const mark = document.createElement('span');
  mark.className = 'u413-hl';
  mark.setAttribute('aria-hidden','true');
  list.prepend(mark);
  box.classList.add('u413');
  panel.id ||= 'u413-menu-' + index;
  button.setAttribute('aria-controls', panel.id);
  const title = button.textContent.trim();
  if (!button.hasAttribute('aria-label') && title) button.setAttribute('aria-label',title);
  let open = false, selected = -1, over = 0, off = 0, hovered = 0;
  function follow(i, focus = false) {
    selected = i;
    items.forEach((item,j) => item.classList.toggle('is-on', i === j));
    list.classList.toggle('is-hl', i >= 0);
    if (i < 0) return;
    const item = items[i];
    mark.style.setProperty('--hy', item.offsetTop + 'px');
    mark.style.height = item.offsetHeight + 'px';
    if (focus) {
      item.focus({preventScroll:true});
      item.scrollIntoView({block:'nearest', inline:'nearest', behavior:'instant'});
    }
  }
  function set(value, back = false) {
    clearTimeout(over); clearTimeout(off);
    if (value) exclusive(box);
    open = value;
    box.classList.toggle('is-open',open);
    if (mobile) box.dataset.expanded = String(open);
    button.setAttribute('aria-expanded',String(open));
    panel.inert = !open;
    if (!open) {
      follow(-1);
      if (back) button.focus({preventScroll:true});
    }
  }
  const close = () => set(false);
  set(false);
  if (!mobile) {
    box.addEventListener('pointerenter',e => {
      if (e.pointerType !== 'mouse') return;
      clearTimeout(off);
      if (!open) over = setTimeout(() => { hovered = Date.now(); set(true); },120);
    },{signal});
    box.addEventListener('pointerleave',e => {
      if (e.pointerType !== 'mouse') return;
      clearTimeout(over);
      if (open && !panel.contains(document.activeElement))
        off = setTimeout(close,240);
    },{signal});
    button.addEventListener('click',() => {
      if (!open || Date.now() - hovered >= 500) set(!open);
    },{signal});
    box.addEventListener('focusout',e => {
      if (e.relatedTarget && !box.contains(e.relatedTarget)) close();
    },{signal});
  } else {
    // The mobile Astro action already implements mutually exclusive groups.
    watch(box,{attributes:true,attributeFilter:['data-expanded']},() => {
      const next = box.dataset.expanded === 'true';
      if (next !== open) set(next);
    },signal);
  }
  items.forEach((item,i) => {
    item.style.setProperty('--i',String(i));
    item.addEventListener('pointerenter',() => follow(i),{signal});
    item.addEventListener('focus',() => follow(i),{signal});
  });
  list.addEventListener('pointerleave',() => {
    if (!list.contains(document.activeElement)) follow(-1);
  },{signal});
  // Capture the enhanced key set once, before the theme's basic arrow logic.
  box.addEventListener('keydown',e => {
    const onTrigger = button.contains(e.target);
    const key = e.key;
    if (key === 'Escape' && open) set(false,true);
    else if (onTrigger && !mobile && (key === 'Enter' || key === ' ')) set(!open);
    else if (onTrigger && (key === 'ArrowDown' || key === 'ArrowUp')) {
      set(true);
      follow(key === 'ArrowDown' ? 0 : items.length - 1,true);
    } else if (open && panel.contains(e.target)) {
      const n = items.length, at = items.indexOf(document.activeElement);
      const i = at >= 0 ? at : selected;
      const to = {ArrowDown:i+1, ArrowUp:i-1, Home:0, End:n-1}[key];
      if (!Number.isInteger(to)) return;
      follow((to+n)%n,true);
    } else return;
    e.preventDefault(); e.stopPropagation();
  },{capture:true,signal});
  signal.addEventListener('abort',() => {
    close(); mark.remove(); box.classList.remove('u413');
    panel.inert = false;
  },{once:true});
  return close;
}

// #219 Circular reveal. Two browser snapshots replace the demo's duplicate
// light/dark pages. The original theme control is the only preference writer.
function themeSwitch(signal) {
  const toggle = $('scheme-switch');
  if (!toggle || !document.startViewTransition) return;
  const html = document.documentElement;
  let replay = false, transition;
  toggle.addEventListener('click',e => {
    if (replay || reduced() || document.hidden) return;
    if (transition) {
      transition.skipTransition();
      return;
    }
    const r = toggle.getBoundingClientRect(), x = r.left+r.width/2, y = r.top+r.height/2;
    const radius = Math.hypot(Math.max(x,innerWidth-x),Math.max(y,innerHeight-y));
    const circle = size => 'circle('+size+'px at '+x+'px '+y+'px)';
    html.classList.add('u219-theme');
    try {
      transition = document.startViewTransition(() => {
        if (signal.aborted || !toggle.isConnected) return;
        replay = true;
        try { toggle.click(); } finally { replay = false; }
      });
    } catch {
      html.classList.remove('u219-theme');
      return;
    }
    e.preventDefault(); e.stopImmediatePropagation();
    transition.ready.then(() => {
      if (!signal.aborted) html.animate({clipPath:[circle(0),circle(radius)]},{
        pseudoElement:'::view-transition-new(root)', duration:700, easing:'cubic-bezier(.65,0,.35,1)'
      });
    }).catch(() => {});
    transition.finished.catch(() => {}).finally(() => {
      transition = null;
      if (!signal.aborted) html.classList.remove('u219-theme');
    });
  },{capture:true,signal});
  signal.addEventListener('abort',() => {
    transition?.skipTransition(); html.classList.remove('u219-theme');
  },{once:true});
}

// #275 Scroll-following contents. Reuse the article's own links. The daily
// report has section IDs instead of heading IDs, so the native TOC is often
// empty even though its in-page navigation has all the correct destinations.
function contents(main, root, signal) {
  const origin = root?.querySelector('nav.chapters');
  const chapters = [...(origin?.querySelectorAll('a[href^="#"]') || [])]
    .filter(a => a.hash && main.contains($(a.hash.slice(1))))
    .sort((a,b) => $(a.hash.slice(1)).compareDocumentPosition($(b.hash.slice(1))) & 4 ? -1 : 1);
  const targets = [...document.querySelectorAll('[data-card-toc-content]')];
  // Svelte can replace the SSR panel during hydration. Its island is stable.
  const mobileHost = $('mobile-toc-panel')?.closest('astro-island') || $('mobile-toc-panel');
  const groups = new Map();
  let frame = 0;
  function draw() {
    frame = 0;
    for (const [list,{links,sections,marker}] of groups) {
      if (!list.offsetWidth) continue;
      let first = -1, last = -1, best = 0, largest = 0;
      const start = sections.map(el => el.getBoundingClientRect().top);
      sections.forEach((section,i) => {
        const top = start[i], bottom = start[i+1] ?? main.getBoundingClientRect().bottom;
        const visible = Math.max(0,Math.min(innerHeight,bottom)-Math.max(top,80))/Math.max(1,bottom-top);
        if (visible > .12) {
          if (first < 0) first = i;
          last = i;
        }
        if (visible > largest) { best=i; largest=visible; }
      });
      if (first < 0) first = last = best;
      const y = links[first].offsetTop;
      const height = links[last].offsetTop+links[last].offsetHeight-y;
      links.forEach((link,i) => {
        const on = i === best;
        link.classList.toggle('on',on);
        if (on) link.setAttribute('aria-current','location');
        else link.removeAttribute('aria-current');
      });
      marker.style.transform = 'translateY('+y+'px)';
      marker.style.height = height+'px';
    }
  }
  const queue = () => { if (!frame) frame = requestAnimationFrame(draw); };
  function track(list) {
    const links = [...list.querySelectorAll('a[href^="#"]')].filter(a => $(a.hash.slice(1)));
    if (!links.length) return;
    const prev = groups.get(list);
    if (prev?.marker.isConnected && links.length === prev.links.length &&
        links.every((a,i) => prev.links[i] === a)) return;
    prev?.marker.remove();
    list.classList.add('u275-ul');
    const marker = document.createElement('span');
    marker.className = 'u275-mk';
    marker.setAttribute('aria-hidden','true');
    list.append(marker);
    links.forEach(a=>a.classList.add('u275-ti'));
    groups.set(list,{links,sections:links.map(a => $(a.hash.slice(1))),marker});
  }
  function fallback(holder) {
    let list = holder.querySelector(':scope > [data-u275-chapters]');
    if (!list) {
      list = document.createElement('nav');
      list.dataset.u275Chapters = '';
      list.setAttribute('aria-label',origin.getAttribute('aria-label') || origin.closest('details')?.querySelector('summary')?.textContent || '');
      for (const chapter of chapters) {
        const a = document.createElement('a');
        a.href = chapter.hash;
        a.textContent = chapter.textContent.trim();
        list.append(a);
      }
      holder.append(list);
    }
    track(list);
  }
  function sync() {
    for (const el of targets) {
      const widget = el.closest('widget-layout');
      const hasLinks = Boolean(el.querySelector('a.toc-item[href^="#"]'));
      widget?.toggleAttribute('data-u275-empty',!hasLinks && !chapters.length);
      if (chapters.length) fallback(el.parentElement);
      else if (hasLinks) track(el);
    }
    const mobile = $('mobile-toc-panel');
    if (mobile) {
      const posts = mobile.querySelector('.post-item');
      const native = [...mobile.querySelectorAll('.toc-item .toc-text')].some(el=>el.textContent.trim());
      if (chapters.length && !posts) fallback(mobile);
      $('mobile-toc-switch')?.toggleAttribute('data-u275-empty',!posts && !native && !chapters.length);
    }
    queue();
  }
  for (const el of [...targets,mobileHost].filter(Boolean))
    watch(el,{childList:true,subtree:true},sync,signal);
  sync();
  window.addEventListener('scroll',queue,{passive:true,signal});
  window.addEventListener('resize',queue,{passive:true,signal});
  mobileHost?.addEventListener('click',e => {
    if (e.target.closest('[data-u275-chapters] a')) {
      $('mobile-toc-panel')?.querySelector('button[aria-label="Close TOC"]')?.click();
    }
  },{signal});
  signal.addEventListener('abort',() => {
    cancelAnimationFrame(frame);
    for (const [list,{links,marker}] of groups) {
      if (list.hasAttribute('data-u275-chapters')) list.remove();
      else {
        marker.remove(); list.classList.remove('u275-ul');
        links.forEach(a => { a.classList.remove('u275-ti','on'); a.removeAttribute('aria-current'); });
      }
    }
    document.querySelectorAll('[data-u275-empty]').forEach(el=>el.removeAttribute('data-u275-empty'));
  },{once:true});
}

export function navigation(main, root, signal) {
  if (signal.aborted || !main) return;
  current?.abort();
  const controller = current = new AbortController();
  const scope = controller.signal;
  signal.addEventListener('abort',() => controller.abort(),{once:true,signal:scope});
  const nav = $('navbar'), drawer = $('nav-menu-panel'), toggle = $('nav-menu-switch');
  const menus = new Map();
  function exclusive(box) {
    for (const [other,close] of menus) if (box !== other) close();
  }
  for (const [i,box] of document.querySelectorAll('#navbar [data-dropdown], #nav-menu-panel [data-mobile-dropdown]').entries()) {
    const close = dropdown(box,i,scope,exclusive);
    if (close) menus.set(box,close);
  }
  function closeMenus() {
    exclusive(null);
    if (drawer && !drawer.classList.contains('float-panel-closed'))
      drawer.classList.add('float-panel-closed');
  }
  function drawerState() {
    const isOpen = !drawer.classList.contains('float-panel-closed');
    toggle.setAttribute('aria-expanded',String(isOpen));
    drawer.inert = !isOpen;
    if (!isOpen) for (const [box,close] of menus)
      if (drawer.contains(box)) close();
  }
  if (toggle && drawer) {
    toggle.setAttribute('aria-controls',drawer.id);
    watch(drawer,{attributes:true,attributeFilter:['class']},drawerState,scope);
    drawerState();
  }
  document.addEventListener('keydown',e => {
    if (e.key !== 'Escape' || e.defaultPrevented) return;
    if (drawer && !drawer.inert) {
      closeMenus();
      toggle?.focus({preventScroll:true});
    } else exclusive(null);
  },{signal:scope});
  document.addEventListener('pointerdown',e => {
    const box = e.target.closest?.('#navbar .u413');
    if (!drawer?.contains(e.target)) exclusive(box);
  },{capture:true,signal:scope});
  // Swup's fade starts before its fetch and can hold #swup-container at
  // opacity:0 through a chain of unrelated gallery imports. A cross-page
  // GET of the dynamic report keeps the previous page painted until commit.
  // Keep ordinary Swup for static pages and same-document chapter links.
  function nativeRoute(a) {
    if (!a || a.origin !== location.origin || a.hasAttribute('download')) return;
    if (a.pathname === location.pathname && a.search === location.search) return;
    if (routes.has(a.pathname)) a.setAttribute('data-no-swup','');
  }
  document.querySelectorAll('a[href^="/"]').forEach(nativeRoute);
  document.addEventListener('click',e => {
    const link = e.target.closest?.('a[href]');
    if (!link || e.button || e.ctrlKey || e.metaKey || e.shiftKey || e.altKey) return;
    nativeRoute(link);
    if (nav?.contains(link)) closeMenus();
  },{capture:true,signal:scope});
  document.addEventListener('swup:visit:start',closeMenus,{signal:scope});
  window.addEventListener('pageshow',closeMenus,{signal:scope});
  window.addEventListener('pagehide',closeMenus,{signal:scope});
  // #027 expands via the existing Svelte .is-searching state. Preserve its
  // ranking, query restoration and keyboard focus implementation.
  nav?.classList.add('u027');
  const links = $('navbar-links-container');
  if (nav && links) {
    const update = () => { links.inert = nav.classList.contains('is-searching'); };
    watch(nav,{attributes:true,attributeFilter:['class']},update,scope);
    update();
    scope.addEventListener('abort',() => { links.inert = false; },{once:true});
  }
  themeSwitch(scope);
  contents(main,root,scope);
}
