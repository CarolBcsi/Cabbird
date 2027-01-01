import {histogram as gradeBins,addGrades,measureGrades} from './ordinal.mjs';
import {hash} from './receipts.mjs';
import {bestEach,grouped,outcome,total} from './measure.mjs';
import {suitability} from './affinity.mjs';

const average=values=>total(values)/values.length;
const quantity=rows=>total(rows.map(r=>r.n));
const pct=v=>Math.max(0,Math.min(100,v*100));
const histogram=(rows,key)=>new Map([...grouped(rows,key)].map(([id,set])=>[id,quantity(set)]));
const signature=parts=>hash(parts.join(',')).toString('hex').slice(0,16);

// Midrank puts ties at their common midpoint; a single observation is
// descriptive only. Scores always retain the actual comparison sample size.
// This describes the participant's own daily spread. Scores and their
// cohorts remain unchanged. A single best acquisition isn't counted twice.
export function spread(rows){
  const points=rows.map(row=>row.percentile).sort((a,b)=>a-b);
  const i=Math.floor(points.length/2);
  const middle=points.length%2?points[i]:(points[i-1]+points[i])/2;
  return {middle,peak:points.at(-1),base:points[0]};
}

export function midranks(samples,key) {
  const ordered=[...samples].sort((a,b)=>key(a)-key(b)),result=new Map();
  let i=0;
  while(i<ordered.length) {
    const start=i,x=key(ordered[i]);
    while(i<ordered.length&&key(ordered[i])===x)i++;
    const value=(start+i)/(2*ordered.length);
    for(let j=start;j<i;j++)result.set(ordered[j],value);
  }
  return result;
}

// One reference per completed server-day, rule, sample size and set of
// eligible strata. Rebuild all its results atomically on corrections.
export function freezeMix(samples){
  const counts=new Map();
  for(const set of samples)for(const g of set)counts.set(g.key,(counts.get(g.key)||0)+g.n);
  const denominator=total([...counts.values()]);
  return Object.freeze([...counts].sort(([a],[b])=>a.localeCompare(b)).map(([key,n])=>
    Object.freeze({key,referenceN:n,weight:n/denominator})));
}

export function standardize(groups,reference) {
  const byKey=new Map(groups.map(g=>[g.key,g]));
  if(!reference.length||groups.length!==byKey.size||reference.length!==groups.length)return null;
  const parts=[];
  for(const ref of reference){
    const g=byKey.get(ref.key);
    if(!g||!Number.isSafeInteger(g.n)||g.n<=0||!Number.isFinite(g.percentile)||
       g.percentile<0||g.percentile>1||!Number.isFinite(ref.weight)||ref.weight<=0)return null;
    parts.push({...g,...ref});
  }
  if(Math.abs(total(parts.map(g=>g.weight))-1)>1e-9)return null;
  return {raw:total(parts.map(g=>g.n*g.percentile))/total(parts.map(g=>g.n)),
    adjusted:total(parts.map(g=>g.weight*g.percentile)),parts};
}

export const peerCodes=['B09','B16','B17','B18','C01','C10','C11','C12','D10'];

// Work on one server-day and one immutable rulebook per transaction. No
// global player identity, exact time or other day's history enters a cohort.
export function peerBoards(day,people,rules={}) {
  const result=new Map(people.map(p=>[p.key,[]]));
  const add=(p,row)=>result.get(p.key).push(row);
  const wild=[],eggs=[],works=[],chests=[],mixtures=[];
  const preferences=new Map();
  let ballots=0;
  for(const p of people) {
    if(p.favorite){
      preferences.set(p.favorite,(preferences.get(p.favorite)||0)+1);
      ballots++;
    }
    for(const pet of p.pets||[]) {
      if(pet.from===5)wild.push({p,...pet});
      else if(pet.from===6&&pet.egg&&pet.affix>=0)eggs.push({p,...pet});
    }
    for(const [pool,parts] of grouped(p.memory||[],x=>x.pool)){
      const n=quantity(parts),items=parts.flatMap(r=>r.rewards);
      if(n&&parts.every(r=>r.paired!==false&&(r.boxes===undefined||r.boxes===r.n)&&
            r.n===total(r.rewards.map(x=>x[5])))&&items.every(x=>x[2]>0)){
        const high=total(items.filter(x=>x[2]===4).map(x=>x[5]));
        chests.push({p,pool,n,high});
      }
    }
  }
  const make=(pet,rare)=>{
    const profile=rules.pets?.[pet.species];
    for(const x of pet.joint) {
      const fit=suitability(x,profile,rules);
      if(!fit)continue;
      works.push({pet,p:pet.p,x,fit,rare});
    }
  };
  for(const [species,same] of grouped(wild,p=>p.species)){
    const n=quantity(same),hist=histogram(same,r=>r.form);
    for(const pet of same){
      const amount=hist.get(pet.form),rare=1-amount/n;
      if(hist.size>1)add(pet.p,outcome('B09',[day,species],pct(rare),{day,species,n,amount,form:pet.form}));
      make(pet,rare);
    }
  }
  if(ballots)for(const [p,same] of grouped(wild,x=>x.p)){
    const n=quantity(same);
    const votes=total(same.map(x=>(preferences.get(x.species)||0)*x.n));
    if(votes)add(p,outcome('B18',[day,n],pct(votes/(n*ballots)),{day,n,votes,ballots}));
  }
  for(const same of grouped(eggs,r=>r.egg+'/'+r.affix).values()){
    const {egg,affix}=same[0],bySpecies=histogram(same,r=>r.species),n=quantity(same);
    const table=rules.eggs?.[egg],weights=table?.weights||{},sum=total(Object.values(weights));
    const canUse=sum>0&&[...bySpecies.keys()].every(k=>weights[k])&&Object.keys(weights).length>1;
    const hist=histogram(same,r=>r.species+'/'+r.form);
    for(const pet of same){
      const {species,p}=pet,amount=bySpecies.get(species);
      if(canUse||bySpecies.size>1){
        const share=canUse?weights[species]/sum:amount/n;
        add(p,outcome('C01',[day,egg,affix],pct(1-share),{
          day,egg,affix,n,amount,species,share,method:canUse?'published-weights':'observed',
          ...(canUse?{weight:weights[species],totalWeight:sum,reference:rules.versions?.pet||rules.revision}:{})
        }));
      }
      // The linked joint result is measured directly. A base species weight
      // does not specify the conditional chance of any particular form.
      make(pet,1-hist.get(species+'/'+pet.form)/n);
    }
  }
  for(const same of grouped(works,r=>[r.pet.species,r.pet.from,r.pet.egg,r.pet.affix,r.fit.slots].join('/')).values()){
    const bins=gradeBins(),fit=midranks(same,r=>r.fit.value);
    for(const row of same)addGrades(bins,row.x.axes);
    for(const row of same){
      const {pet,p,x,rare}=row;
      const {species,form,egg,affix}=pet;
      const components=[measureGrades(bins,x.axes).value/100,fit.get(row),rare];
      const value=pct(average(components));
      const detail={day,species,form,axes:x.axes,factor:x.factor,full:x.axes.filter(i=>i===9).length,
        matched:row.fit.matched,penalty:row.fit.penalty,slots:row.fit.slots,
        components,individuals:same.length,reference:rules.versions?.pet||rules.revision};
      if(pet.from===5)add(p,outcome('B16',[day,species,row.fit.slots],value,detail));
      else add(p,outcome('C10',[day,egg,affix],value,{...detail,egg,affix}));
      row.value=value;
    }
  }
  for(const same of grouped(works,r=>r.pet.from===5?'wild/'+r.pet.species:'egg/'+r.pet.egg+'/'+r.pet.affix).values()){
    const ranks=midranks(same,r=>r.value);
    for(const row of same)row.percentile=ranks.get(row);
  }
  for(const [p,list] of grouped(works,r=>r.p)){
    for(const from of [5,6]){
      const rows=list.filter(x=>x.pet.from===from);
      const n=quantity((p.pets||[]).filter(p=>p.from===from));
      // A good reading alone cannot represent the whole day.
      if(!n||n!==rows.length)continue;
      const best=rows.reduce((a,b)=>a.percentile>=b.percentile?a:b);
      if(from===5) {
        add(p,outcome('B17',[day,n],pct(average(rows.map(r=>r.percentile))),
          {day,n,species:best.pet.species,form:best.pet.form,axes:best.x.axes,spread:spread(rows)}));
      }else{
        const types=grouped(rows,r=>r.pet.egg+'/'+r.pet.affix);
        const groups=[...types].map(([k,set])=>({key:k,n:set.length,percentile:average(set.map(r=>r.percentile))}))
          .sort((a,b)=>a.key.localeCompare(b.key));
        const top=rows.filter(r=>r.percentile>=.75).length;
        const mix=signature(groups.map(g=>g.key+'/'+g.n));
        add(p,outcome('C11',[day,n,mix],top,{day,n,top,share:top/n,kinds:groups.length,spread:spread(rows)}));
        // Never compare an egg with a different origin or affix, or let
        // each account silently define its own reference mixture.
        if(types.size>1)mixtures.push({p,n,groups});
      }
    }
  }
  for(const same of grouped(mixtures,row=>row.n+':'+JSON.stringify(row.groups.map(g=>g.key))).values()){
    const reference=freezeMix(same.map(row=>row.groups));
    const mix=signature(reference.map(g=>g.key));
    for(const {p,n,groups} of same){
      const balance=standardize(groups,reference);
      if(!balance)continue;
      add(p,outcome('C12',[day,n,mix],pct(balance.adjusted),{
        day,n,raw:pct(balance.raw),kinds:groups.length,groups:balance.parts,
        samples:same.length,reference:rules.versions?.pet||rules.revision
      }));
    }
  }
  for(const group of grouped(chests,r=>r.pool+'/'+r.n).values()){
    const mid=midranks(group,r=>r.high);
    for(const row of group){
      const {p,pool,n,high}=row;
      add(p,outcome('D10',[day,pool,n],pct(mid.get(row)),{day,pool,n,high,samples:group.length}));
    }
  }
  return new Map([...result].map(([key,rows])=>[key,bestEach(rows)]));
}
