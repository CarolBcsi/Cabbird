// Celestia CV rank trace, using Chart.js line, area and active points.
// Cursor/keyboard behaviour follows Lucian #096. The chart has a complete
// textual alternative and only requests the existing local engine when used.
import {node} from './private-tools.mjs';
import {adjusted,scoreText,pct,t} from './catalog.mjs';

export function privateCurve(item) {
  const {n,rank,tied,code,cohort,distribution}=item;
  if(!Array.isArray(distribution)||distribution.length!==21||n<3||tied===n)return;
  const bySlot=new Map();
  distribution.forEach((score,i)=>bySlot.set(Math.max(1,Math.ceil(n*i/20)),score));
  // The value at the player's own position is known exactly. Quantile slots
  // are positions in sorted samples, not separate ranks for tied players.
  bySlot.set(rank,item.summary.value);
  if(tied>1)bySlot.set(rank+tied-1,item.summary.value);
  return {n,code,cohort,mine:rank,tied,points:[...bySlot].sort((a,b)=>a[0]-b[0]).map(([i,y])=>[i,1,y])};
}
export function plot(host,data,lang,library,signal){
  if(!data||signal.aborted)return;
  const {n,points,code,cohort,mine,tied}=data,tr=s=>t(lang,s);
  if(!Number.isInteger(n)||n<3||!points?.length)return;
  const wrap=node('div','hall-curve');
  const figure=node('div','hall-trace');
  const canvas=node('canvas',''),copy=node('div','hall-caption');
  const name=node('small',''),value=node('strong',''),detail=node('span',''),metric=node('small','');
  const price=y=>scoreText(lang,code,y,cohort);
  const accessible=tr('同组成绩分布，左右键逐点查看|同組成績分布，左右鍵逐點查看|同じ条件の記録分布、左右キーで移動');
  canvas.tabIndex=0;canvas.setAttribute('role','slider');
  canvas.setAttribute('aria-label',accessible);
  canvas.setAttribute('aria-valuemin',1);canvas.setAttribute('aria-valuemax',points.length);
  const x=slot=>n<10?slot:100*slot/n;
  const own=mine?points.findIndex(([pos])=>pos===mine):0;
  let selected=own,chart;
  function focus(idx){
    if(idx<0||idx>=points.length||signal.aborted)return;
    selected=idx;
    const [slot,count,score]=points[idx],isMine=mine&&idx===own;
    const equal=isMine?tied:count;
    name.textContent=tr(isMine?'我的名次|我的名次|自分の順位':mine?'样本位置|樣本位置|標本内の位置':'同组名次|同組名次|同条件の順位');
    value.textContent=(equal>1?tr('并列 |並列 |同率 '):'')+'#'+slot+' / '+n;
    detail.textContent=(adjusted.has(code)?tr('下限 |下限 |下限 '):'')+price(score);
    metric.textContent=equal>1?equal+tr(' 人同分| 人同分| 人同点'):
      tr('前 |前 |上位 ')+pct(lang,slot/n);
    canvas.setAttribute('aria-valuenow',idx+1);
    canvas.setAttribute('aria-valuetext',[name,value,detail,metric].map(v=>v.textContent).join(' · '));
    if(chart){chart.setActiveElements([{datasetIndex:0,index:idx}]);chart.update('none');}
  }
  copy.append(name,value,detail,metric);figure.append(canvas);wrap.append(figure,copy);host.append(wrap);
  focus(own);
  const series=points.map(([slot,,y])=>({x:x(slot),y}));
  const init=async()=>{
    await library('charts.js');
    if(signal.aborted||!wrap.isConnected)return;
    const gold='#f1cf95',ink='#bdc6d9',grid='#a3b2d720';
    chart=new window.Chart(canvas,{type:'line',data:{datasets:[{
      data:series,clip:8,borderColor:gold,borderWidth:2,backgroundColor:'#b7883c23',fill:'origin',
      pointRadius:points.length>24?2:3,pointHoverRadius:6,pointHoverBorderWidth:2,
      pointBorderWidth:1.3,pointBorderColor:gold,pointBackgroundColor:'#735738',
      pointHoverBorderColor:'#fff5e1',pointHoverBackgroundColor:'#ec665d',
      cubicInterpolationMode:'monotone',segment:{borderColor:ctx=>ctx.p0DataIndex>=selected?'#dfc69dde':gold}
    }]},options:{maintainAspectRatio:false,layout:{padding:{top:6,right:10}},parsing:false,normalized:true,
      events:[],animation:matchMedia('(prefers-reduced-motion: reduce)').matches?false:{duration:420},
      scales:{x:{type:'linear',min:n<10?1:0,max:n<10?n:100,offset:n<10,grid:{color:grid},
        ticks:{color:ink,precision:0,maxTicksLimit:5,maxRotation:0,callback:v=>n<10?'#'+v:Math.round(v)+'%'}},
        y:{grace:'10%',grid:{color:grid},ticks:{maxTicksLimit:4,color:ink,callback:y=>price(y)}}},
      plugins:{legend:{display:false},tooltip:{enabled:false}}
    }});
    focus(own);
    function scrub(e){
      const rect=canvas.getBoundingClientRect();
      const wanted=chart.scales.x.getValueForPixel((e.clientX-rect.left)*chart.width/rect.width);
      let best=0;
      for(let i=1;i<series.length;i++)
        if(Math.abs(series[i].x-wanted)<Math.abs(series[best].x-wanted))best=i;
      if(best!==selected)focus(best);
    }
    for(const event of ['pointermove','pointerdown'])canvas.addEventListener(event,scrub,{signal,passive:true});
    canvas.addEventListener('pointerleave',e=>{if(e.pointerType==='mouse')focus(own);},{signal});
    canvas.addEventListener('keydown',e=>{
      const next={ArrowLeft:selected-1,ArrowRight:selected+1,Home:0,End:points.length-1,Escape:own}[e.key];
      if(next===undefined)return;
      e.preventDefault();focus(next);
    },{signal});
    signal.addEventListener('abort',()=>chart.destroy(),{once:true});
  };
  init().catch(()=>{chart?.destroy();wrap.remove();});
}
