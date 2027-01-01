// Lucian UX/UI Prompt #096 · Seokwoooo (MIT), https://lucianlabs.dev/uxui-prompt/#096
// Chart.js supplies the scales, ticks, keyboard focus & accessible values.
// Bind the original paths and cursor to observed samples, never demo points.
const template=`<svg viewBox="0 0 340 236" aria-hidden="true">
      <defs><linearGradient class="u096-gd" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-opacity=".3"/><stop offset="1" stop-opacity="0"/></linearGradient><clipPath class="u096-cp"><rect x="0" y="-20" height="276" width="340"/></clipPath></defs>
      <line class="u096-ref" x1="0" x2="340"/>
      <path class="u096-base"/>
      <g class="u096-clip"><path class="u096-area"/><path class="u096-line"/></g>
      <circle class="u096-ev" r="4"/>
      <line class="u096-cur" y1="0" y2="236"/>
      <circle class="u096-ring" r="5"/><circle class="u096-dot" r="5.5"/>
    </svg>
    <span class="u096-tag"></span>`;
let sequence=0;
export function priceTrace(canvas,data,signal){
  const root=canvas.parentElement, uid='u096-'+(++sequence);
  const single=data.datasets.length===1 && !data.control && !data.kind &&
    data.datasets[0].showLine!==false && data.labels?.length>1;
  const ch=document.createElement('div');
  ch.className='u096-ch';
  ch.setAttribute('aria-hidden','true');
  ch.innerHTML=template;
  root.classList.add('u096');
  canvas.after(ch);
  const q=s=>ch.querySelector(s);
  const svg=q('svg'), tag=q('.u096-tag'), base=q('.u096-base'), line=q('.u096-line'),
    area=q('.u096-area'), ref=q('.u096-ref'), cur=q('.u096-cur'), dot=q('.u096-dot'),
    ring=q('.u096-ring'), ev=q('.u096-ev'), rect=q('.u096-cp rect');
  const rm=matchMedia('(prefers-reduced-motion: reduce)');
  q('.u096-gd').id=uid+'g';q('.u096-cp').id=uid+'c';
  area.setAttribute('fill','url(#'+uid+'g)');
  q('.u096-clip').setAttribute('clip-path','url(#'+uid+'c)');
  let back=0, wasActive=false, last=-1, points=[], key='';
  function place(index,active){
    if(!points[index])return;
    const {x,y,text,color}=points[index];
    ch.style.setProperty('--c',color);
    rect.setAttribute('width',x.toFixed(1));
    cur.setAttribute('x1',x);cur.setAttribute('x2',x);
    dot.setAttribute('cx',x);dot.setAttribute('cy',y);
    ring.setAttribute('cx',x);ring.setAttribute('cy',y);
    if(active&&tag.textContent!==text)tag.textContent=text;
    if(active){
      const cw=ch.clientWidth,tw=tag.offsetWidth;
      tag.style.setProperty('--tx',Math.max(8,Math.min(cw-tw-8,x-tw/2)).toFixed(1)+'px');
    }
  }
  function goBack(){
    cancelAnimationFrame(back);
    back=0;
    if(rm.matches){place(points.length-1,false);return;}
    const from=last,t0=performance.now(),dur=450;
    (function f(n){
      back=0;
      if(!root.isConnected||signal.aborted||!points.length)return;
      // The first rAF timestamp can precede the blur event in the same frame.
      const t=Math.max(0,Math.min(1,(n-t0)/dur)),e=1-Math.pow(1-t,3);
      // Missing dates have no cursor stop, including on the return journey.
      const stop=points.length-1;
      place(Math.round(stop+(Math.min(from,stop)-stop)*(1-e)),false);
      if(t<1)back=requestAnimationFrame(f);
    })(t0);
  }
  function paint({width,height,chartArea:bounds},values){
    svg.setAttribute('viewBox','0 0 '+width+' '+height);
    rect.setAttribute('height',height+20);
    cur.setAttribute('y1',bounds.top);cur.setAttribute('y2',bounds.bottom);
    if(!single)return;
    let d='',fill='',start=null,previous=null;
    for(const p of [...values,null]){
      if(!p){
        if(previous)fill+='L'+previous.x+' '+bounds.bottom+'L'+start.x+' '+bounds.bottom+'Z';
        start=previous=null;continue;
      }
      if(!start)start=p;
      const part=(previous?'L':'M')+p.x.toFixed(1)+' '+p.y.toFixed(1);
      d+=part;fill+=part;previous=p;
    }
    base.setAttribute('d',d);line.setAttribute('d',d);area.setAttribute('d',fill);
    const first=points[0],peak=points.reduce((a,b)=>a.y<=b.y?a:b);
    ref.setAttribute('x1',bounds.left);ref.setAttribute('x2',bounds.right);
    ref.setAttribute('y1',first.y);ref.setAttribute('y2',first.y);
    ev.setAttribute('cx',peak.x);ev.setAttribute('cy',peak.y);
  }
  if(!single)for(const el of [base,ref,ev])el.remove();
  function render(chart){
    const active=chart.getActiveElements(),visible=chart.getSortedVisibleDatasetMetas();
    const selection=active.find(a=>visible.some(s=>s.index===a.datasetIndex)&&!a.element.skip);
    if(!single&&!selection){ch.hidden=true;root.classList.remove('scrub');return;}
    const series=selection?visible.find(s=>s.index===selection.datasetIndex):visible[0];
    const dataset=series&&data.datasets[series.index];
    const values=series?.data.map((p,i)=>{
      if(!single&&selection.index!==i)return null;
      const v=dataset.data[i];
      if(v==null||p.skip||!Number.isFinite(p.x)||!Number.isFinite(p.y))return null;
      return {x:p.x,y:p.y,index:i,color:dataset.borderColor,
        text:[data.labels?.[i]??v.x, v.detail??v.y??v].filter(s=>s!=null).join(' · ')};
    })||[];
    points=values.filter(Boolean);
    ch.hidden=!points.length;
    if(ch.hidden){
      cancelAnimationFrame(back);back=0;wasActive=false;key='';
      root.classList.remove('scrub');return;
    }
    const layout=[chart.width,chart.height,chart.chartArea.top,chart.chartArea.bottom,series.index].join('/');
    if(single||layout!==key){paint(chart,values);key=layout;}
    const at=points.findIndex(p=>p.index===selection?.index),scrub=at>=0;
    root.classList.toggle('scrub',scrub);
    if(scrub){
      cancelAnimationFrame(back);back=0;
      last=at;place(at,true);
    } else if(wasActive&&last<points.length)goBack();
    else if(!back)place(points.length-1,false);
    wasActive=scrub;
  }
  signal.addEventListener('abort',()=>{cancelAnimationFrame(back);ch.remove();root.classList.remove('u096','scrub');},{once:true});
  return {single,plugin:{id:'lucian096',afterDraw:render}};
}
