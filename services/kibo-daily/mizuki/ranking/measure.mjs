import {check,integer} from './receipts.mjs';

export const revision='2027.01.01-2';
export function proportion(hits,trials) {
  check(integer(trials,1,1e9)&&integer(hits,0,trials));
  const z=1.959963984540054,p=hits/trials,s=1+z*z/trials;
  const center=(p+z*z/(2*trials))/s;
  const d=z*Math.sqrt((p*(1-p)+z*z/(4*trials))/trials)/s;
  return {hits,trials,rate:p,low:hits===0?0:Math.max(0,center-d),high:hits===trials?1:Math.min(1,center+d)};
}
export const total=values=>values.reduce((n,x)=>n+x,0);
export const grouped=(items,fn)=>{
  const map=new Map();
  for(const item of items){
    const key=fn(item);
    if(!map.has(key))map.set(key,[]);
    map.get(key).push(item);
  }
  return map;
};

// Scores are fixed-precision ordering keys. Keep display values and
// denominators separately. Smaller is better only on explicit cost boards.
export function outcome(code,scope,value,detail={},order='high') {
  check(/^[A-E]\d\d$/.test(code)&&Number.isFinite(value)&&value>=0&&value<1e12);
  const cohort=scope.map(String).join('/');
  check(cohort.length>0&&cohort.length<180&&/^[0-9a-z.-]+(?:\/[0-9a-z.-]+)*$/.test(cohort));
  return {code,cohort,rule:revision,score:(order==='low'?-value:value).toFixed(9),
    summary:{...detail,order,value}};
}
export const bestEach=rows=>[...grouped(rows,r=>r.code+'/'+r.cohort).values()].map(set=>
  set.reduce((best,r)=>Number(r.score)>Number(best.score)?r:best));
export function rateResult(code,scope,hits,trials,detail={}) {
  const stat=proportion(hits,trials);
  return outcome(code,scope,stat.low,{...detail,...stat,method:'wilson'});
}

export function placement(values,index) {
  const score=values[index];check(Number.isFinite(score)&&values.every(Number.isFinite));
  const ahead=values.filter(s=>s>score).length;
  const tied=values.filter(s=>s===score).length;
  return {rank:ahead+1,ahead,tied,n:values.length};
}

// Only use a publisher-confirmed per-draw curve. The unconditional average
// cannot substitute for it. Reaching the guaranteed draw counts as a hit.
export function earlyChance(rates,carry,steps) {
  check(Array.isArray(rates)&&rates.length&&rates.at(-1)===1&&rates.every(p=>p>=0&&p<=1&&Number.isFinite(p)));
  check(integer(carry,0,rates.length-1)&&integer(steps,1,rates.length-carry));
  return 1-rates.slice(carry,carry+steps).reduce((p,v)=>p*(1-v),1);
}

export function nextDay(day) {
  return new Date(Date.parse(day)+86400000).toISOString().slice(0,10);
}
