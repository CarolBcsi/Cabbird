// Lucian UX/UI Prompt · MIT (c) 2026 Seokwoooo · https://lucianlabs.dev/uxui-prompt/
// Source layouts #154 / #155 / #400. Only feed page values; no synthetic series.
const language=el=>el.closest('[lang]')?.lang||'zh-CN';
function wording(el,cn,tw,ja){
  const code=language(el);return code==='ja-JP'?ja:code==='zh-TW'?tw:cn;
}
function component(template){
  const fragment=document.createElement('template');fragment.innerHTML=template;
  return fragment.content.firstElementChild;
}
const radarMarkup=`<div class="ux u154"><svg class="radar" viewBox="0 0 300 225" aria-hidden="true"><g class="rings"></g><polygon class="a" fill="#5A79CC44" stroke="#5A79CC"/><polygon class="b" fill="#D78D5344" stroke="#D78D53"/><g class="labels"></g></svg><div class="controls"><button type="button" data-k="0" aria-pressed="true"></button><button type="button" data-k="1" aria-pressed="false"></button></div><div class="status" aria-live="polite"></div></div>`;

function radar(table,signal){
  const rows=Array.from(table.tBodies[0]?.rows||[]);
  const header=table.tHead?.rows[0];
  if(rows.length!==6||!header||header.cells.length<3||rows.some(r=>r.cells.length!==header.cells.length))return;
  const traits=rows.map(r=>r.cells[0].textContent.trim());
  const labels=Array.from(header.cells).slice(1).map(c=>c.textContent.trim());
  const digits=rows.map(r=>Array.from(r.cells).slice(1).map(cell=>cell.textContent.trim()));
  if(digits.flat().some(t=>!/^\d+(?:\.\d+)?[%％]$/.test(t)))return;
  const all=labels.map((_,i)=>digits.map(row=>Number.parseFloat(row[i])));
  const order=all.map((v,i)=>[i,v.reduce((n,d)=>n+d,0)]).sort((a,b)=>b[1]-a[1]);
  const picked=[order[0][0],order[1][0]];
  const scale=Math.min(100,Math.max(10,Math.ceil(Math.max(...all.flat())/10)*10));
  if(!order[0][1])return;
  const root=component(radarMarkup);
  const q=s=>root.querySelector(s),qa=s=>[...root.querySelectorAll(s)];
  const colors=['#5A79CC','#D78D53'];
  const angles=Array.from({length:6},(_,i)=>-Math.PI/2+i*Math.PI/3);
  function pts(v){return angles.map((a,i)=>[150+Math.cos(a)*87*v[i],112+Math.sin(a)*87*v[i]].join(',')).join(' ')}q('.rings').innerHTML=[.25,.5,.75,1].map(v=>`<polygon class="gridline" points="${pts(Array(6).fill(v))}"/>`).join('');let k=0;
  function morph(el,v){if(el._af)cancelAnimationFrame(el._af);let target=pts(v).split(' ').map(x=>x.split(',').map(Number)),from=(el.getAttribute('points')||pts(v)).split(' ').map(x=>x.split(',').map(Number)),start=performance.now(),duration=matchMedia('(prefers-reduced-motion:reduce)').matches?0:420;function tick(now){let t=duration?Math.min(1,(now-start)/duration):1;t=1-Math.pow(1-t,3);el.setAttribute('points',target.map((p,i)=>p.map((n,j)=>from[i][j]+(n-from[i][j])*t).join(',')).join(' '));if(t<1)el._af=requestAnimationFrame(tick)}tick(start)}
  for(const a of angles){
    const lbl=document.createElementNS('http://www.w3.org/2000/svg','text');
    lbl.setAttribute('x',150+Math.cos(a)*105);
    lbl.setAttribute('y',108+Math.sin(a)*97);
    lbl.setAttribute('text-anchor','middle');q('.labels').append(lbl);
  }
  const legend=qa('.controls button');
  const compare=wording(table,'比较档位','比較檔位','ランク比較');
  const outer=wording(table,'外圈','外圈','外周');
  const controls=legend.map((btn,j)=>{
    const select=document.createElement('select');
    select.className='du-select du-select-sm u434-f';
    for(const value of labels)select.add(new Option(value,value));
    select.value=labels[picked[j]];
    select.setAttribute('aria-label',compare+' '+(j+1));
    btn.after(select);
    select.addEventListener('change',()=>{
      const next=select.selectedIndex;
      if(picked[1-j]===next)picked[1-j]=picked[j];
      picked[j]=next;k=j;draw();
    },{signal});
    btn.addEventListener('click',()=>{k=j;draw();},{signal});
    return select;
  });
  function draw(){
    const profiles=picked.map(i=>all[i].map(x=>x/scale));
    morph(q('.a'),profiles[0]);morph(q('.b'),profiles[1]);
    for(const [idx,obj] of [q('.a'),q('.b')].entries()){
      obj.style.opacity=idx===k?1:.35;
      legend[idx].setAttribute('aria-pressed',String(idx===k));
      legend[idx].textContent=idx===k?wording(table,'已选','已選','選択中'):wording(table,'切换','切換','切替');
      legend[idx].style.borderBottom='3px solid '+colors[idx];
      legend[idx].setAttribute('aria-label',compare+' · '+labels[picked[idx]]);
      controls[idx].value=labels[picked[idx]];
    }
    const values=digits.map(row=>row[picked[k]]);
    qa('.labels text').forEach((lbl,j)=>{
      const val=document.createElementNS('http://www.w3.org/2000/svg','tspan');
      val.setAttribute('x',lbl.getAttribute('x'));val.setAttribute('dy','13');
      val.setAttribute('font-weight','bold');val.textContent=values[j];
      lbl.textContent=traits[j];lbl.append(val);
    });
    q('.status').textContent=compare+' · '+labels[picked[0]]+' / '+labels[picked[1]]+' · '+outer+' '+scale+'%';
    root.dataset.state=k+':'+picked.join(',');
  }
  table.closest('.heat').before(root);
  draw();
  signal.addEventListener('abort',()=>{
    for(const o of qa('polygon'))if(o._af)cancelAnimationFrame(o._af);
    root.remove();
  },{once:true});
}

const scatterMarkup=`<div class="ux u155"><div class="inline"><small></small><button type="button" class="filter" aria-pressed="false">≤ 10%</button></div><div class="plot" role="group" aria-label=""><div class="region"></div></div><div class="axis"><small></small><small></small></div><div class="status" aria-live="polite"></div></div>`;
function scatter(el,data,signal){
  const d=data.datasets[0]?.data||[],names=data.labels;
  if(!names||d.length!==names.length||d.length<2||d.length>7||d.some(v=>!Number.isFinite(v)||v<0||v>100))return;
  const root=component(scatterMarkup);
  const q=s=>root.querySelector(s),qa=s=>[...root.querySelectorAll(s)];
  const label=el.getAttribute('aria-label')||'';
  const share=wording(el,'占比','佔比','割合');
  const category=wording(el,'分类','分類','種類');
  q('.plot').setAttribute('aria-label',label);
  q('.inline small').textContent=share+' · '+category;
  q('.axis small').textContent=share+' ↑';
  q('.axis small:last-child').textContent=category+' →';
  const rows=[...el.closest('.orbit').querySelectorAll('tbody tr')];
  const value=i=>names[i]+' · '+d[i]+'%'+(rows[i]?.cells[1]?' · '+rows[i].cells[1].textContent:'');
  const filterLimit=10;
  q('.filter').hidden=!d.some(v=>v<=filterLimit)||d.every(v=>v<=filterLimit);
  d.forEach((v,i)=>{
    const btn=document.createElement('button');
    btn.type='button';btn.className='point';btn.dataset.i=i;
    btn.setAttribute('aria-label',value(i));
    btn.style.left=((i+.5)/d.length*100)+'%';btn.style.bottom=v+'%';
    btn.title=value(i);
    const note=document.createElement('small');
    note.className='absolute left-1/2 -translate-x-1/2 whitespace-nowrap tabular-nums';
    note.textContent=d[i]+'%';
    note.classList.add(v>=85?'top-6':'bottom-6');btn.append(note);
    q('.plot').append(btn);
  });
  let filter=false,selected=-1;
  function draw(){
    qa('.point').forEach((b,i)=>{
      b.disabled=filter&&d[i]>filterLimit;b.style.opacity=b.disabled?'.18':'1';
      b.setAttribute('aria-pressed',String(i===selected));
      rows[i]?.classList.toggle('bg-muted',i===selected);
    });
    q('.region').style.opacity=filter?1:0;
    q('.filter').setAttribute('aria-pressed',String(filter));
    q('.status').textContent=selected<0?names.filter((_,i)=>!filter||d[i]<=filterLimit).join(' · '):value(selected);
    root.dataset.state=filter+':'+selected;
  }
  const preview=i=>q('.status').textContent=value(i);
  qa('.point').forEach((b,i)=>{
    b.addEventListener('click',()=>{selected=selected===i?-1:i;draw();},{signal});
    b.addEventListener('focus',()=>preview(i),{signal});
    b.addEventListener('pointerenter',()=>{if(!b.disabled)preview(i);},{signal});
    b.addEventListener('pointerleave',draw,{signal});
    b.addEventListener('blur',draw,{signal});
  });
  q('.filter').addEventListener('click',()=>{filter=!filter;selected=-1;draw();},{signal});
  draw();
  const parent=el.parentElement;
  parent.before(root);parent.hidden=true;
  signal.addEventListener('abort',()=>{root.remove();parent.hidden=false;},{once:true});
}

const groupMarkup=`<div class="ux u400">
  <div class="u400-hd"><b></b><button type="button" class="u400-sw" role="switch" aria-checked="false"><i></i></button></div>
  <div class="u400-dt" aria-live="polite"></div>
  <svg class="u400-sv" viewBox="0 0 300 480" aria-hidden="true"><defs><linearGradient class="u400-gr" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#6366F1" stop-opacity=".35"/><stop offset="1" stop-color="#6366F1" stop-opacity="0"/></linearGradient><clipPath class="u400-cp"><rect x="0" y="0" width="0" height="480"/></clipPath></defs><g class="u400-g"></g></svg>
  <div class="u400-ov" tabindex="0" role="img" aria-label=""></div>
</div>`;
let count=0;
function replay(el,data,signal){
  const {labels,datasets}=data;
  if(!labels?.every(x=>/^\d{4}-\d\d-\d\d$/.test(x))||labels.length<2||datasets.length>8)return;
  const root=component(groupMarkup);
  const g=root.querySelector('.u400-g'), ov=root.querySelector('.u400-ov'), dt=root.querySelector('.u400-dt'), sw=root.querySelector('.u400-sw'), cpr=root.querySelector('.u400-cp rect');
  const rm=matchMedia('(prefers-reduced-motion:reduce)').matches;
  const uid='u400-'+(++count);
  root.querySelector('.u400-gr').id=uid+'g';root.querySelector('.u400-cp').id=uid+'c';
  const NM=datasets.map(s=>s.label),COL=['#6366F1','#10B981','#F59E0B','#F43F5E','#5A79CC','#D78D53','#249B82','#C27440'];
  const N=labels.length,XL=22,XR=282,TOP=74,STEP=86,PH=50;
  const scope=el.closest('[data-replay]');
  const buttons=[...scope.querySelectorAll('[data-day]')];
  let cmp=false,hov=-1,selected=labels.indexOf(scope.querySelector('[data-day][aria-pressed=true]')?.dataset.day);
  const choose=()=>{
    const btn=buttons.find(item=>item.dataset.day===labels[hov]);
    if(btn)btn.click();
  };
  const CUR=datasets.map(s=>s.data);
  // A missing date interrupts both curves. Compare only adjacent calendar days.
  const PRV=CUR.map(s=>s.map((_,i)=>i&&Date.parse(labels[i])-Date.parse(labels[i-1])===86400000?s[i-1]:null));
  const ceiling=Math.max(1,...CUR.flat().filter(Number.isFinite))*1.10;
  const RNG=CUR.map(()=>[0,ceiling]);
  const height=TOP+STEP*NM.length+30;
  const svg=root.querySelector('.u400-sv');
  svg.setAttribute('viewBox','0 0 300 '+height);
  cpr.setAttribute('height',height);
  const label=el.getAttribute('aria-label');
  root.querySelector('.u400-hd b').textContent=label;
  sw.append(wording(el,'对比前一天','對比前一天','前日比'));
  root.style.setProperty('--view-h',height);
  const action=wording(el,'左右移动查看同一天的全部记录','左右移動查看同一天的全部記錄','左右で同じ日の内訳を確認');
  ov.setAttribute('aria-label',label+' · '+action);
  ov.setAttribute('role','slider');
  ov.setAttribute('aria-valuemin','1');ov.setAttribute('aria-valuemax',N);
  function X(i) { return XL + i / (N - 1) * (XR - XL); }
  function Y(k, v) { var r = RNG[k], t = TOP + k * STEP + 22; return t + PH - (v - r[0]) / (r[1] - r[0]) * PH; }
  function line(s,k,fill=false){
    const base=Y(k,0);
    let d='',from=null,x;
    for(let i=0;i<=s.length;i++){
      if(!Number.isFinite(s[i])){
        if(fill&&from!==null)d+='L'+x+' '+base+' L'+from+' '+base+' Z';
        from=null;continue;
      }
      x=X(i).toFixed(1);
      d+=(from===null?'M':'L')+x+' '+Y(k,s[i]).toFixed(1);
      if(from===null)from=x;
    }
    return d;
  }
  let h='';
  NM.forEach((_,k)=>{
    const t=TOP+k*STEP,base=Y(k,0);
    h += '<text class="u400-nm" x="' + XL + '" y="' + (t + 8) + '"></text><text class="u400-v" x="' + XR + '" y="' + (t + 10) + '"></text><text class="u400-dl" x="' + (XR - 58) + '" y="' + (t + 9) + '"></text>';
    h += '<line x1="' + XL + '" x2="' + XR + '" y1="' + base + '" y2="' + base + '" stroke="currentColor" stroke-opacity=".1"/>';

    h+='<g class="u400-gh" style="opacity:0"><path d="'+line(PRV[k],k)+'" fill="none" stroke="currentColor" stroke-opacity=".35" stroke-width="1.5" stroke-dasharray="3 3"/></g>';
    h+='<g clip-path="url(#'+uid+'c)">';
    if(k===0)h+='<path d="'+line(CUR[k],k,true)+'" fill="url(#'+uid+'g)"/>';
    h+='<path d="'+line(CUR[k],k)+'" fill="none" stroke="'+COL[k]+'" stroke-width="2" stroke-linejoin="round"/>';
    CUR[k].forEach((v,i)=>{
      if(Number.isFinite(v)&&(N<16||(!Number.isFinite(CUR[k][i-1])&&!Number.isFinite(CUR[k][i+1]))))
        h+='<circle cx="'+X(i)+'" cy="'+Y(k,v)+'" r="2.1" fill="'+COL[k]+'"/>';
    });
    h+='</g><circle class="u400-dot" r="4" fill="'+COL[k]+'"/>';
  });
  h+='<line class="u400-xh" y1="'+(TOP+14)+'" y2="'+(TOP+(NM.length-1)*STEP+22+PH)+'"/>';
  const ticks=new Set([0,Math.round((N-1)/3),Math.round(2*(N-1)/3),N-1]);
  for(const i of ticks)h+='<text class="u400-tk" x="'+X(i)+'" y="'+(height-19)+'">'+labels[i].slice(5).replace('-','/')+'</text>';
  g.innerHTML=h;
  g.querySelectorAll('.u400-nm').forEach((o,k)=>o.textContent=NM[k]);
  var VT = g.querySelectorAll('.u400-v'), DL = g.querySelectorAll('.u400-dl'), GH = g.querySelectorAll('.u400-gh'), DOT = g.querySelectorAll('.u400-dot'), XH = g.querySelector('.u400-xh');
  function show(i) {
    var d = i < 0 ? (selected<0?N-1:selected) : i;
    root.classList.toggle('is-hov', i >= 0||selected>=0&&selected<N-1);
    const date=labels[d];
    dt.textContent=date+' · '+wording(el,'左右滑动查看','左右滑動檢視','左右で移動');
    ov.setAttribute('aria-valuenow',d+1);
    ov.setAttribute('aria-valuetext',date+' · '+NM.map((name,k)=>name+' '+(CUR[k][d]??'—')).join(' · '));
    XH.setAttribute('x1',X(d));XH.setAttribute('x2',X(d));
    NM.forEach((_,k)=>{
      const v=CUR[k][d],prev=PRV[k][d],has=Number.isFinite(v);
      VT[k].textContent=has?v.toLocaleString():'—';
      DOT[k].style.visibility=has?'visible':'hidden';
      if(has){DOT[k].setAttribute('cx',X(d));DOT[k].setAttribute('cy',Y(k,v));}
      const p=has&&Number.isFinite(prev)&&prev>0?(v-prev)/prev*100:null;
      DL[k].textContent=p===null?'—':(p>=0?'+':'')+p.toFixed(0)+'%';
      DL[k].setAttribute('fill',p===null?'currentColor':p>=0?'#10B981':'#F43F5E');DL[k].style.opacity=cmp?1:0;
    });
  }
  function pick(e) { var r = ov.getBoundingClientRect(), k = 300 / root.getBoundingClientRect().width, x = (e.clientX - r.left) * k + 12; return Math.max(0, Math.min(N - 1, Math.round((x - XL) / (XR - XL) * (N - 1)))); }
  ov.addEventListener('pointermove', function (e) { hov = pick(e); show(hov); });
  ov.addEventListener('pointerdown', function (e) { hov = pick(e); show(hov); choose(); });
  ov.addEventListener('pointerleave', function () { hov = -1; show(-1); });
  ov.addEventListener('keydown', function (e) { var d = e.key === 'ArrowRight' ? 1 : e.key === 'ArrowLeft' ? -1 : 0; if(e.key==='Enter'||e.key===' '){e.preventDefault();choose();return;} if (e.key === 'Escape') { hov = -1; show(-1); return; } if(e.key==='Home'||e.key==='End'){e.preventDefault();hov=e.key==='Home'?0:N-1;show(hov);return;} if (!d) return; e.preventDefault(); hov = Math.max(0, Math.min(N - 1, (hov < 0 ? (selected<0?N-1:selected) : hov) + d)); show(hov); });
  ov.addEventListener('blur', function () { hov = -1; show(-1); });
  sw.addEventListener('click', function () { cmp = !cmp; sw.setAttribute('aria-checked', cmp); GH.forEach(function (el) { el.style.opacity = cmp ? 1 : 0; }); show(hov); });
  if (!rm && 'IntersectionObserver' in window) {
    var done = false, io = new IntersectionObserver(function (es) {
      if (!es[0].isIntersecting || done) return; done = true; io.disconnect();
      var t0 = performance.now();
      (function f(now) { if(signal.aborted)return; var k = Math.min(1, (now - t0) / 1000), e = 1 - Math.pow(1 - k, 3); cpr.setAttribute('width', (XL + (XR - XL + 4) * e).toFixed(1)); if (k < 1) requestAnimationFrame(f); })(t0);
    });
    io.observe(root);
    signal.addEventListener('abort',()=>io.disconnect(),{once:true});
  } else cpr.setAttribute('width', 300);
  show(-1);

  scope.addEventListener('daily-replay-frame',e=>{
    selected=labels.indexOf(e.detail);
    if(selected>=0){hov=-1;show(-1);}
  },{signal});
  const parent=el.parentElement;
  parent.before(root);parent.hidden=true;
  signal.addEventListener('abort',()=>{root.remove();parent.hidden=false;},{once:true});
}

export function insights(root,signal){
  for(const table of root.querySelectorAll('#axes .heat table'))radar(table,signal);
  for(const el of root.querySelectorAll('.orbit canvas[data-line],.replay canvas[data-line]')){
    const data=JSON.parse(el.dataset.line);
    if(el.closest('.orbit'))scatter(el,data,signal);
    else replay(el,data,signal);
  }
}
