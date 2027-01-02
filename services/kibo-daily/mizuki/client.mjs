import {bindRecords} from './records.mjs';

const loaded=new Map();
function library(asset) {
  if (!loaded.has(asset)) {
    const tag=document.createElement(asset.endsWith('.css')?'link':'script');
    if (tag.tagName==='LINK') { tag.href='/ui/'+asset; tag.rel='stylesheet'; }
    else tag.src='/ui/'+asset;
    loaded.set(asset,new Promise((resolve,reject)=>{
      tag.onload=resolve;
      tag.onerror=()=>{ loaded.delete(asset); tag.remove(); reject(new Error('Asset unavailable: '+asset)); };
      document.head.append(tag);
    }));
  }
  return loaded.get(asset);
}

async function bindChart(el,signal) {
  const [,{priceTrace}]=await Promise.all([library('charts.js'),import('./lucian.mjs?ux=20')]);
  if(signal.aborted) return;
  const data=JSON.parse(el.dataset.line);
  const colors=getComputedStyle(el);
  const ledger=el.closest('.ledger');
  const isBubble=data.kind==='bubble';
  const trace=priceTrace(el,data,signal);
  const market=data.control==='market',rotation=data.control==='rotation';
  const info=(market||rotation)&&el.parentElement.parentElement.querySelector('[data-point-info]');
  const marketRows=market?[...el.closest('#board').querySelectorAll('.market-lines li[data-x]')]:[];
  let selected=-1;
  const displayPoint=(dataset,index)=>{
    if(!info) return;
    if(rotation) {
      if(index===selected)return;
      const values=data.datasets.map(s=>s.data[index]);
      if(!values[0])return;
      selected=index;
      info.textContent=values[0].x+' s · '+values.map(p=>p.detail).join(' · ');
    }else if(market){
      const {entry}=data.datasets[dataset].data[index];
      if(entry===selected)return;
      selected=entry;
      const row=marketRows[entry];
      info.replaceChildren(...[...row.children].map(n=>n.cloneNode(true)));
      info.classList.add('flex','items-center','gap-2','flex-wrap');
    }
  };
  if(rotation) {
    data.datasets[2].segment={borderColor:c=>c.p0.raw.slot!==c.p1.raw.slot?'transparent':undefined};
    displayPoint(0,data.datasets[0].data.length-1);
  }
  if(market)displayPoint(0,0);
  const ink=()=>getComputedStyle(el).color;
  // Use only Mizuki's active theme and its admonition tokens. Keep the
  // point shape as a second signal when two colors happen to match.
  const palette=['btn-content','admonitions-color-warning','admonitions-color-important',
    'admonitions-color-tip','admonitions-color-caution','admonitions-color-note','primary'];
  const shapes=['circle','triangle','rectRot','star','crossRot','rectRounded','rect'];
  const apply=()=>data.datasets.forEach((series,i)=>{
    const index=series.tone??data.datasets.filter(s=>s.mode===series.mode).indexOf(series);
    const color=colors.getPropertyValue('--'+palette[index%palette.length]).trim()||ink();
    series.borderColor=series.backgroundColor=series.hoverBorderColor=series.hoverBackgroundColor=color;
    if(trace.single)series.showLine=false;
    if(!isBubble) series.pointStyle=shapes[index%shapes.length];
    if(!isBubble&&!market&&data.datasets.length===1) series.pointRadius=(data.labels?.length||0)<12?5:3;
  });
  apply();
  const chart=new window.Chart(el,{
    type:data.kind||'line',data,plugins:[trace.plugin],
    options:{
      responsive:true,maintainAspectRatio:false,spanGaps:false,
      color:ink,animation:matchMedia('(prefers-reduced-motion: reduce)').matches?false:{duration:650,easing:'easeInOutCubic'},
      interaction:{mode:isBubble||market?'nearest':'index',intersect:false},
      onClick:(_,items)=>{if(items.length)displayPoint(items[0].datasetIndex,items[0].index);},
      onHover:(_,items)=>{if(items.length&&rotation)displayPoint(items[0].datasetIndex,items[0].index);},
      layout:isBubble?{padding:16}:trace.single?{padding:{top:28,right:12}}:undefined,
      plugins:{legend:{display:!market&&data.datasets.length>1 && !el.closest('[data-quantity]'),labels:{
        color:ink, usePointStyle:true, boxWidth:8, boxHeight:8,
        filter:entry=>!ledger || data.datasets[entry.datasetIndex].mode===(ledger.querySelector('input[name=ledger-view]:checked')?.id||'volume')
      }},colors:{enabled:false},
        tooltip:{enabled:!trace.single,callbacks:{label:c=>market?c.raw.detail.split(' · '):c.raw?.detail||undefined,title:arr=>rotation?arr[0]?.raw.x+' s':undefined}}},
      scales:{
        x:{type:isBubble||market||rotation?'linear':'category',title:{display:!!data.x,text:data.x,color:ink},ticks:{color:ink,maxTicksLimit:8,precision:0},grid:{display:false}},
        y:{beginAtZero:true,...(data.scale==='percent'?{max:100}:{}),title:{display:!!data.y,text:data.y,color:ink},ticks:{color:ink,precision:0},grid:{color:()=>colors.getPropertyValue('--line-color').trim()}},
        ...(rotation?{
          gauge:{type:'linear',position:'right',beginAtZero:true,suggestedMax:data.stance,grid:{display:false},
            ticks:{color:()=>data.datasets[1].borderColor,maxTicksLimit:5}},
          energy:{type:'linear',display:false,min:0,suggestedMax:100}
        }:{})
      }
    }
  });
  const theme=new MutationObserver(()=>{apply();chart.update('none');});
  theme.observe(document.documentElement,{attributes:true,attributeFilter:['class','style']});
  signal.addEventListener('abort',()=>theme.disconnect(),{once:true});
  if(market)for(const button of el.closest('#board').querySelectorAll('[data-market-family]')) {
    button.addEventListener('click',()=>{
      const enabled=button.getAttribute('aria-pressed')!=='true';
      button.setAttribute('aria-pressed',String(enabled));
      button.classList.toggle('du-btn-active',enabled);
      const family=button.dataset.marketFamily;
      data.datasets.forEach((s,i)=>{if(s.family===family)chart.setDatasetVisibility(i,enabled);});
      for(const row of marketRows) if(row.dataset.family===family)row.hidden=!enabled;
      chart.update('none');
      selected=-1;
      const view=chart.getSortedVisibleDatasetMetas()[0];
      if(view)displayPoint(view.index,0);else info.replaceChildren();
    },{signal});
  }
  const text=el.parentElement.querySelector('output');
  const navigate=key=>{
    const items=[];
    for(const meta of chart.getSortedVisibleDatasetMetas()) {
      meta.data.forEach((point,index)=>{
        if(!point.skip&&data.datasets[meta.index].data[index]!=null)
          items.push({datasetIndex:meta.index,index,point});
      });
    }
    if (!items.length) return;
    const current=chart.getActiveElements()[0];
    const pos=items.findIndex(p=>p.datasetIndex===current?.datasetIndex&&p.index===current?.index);
    const start=Math.max(pos,0);
    const pick=key==='Home'?0:key==='End'?items.length-1:key==='ArrowLeft'||key==='ArrowUp'?
      (start+items.length-1)%items.length:(pos+1)%items.length;
    const {datasetIndex,index,point}=items[pick];
    const set=data.datasets[datasetIndex], value=set.data[index];
    const selection=[{datasetIndex,index}];
    displayPoint(datasetIndex,index);
    chart.setActiveElements(selection);
    chart.tooltip?.setActiveElements(selection,point.getCenterPoint());
    chart.update('none');
    text.textContent=[data.labels?.[index],set.label,value?.detail??value].filter(v=>v!=null).join(' · ');
  };
  el.addEventListener('focus',()=>{if(el.matches(':focus-visible'))navigate('Home');},{signal});
  el.addEventListener('keydown',e=>{
    if(e.ctrlKey||e.metaKey||e.altKey||!['Home','End','ArrowLeft','ArrowRight','ArrowUp','ArrowDown'].includes(e.key))return;
    e.preventDefault();navigate(e.key);
  },{signal});
  el.addEventListener('blur',()=>{
    chart.setActiveElements([]);
    chart.tooltip?.setActiveElements([],{x:0,y:0});chart.update('none');
  },{signal});
  el.dispatchEvent(new Event('daily-chart-mounted',{bubbles:true}));
  signal.addEventListener('abort',()=>chart.destroy(),{once:true});
}

function bindReport(root,signal) {
  for (const panel of root.querySelectorAll('[data-quantity]')) {
    const buttons=[...panel.querySelectorAll('[data-series]')];
    const select=i=>{
      buttons.forEach((b,j)=>{
        b.classList.toggle('du-tab-active',i===j);
        b.setAttribute('aria-pressed',String(i===j));
        const child=document.getElementById(b.getAttribute('aria-controls'));
        if (child) child.hidden=j!==i;
      });
      const chart=window.Chart?.getChart(panel.querySelector('canvas'));
      if (chart) {
        chart.data.datasets.forEach((series,j)=>chart.setDatasetVisibility(j,i===j));
        chart.update('none');
      }
    };
    buttons.forEach((b,i)=>b.onclick=()=>select(i));
    select(0);
    panel.addEventListener('daily-chart-mounted',()=>select(buttons.findIndex(b=>b.getAttribute('aria-pressed')==='true')),{signal});
  }
  for (const ledger of root.querySelectorAll('.ledger')) {
    const check=ledger.querySelector('#bookmarks');
    const rows=[...ledger.querySelectorAll('tbody tr')];
    const update=()=>{
      const mode=ledger.querySelector('[name=ledger-view]:checked')?.id||'volume';
      const active=rows.map(r=>!!r.querySelector('input:checked'));
      if(check) {
        if (!active.some(Boolean)) check.checked=false;
        check.disabled=!active.some(Boolean);
      }
      for(const cell of ledger.querySelectorAll('.category,.change,.base,.rate')) {
        cell.hidden=cell.classList.contains('category')?mode!=='composition':
          cell.classList.contains('change')?mode!=='volume':mode!=='sampling';
      }
      rows.forEach((r,i)=>r.hidden=!!check?.checked&&!active[i]);
      const chart=window.Chart?.getChart(ledger.querySelector('canvas'));
      if(!chart) return;
      chart.data.datasets.forEach((s,i)=>{
        chart.setDatasetVisibility(i,s.mode===mode);
        if (!s.allValues) s.allValues=s.data.slice();
        const hidden=new Set(rows.filter(r=>r.hidden).map(r=>r.querySelector('time')?.dateTime||r.querySelector('th a')?.textContent));
        s.data=s.allValues.map((n,i)=>hidden.has(chart.data.labels[i])?null:n);
      });
      chart.update('none');
    };
    ledger.addEventListener('change',update,{signal});
    ledger.addEventListener('daily-chart-mounted',update,{signal});
    update();
  }
}

function bindReplay(root,signal) {
  const dates=[...root.querySelectorAll('[data-day]')], pages=[...root.querySelectorAll('[data-step]')];
  const auto=root.querySelector('[data-play]');
  let current=dates.length-1,timer;
  const frame=i=>{
    current=i;
    for (const [index,button] of dates.entries()) {
      button.setAttribute('aria-pressed',String(index===i));
      button.classList.toggle('du-btn-active',index===i);
      pages[index].hidden=index!==i;
    }
    root.dispatchEvent(new CustomEvent('daily-replay-frame',{detail:dates[i]?.dataset.day}));
  };
  const stop=()=>{
    clearInterval(timer); timer=null;
    if(auto) auto.textContent=auto.dataset.auto;
  };
  dates.forEach((button,i)=>button.onclick=()=>{stop();frame(i);});
  if(auto) auto.onclick=()=>{
    if(timer) return stop();
    auto.textContent=auto.dataset.pause;
    timer=setInterval(()=>{if(!document.hidden) frame((current+1)%dates.length);},2500);
  };
  frame(current);
  signal.addEventListener('abort',stop,{once:true});
}

async function bindMap(el,signal) {
  await Promise.all([library('leaflet.js'),library('leaflet.css')]);
  if (signal.aborted) return;
  const {tiles,points}=JSON.parse(el.dataset.map), L=window.L;
  const root=el.closest('.map-deck')||el.parentElement;
  const bounds=[[0,0],[100,100]];
  const map=L.map(el,{crs:L.CRS.Simple,minZoom:-4,maxZoom:7,zoomSnap:0.25,scrollWheelZoom:false,
    zoomControl:false,attributionControl:false,maxBounds:[[-50,-50],[150,150]]});
  const fit=()=>map.fitBounds(bounds,{animate:false});
  for (const tile of tiles) L.imageOverlay(tile.src,[[100-tile.y-tile.height,tile.x],[100-tile.y,tile.x+tile.width]],{alt:tile.alt}).addTo(map);
  fit();
  L.control.attribution({prefix:'Leaflet'}).addTo(map);
  const pins=new Map();
  for(const point of points) {
    const marker=L.marker([100-point.y,point.x],{title:point.label,alt:point.label,keyboard:true}).addTo(map);
    const label=document.createElement('span');
    label.textContent=point.label;
    marker.bindTooltip(label);
    marker.on('click',()=>{
      if (point.href?.startsWith('/atlas?')) location.assign(point.href);
      else {
        const row=root.querySelector('.map-list [data-loc="'+CSS.escape(point.key)+'"]');
        row?.scrollIntoView({block:'center'});
        row?.querySelector('a,input,button')?.focus({preventScroll:true});
      }
    });
    pins.set(point.key,marker);
  }
  function checkMark(field) {
    const row=field.closest('[data-loc]');
    if (row) pins.get(row.dataset.loc)?.setOpacity(row.querySelector('[data-ink]:not(:checked)')?1:0.35);
  }
  root.querySelectorAll('[data-ink]').forEach(checkMark);
  root.addEventListener('daily-map-state',e=>checkMark(e.target),{signal});
  for (const btn of root.querySelectorAll('[data-zoom]')) {
    const action=btn.dataset.zoom;
    btn.onclick=()=> {
      if(action==='in') map.zoomIn();
      else if(action==='out') map.zoomOut();
      else if(action==='wide') {
        if(document.fullscreenElement) document.exitFullscreen();
        else el.requestFullscreen?.();
      } else fit();
    };
  }
  const resize=new ResizeObserver(()=>map.invalidateSize());
  resize.observe(el);
  signal.addEventListener('abort',()=>{ resize.disconnect();map.remove(); },{once:true});
}

function bindExport(root) {
  for(const button of root.querySelectorAll('[data-board-png],[data-route-png]')) {
    const sheet=button.hasAttribute('data-board-png')?root.querySelector('#my-board'):button.closest('#orchard');
    if (!sheet) continue;
    button.hidden=false;
    button.onclick=async()=>{
      button.disabled=true;
      try {
        await library('html-to-image.js');
        const url=await window.htmlToImage.toPng(sheet,{
          pixelRatio:2,backgroundColor:getComputedStyle(root).getPropertyValue('--card-bg').trim(),
          filter:n=>n.tagName!=='BUTTON'||n.hasAttribute('data-move')
        });
        const a=document.createElement('a');
        a.href=url; a.download='AzurPromilia-'+sheet.id+'.png'; a.click();
      } catch { button.textContent='导出失败，点此重试'; }
      finally {button.disabled=false;}
    };
  }
}

function revealHash(root) {
  let id;
  try {id=decodeURIComponent(location.hash.slice(1));} catch {return;}
  let node=document.getElementById(id);
  if(!node&&id.startsWith('film-')){
    node=document.getElementById('films');
    node?.scrollIntoView({block:'start'});
  }
  if (!node || !root.contains(node)) return;
  for (let p=node;p && p!==root;p=p.parentElement) if (p.tagName==='DETAILS') p.open=true;
  if(id.startsWith('film-')&&node.id===id){
    node.focus({preventScroll:true});
    requestAnimationFrame(()=>node.scrollIntoView({block:'start',behavior:'instant'}));
  }
}

function bindCover(root,signal) {
  const toggle=root.querySelector('[data-cover]');
  const carousel=document.getElementById('banner-carousel');
  if(!toggle||!carousel) return;
  const media=document.createElement('video');
  const reduced=matchMedia('(prefers-reduced-motion: reduce)');
  media.className='absolute inset-0 object-cover h-full w-full pointer-events-none';
  media.muted=true;
  media.defaultMuted=true;
  media.loop=true;
  media.playsInline=true;
  media.preload='none';
  media.hidden=true;
  media.setAttribute('aria-hidden','true');
  carousel.after(media);
  let inView=true;
  const stop=()=>{
    media.pause();
    media.removeAttribute('src');
    media.load();
    media.hidden=true;
  };
  const failed=()=>{
    if(signal.aborted) return;
    toggle.checked=false;
    stop();
    const caption=toggle.closest("label").querySelector('span:not([aria-hidden])');
    caption.textContent=toggle.dataset.retry;
  };
  const update=()=>{
    if(!toggle.checked) {stop();return;}
    if(!inView||document.hidden) {media.pause();return;}
    if(!media.hasAttribute('src')) media.src=toggle.dataset.cover;
    media.play().catch(e=>{if(e.name!=='AbortError')failed();});
  };
  media.addEventListener('playing',()=>{media.hidden=false;},{signal});
  media.addEventListener('error',failed,{signal});
  const storageKey='kibo:cover:motion';
  try {
    toggle.checked=!reduced.matches&&!navigator.connection?.saveData&&localStorage.getItem(storageKey)==='play';
  } catch {}
  toggle.addEventListener('change',()=>{
    try {localStorage.setItem(storageKey,toggle.checked?'play':'still');} catch {}
    update();
  },{signal});
  document.addEventListener('visibilitychange',update,{signal});
  reduced.addEventListener('change',()=>{if(reduced.matches){toggle.checked=false;update();}},{signal});
  const watcher=new IntersectionObserver(([e])=>{inView=e.isIntersecting;update();});
  watcher.observe(carousel);
  signal.addEventListener('abort',()=>{watcher.disconnect();stop();media.remove();},{once:true});
  toggle.closest('label').hidden=false;
  if(toggle.checked) update();
}

// Preserve only the three public display preferences inside this browser tab.
// Never propagate a private code, an identifier, a form, or a user search.
import {localizeShell} from './theme-text.mjs';
function continueReading(root) {
  const options={region:['cn','jp','global'],lang:['zh-CN','zh-TW','ja-JP'],edition:['zh-CN','zh-TW','ja-JP','en-US']};
  const selected={};
  const query=new URLSearchParams(location.search);
  const catalog=!root&&/^\/(?:devices|projects|friends|timeline|diary|archive|albums(?:\/(?:hero|gear|anima|kibo))?)\/?$/.test(location.pathname);
  for(const [k,allowed] of Object.entries(options)){
    const key='daily:context:'+k;
    const value=query.get(k)??(k==='lang'?root?.lang:null);
    try{
      if((root||catalog)&&allowed.includes(value))sessionStorage.setItem(key,value);
      const prior=sessionStorage.getItem(key);
      if(allowed.includes(prior))selected[k]=prior;
    }catch{}
    if(!selected[k]&&(root||catalog)&&allowed.includes(value))selected[k]=value;
  }
  localizeShell(document.documentElement,root?.lang||selected.lang||'zh-CN');
  if(root)return;
  const paths=['/','/news','/draws','/wild','/memory','/hatch','/notices','/rank','/atlas'];
  for(const a of document.querySelectorAll('a[href^="/"]')){
    const dest=new URL(a.getAttribute('href'),location.origin);
    if(dest.origin!==location.origin||!paths.includes(dest.pathname)||dest.searchParams.has('day'))continue;
    if(selected.region&&!dest.searchParams.has('region'))dest.searchParams.set('region',selected.region);
    if(selected.lang&&!dest.searchParams.has('lang'))dest.searchParams.set('lang',selected.lang);
    if(dest.pathname==='/atlas'&&!dest.searchParams.has('edition'))
      dest.searchParams.set('edition',selected.edition||selected.lang||'zh-CN');
    const path=dest.pathname+dest.search+dest.hash;
    if(path!==a.getAttribute('href'))a.setAttribute('href',path);
  }
  for(const button of document.querySelectorAll('[data-url]')){
    const href=button.closest('[data-title]')?.querySelector('a[href^="/atlas?"]')?.href;
    if(href)button.dataset.url=href;
  }
  if(catalog)return selected;
}

// Return to the selected item in long theme galleries. Preserve the index,
// filter tab and viewport offset in this history entry only. Never persist
// destinations, search text, form values or user identifiers.
const listLink='main .project-card a[href],main a.device-card,main .gallery-photo-card a[href],main #friends-grid a[href],main .timeline-card a[href]';
let restoring=0;
document.addEventListener('click',e=>{
  if(e.button||e.metaKey||e.ctrlKey||e.shiftKey||e.altKey)return;
  const a=e.target.closest?.(listLink);
  if(!a)return;
  const tab=document.querySelector('main .filter-tabs-item.active');
  ++restoring;
  const item={pos:[...document.querySelectorAll(listLink)].indexOf(a),
    top:a.getBoundingClientRect().top,filter:tab?.dataset.filterValue,
    list:!!a.closest('.u308.is-list')};
  try{history.replaceState({...history.state,dailyReturn:item},'');}catch{}
},true);
function resumeDirectory(){
  const ref=history.state?.dailyReturn;
  if(!ref||!Number.isSafeInteger(ref.pos)||!Number.isFinite(ref.top))return;
  const a=document.querySelectorAll(listLink)[ref.pos];
  if(!a)return;
  const ticket=++restoring;
  const adjust=()=>{
    if(ticket!==restoring||!a.isConnected)return;
    if(ref.filter){
      const tab=[...document.querySelectorAll('main .filter-tabs-item')].find(el=>el.dataset.filterValue===ref.filter);
      if(tab&&!tab.classList.contains('active'))tab.click();
    }
    if(!a.getClientRects().length||(ref.list&&!a.closest('.u308.is-list')))return;
    const delta=a.getBoundingClientRect().top-ref.top;
    if(Math.abs(delta)>2)window.scrollBy({top:delta,behavior:'instant'});
  };
  // Stop as soon as the selected item has settled. A delayed scroll to
  // the previous card can otherwise undo a quick tap on the next one.
  const started=performance.now();
  let settled=0;
  function align(){
    if(ticket!==restoring||!a.isConnected)return;
    adjust();
    const home=(!ref.list||a.closest('.u308.is-list'))&&a.getClientRects().length&&Math.abs(a.getBoundingClientRect().top-ref.top)<3;
    settled=home?settled+1:0;
    if(settled<3&&performance.now()-started<(ref.list?1800:350))requestAnimationFrame(align);
  }
  requestAnimationFrame(align);
}
for(const event of ['wheel','touchstart','keydown','pointerdown'])addEventListener(event,()=>++restoring,{passive:true});
addEventListener('pageshow',resumeDirectory);
document.addEventListener('swup:page:view',resumeDirectory);
// A native hash navigation (e.g. opening the current deep link twice)
// leaves an entry without Swup's source marker. Swup quite correctly
// ignores these entries. If the document changed in the meantime, the
// browser only updates the address, so restore the corresponding GET.
let renderedPath;
window.addEventListener('popstate',event=>{
  if(event.state?.source==='swup'||!renderedPath)return;
  const target=location.pathname+location.search;
  if(target===renderedPath)return;
  requestAnimationFrame(()=>{
    if(target===location.pathname+location.search&&target!==renderedPath)location.reload();
  });
});
let active,controller,staticMain;
function attach(){
  const root=document.querySelector('main [data-daily]');
  const main=root||document.querySelector('main #content-wrapper')||document.querySelector('main');
  if(active===root&&staticMain===main)return;
  controller?.abort();active=root;staticMain=main;
  renderedPath=location.pathname+location.search;
  const preferences=continueReading(root);
  controller=new AbortController();
  const signal=controller.signal;
  if(preferences&&[preferences.lang,preferences.edition].some(v=>v&&v!=='zh-CN')){
    import('./catalog-text.mjs').then(m=>m.localizeCatalog(main,preferences,signal)).catch(()=>{
      // Offline or switching pages: the original theme links and names still work.
      if(!signal.aborted&&main)main.dataset.catalogFallback='';
    });
  }
  if(main)import('./lucian.mjs?ux=20').then(m=>m.enhance(main,root,signal)).catch(()=>{
    // Every link, input and submit action is usable before enhancement.
    if(!signal.aborted)main.dataset.motionFallback='';
  });
  if(!root){
    resumeDirectory();
    const tables=main?.querySelectorAll('table[data-slot="table"]');
    if(tables?.length)import('./data-table.mjs?ux=20').then(lib=>{
      for(const table of tables)lib.enhance(table,signal);
    });
    return;
  }
  const links=JSON.parse(root.dataset.navigation||'{}');
  for(const link of document.querySelectorAll('a[href]')) {
    if(link.closest('[data-daily]')) continue;
    const url=link.dataset.mizRoute||link.getAttribute('href');
    if(Object.hasOwn(links,url)) {link.dataset.mizRoute=url;link.setAttribute('href',links[url]);}
  }
  for(const group of root.querySelectorAll('.press-tabs:has([data-issue-kind])')){
    const filters=[...group.querySelectorAll('[data-issue-kind]')];
    const list=group.nextElementSibling;
    if(!list?.classList.contains('press-list')) continue;
    const choose=target=>{
      const kind=target.dataset.issueKind;
      for(const control of filters){
        control.classList.toggle('active',control===target);
        control.setAttribute('aria-pressed',String(control===target));
      }
      let visible=0;
      for(const row of list.querySelectorAll('[data-issue]')){
        row.hidden=kind!=='-1' && row.dataset.issue!==kind;
        if(row.previousElementSibling)row.previousElementSibling.hidden=row.hidden||!visible;
        if(!row.hidden) row.firstElementChild.textContent=String(++visible);
      }
    };
    group.hidden=false;
    for(const toggle of filters)toggle.addEventListener('click',()=>choose(toggle),{signal});
  }
  for(const tabs of root.querySelectorAll('[data-groups]')){
    const buttons=[...tabs.querySelectorAll('[data-group]')];
    const show=button=>{
      for(const b of buttons) {
        b.setAttribute('aria-pressed',String(b===button));
        b.classList.toggle('du-tab-active',b===button);
      }
      const group=button.dataset.group;
      for(const tray of tabs.querySelectorAll('[data-tray]'))
        tray.hidden=group!=='all' && group!=='kit-all' && tray.id!==group;
    };
    buttons.forEach(b=>b.onclick=()=>show(b));
    if(buttons.length) show(buttons.find(b=>b.getAttribute('aria-pressed')==='true')||buttons.at(-1));
  }
  for(const item of root.querySelectorAll('.clip-player')){
    const panel=item.querySelector('.clip-frame'), source=item.querySelector('template')?.content.firstElementChild;
    if(panel && source) item.ontoggle=()=>panel.replaceChildren(...(item.open?[source.cloneNode(true)]:[]));
  }
  if(root.hasAttribute('data-rank')&&root.querySelector('[data-mine]')) {
    import('./personal.mjs').then(({personal})=>personal(root,signal,library)).catch(()=>{});
  }
  const tool=root.querySelector('[data-try-build]');
  if(tool){
    const config=JSON.parse(tool.dataset.tryBuild);
    import('./fitting.mjs').then(({fitting})=>{
      if(signal.aborted)return;
      const details=fitting(tool,config);
      if(location.hash==='#try-build')details.open=true;
    }).catch(()=>{});
  }
  if(root.querySelector('#matches [data-team-options]')){
    import('./team.mjs').then(m=>{if(!signal.aborted)m.planner(root)}).catch(()=>{});
  }
  if(root.querySelector('#routine[data-agenda]')){
    import('./supply.mjs').then(m=>{if(!signal.aborted)m.itinerary(root,signal)}).catch(()=>{});
  }
  if(root.querySelector('[data-supply-plan]')){
    import('./supply.mjs').then(m=>{if(!signal.aborted)m.supplies(root)}).catch(()=>{});
  }
  const slot=root.querySelector('[data-crafting]');
  if(slot){
    const config=JSON.parse(slot.dataset.crafting);
    import('./memory-plan.mjs').then(({planner})=>{
      if(signal.aborted)return;
      const details=planner(slot,config,config.pool);
      if(details){
        slot.querySelector('[data-recipe-reference]')?.remove();
        if(location.hash==='#materials')details.open=true;
      }
    }).catch(()=>{});
  }
  bindCover(root,signal);
  bindRecords(root,signal);
  bindExport(root);
  const tables=root.querySelectorAll('table[data-slot=table]:has(thead)');
  if (tables.length) {
    const observer=new IntersectionObserver(entries=>{
      for(const {target,isIntersecting} of entries) if (isIntersecting) {
        observer.unobserve(target);
        import('./data-table.mjs?ux=20').then(lib=>lib.enhance(target,signal)).catch(()=>{target.hidden=false;});
      }
    },{rootMargin:'200px'});
    for(const table of tables) observer.observe(table);
    signal.addEventListener('abort',()=>observer.disconnect(),{once:true});
  }
  root.querySelectorAll('[data-replay]').forEach(el=>bindReplay(el,signal));
  bindReport(root,signal);
  const charts=new IntersectionObserver(items=>{
    for(const {target,isIntersecting} of items) if(isIntersecting){
      charts.unobserve(target);
      bindChart(target,signal).catch(()=>target.parentElement.hidden=true);
    }
  },{rootMargin:'300px'});
  for(const plot of root.querySelectorAll('canvas[data-line]'))charts.observe(plot);
  signal.addEventListener('abort',()=>charts.disconnect(),{once:true});
  root.querySelectorAll('[data-map]').forEach(el=>bindMap(el,signal).catch(()=>el.hidden=true));
  revealHash(root);
  window.addEventListener('hashchange',()=>revealHash(root),{signal});
}
attach();
// Swup can replace either just the main container or a whole page.
new MutationObserver(attach).observe(document.body,{childList:true,subtree:true});
