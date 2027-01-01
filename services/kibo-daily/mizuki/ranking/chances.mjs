// The complete per-pull curve is a community model checked against multiple
// publisher-era guides. Its reported output is an estimate, not an API rate.
import {check,integer} from './receipts.mjs';
import {outcome,total} from './measure.mjs';

export const curveVersion='limited-2026.11-1';
export function limitedRates(kind) {
  check(kind===1||kind===2);
  const base=kind===1?8:12,step=kind===1?70:60;
  return Array.from({length:step+20},(_,i)=>{
    const extra=Math.max(0,i+1-step);
    if(extra===20)return 1;
    return (base+20*Math.min(extra,10)+80*Math.max(0,extra-10))/1000;
  });
}

// Expected long-run rate must also reproduce the independently documented
// all-in rate to its published precision.
export function longRun(rates){
  let wait=0,miss=1;
  for(const p of rates){wait+=miss;miss*=1-p;}
  return 1/wait;
}

export function checkedRule(event,calendar) {
  if(!event||event.conflict||![1,2].includes(event.kind)||!['jp','cn'].includes(event.region))return {};
  const data=calendar.curve;
  if(!data||data.version!==curveVersion||!data.approved?.includes(event.version))return {};
  const rates=limitedRates(event.kind);
  return {guaranteed:true,rates,model:curveVersion};
}

function law(rates,carry){
  let left=1;
  const density=[];
  for(const p of rates.slice(carry)){
    density.push(left*p);
    left*=1-p;
  }
  return density;
}

// Cumulative distribution of the k-th completed wait. The first wait
// starts with the observed carry. Each subsequent wait starts at zero.
// The unfinished last cycle remains in n. No simulated or invented draws.
export function achieved(rates,carry,n,gold) {
  check(Array.isArray(rates)&&rates.length>0&&rates.length<=256&&rates.at(-1)===1&&
    rates.every(p=>Number.isFinite(p)&&p>=0&&p<=1));
  check(integer(carry,0,rates.length-1)&&integer(n,1,100000)&&integer(gold,0,n));
  const cap=rates.length;
  const cdf=k=>{
    if(k===0||k*cap<=n+carry)return 1;
    if(k>n)return 0;
    // Keep adversarial combinations out of the event loop. A very long
    // high-cost history can still use the exact ordinary comparison boards.
    if(n*k*cap>35000000)return null;
    const fresh=law(rates,0);
    let previous=new Float64Array(n+1);
    previous[0]=1;
    for(let hit=1;hit<=k;hit++){
      const wait=hit===1?law(rates,carry):fresh;
      const next=new Float64Array(n+1);
      const stop=Math.min(n-(k-hit)-1,hit===1?0:(hit-1)*cap-carry);
      for(let i=hit-1;i<=stop;i++){
        if(previous[i]===0)continue;
        const length=Math.min(wait.length,n-(k-hit)-i);
        for(let d=0;d<length;d++)next[i+d+1]+=previous[i]*wait[d];
      }
      previous=next;
    }
    return Math.min(1,total(previous));
  };
  const atLeast=cdf(gold),more=cdf(gold+1);
  if(atLeast===null||more===null)return null;
  return {atLeast,more,percentile:Math.max(0,Math.min(1,1-(atLeast+more)/2))};
}

export function campaign(scored,all,start,lastClosed) {
  if(all.length<2)return;
  all.sort((a,b)=>a.type-b.type||a.pool-b.pool);
  const from=new Date(start).toISOString().slice(0,10);
  const through=new Date(Math.min(start+89*86400000,Date.parse(lastClosed))).toISOString().slice(0,10);
  const weights=all.map(a=>a.n*a.n/(a.n+a.cap));
  const weighted=total(all.map((x,i)=>x.percentile*weights[i]))/total(weights);
  scored.push(outcome('A14',[from,through],100*weighted,{
    from,through,pools:all.length,n:total(all.map(a=>a.n)),model:curveVersion,weighted,
    components:all.map((x,i)=>({pool:x.pool,type:x.type,n:x.n,carry:x.carry,percentile:x.percentile,weight:weights[i]/total(weights)}))
  }));
}
