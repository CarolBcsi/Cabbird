import {check,integer} from './receipts.mjs';
import {outcome,rateResult,grouped,total} from './measure.mjs';

// Compare the additional batch evidence to the same civil portion of the
// settled V2 receipt. A mixed batch gives bounds, never item ordering.
export function attachOpenings(facts,day,markers=[]) {
  check(Array.isArray(markers)&&markers.length<=6);
  const seen=new Set();
  for(const row of markers) {
    check(Array.isArray(row)&&row.length===7);
    const [pool,early,batches,lo,hi,gap,tail]=row;
    check(integer(pool,1810001,1810003)&&integer(early,0,1));
    const part=facts.rewards.find(e=>e.pool===pool&&Number(e.day!==day)===early);
    check(part&&!seen.has(part)&&part.rewards.every(r=>r[2]!==0));
    seen.add(part);
    const n=part.n,high=total(part.rewards.filter(a=>a[2]===4).map(a=>a[5]));
    check(Array.isArray(batches)&&batches.length<=448);
    let count=0,hits=0,mixed=false;
    const sizes=new Set();
    for(const band of batches) {
      check(Array.isArray(band)&&band.length===4);
      const [size,calls,got,best]=band;
      check(integer(size,1,n)&&integer(calls,1,Math.floor(n/size))&&!sizes.has(size));
      sizes.add(size);
      check(integer(got,0,high)&&integer(best,0,size)&&best<=got&&got<=best*calls);
      if(best>0&&best<size||got%size)mixed=true;
      count+=size*calls;hits+=got;
    }
    check(count===n&&hits===high&&integer(lo,0,n)&&integer(hi,lo,n-high+1)&&(lo>0)===(high>0));
    check(high||hi===0);
    check(gap===-1&&tail===-1||
      !mixed&&lo===hi&&integer(gap,0,n-high)&&integer(tail,0,n-high)&&
      (high?gap>=lo-1&&gap+tail<=n-high&&gap*high+tail>=n-high:gap===0&&tail===n));
    part.batches={batches,lo,hi,gap,tail};
  }
}

// Flat rewards prove item frequencies. A box count is independent evidence
// and an unpaired batch never implies how many individual boxes hit.
export function memoryYield(parts) {
  const items=parts.flatMap(s=>s.rewards);
  const products=total(items.map(r=>r[5]));
  const high=total(items.filter(r=>r[2]===4).map(r=>r[5]));
  const read=total(items.filter(r=>r[2]>0).map(r=>r[5]));
  const paired=parts.every(s=>s.n===total(s.rewards.map(r=>r[5]))&&s.paired!==false);
  const boxes=parts.every(s=>s.batches||s.boxes!==undefined)?total(parts.map(s=>s.boxes??s.n)):null;
  const verified=paired&&boxes===products&&parts.every(s=>s.batches?.batches?.length&&
    s.batches.batches.every(([size])=>size===1));
  return {products,rareCount:high,read,paired:paired&&(boxes===null||boxes===products),
    ...(boxes!==null?{boxes}:{}),
    ...(read===products&&products?{productRate:high/products,...(verified?{hitBoxes:high,boxRate:high/boxes}:{})}:{})};
}

// A target was chosen before the day began. Fragments are in civil order,
// but entries inside one fragment are counts, never a sequence of pulls.
// Carry the open run across fragments only within this day and box type.
function targetHistory(parts,id){
  let first=null,longest=null,tail=[0,0],before=0;
  for(const {n,rewards,batches:b} of parts){
    const hits=total(rewards.filter(r=>r[1]===id).map(r=>r[5]));
    if(!hits){
      tail=tail.map(v=>v+n);
      before+=n;
      continue;
    }
    const misses=n-hits;
    let lo=1,hi=misses+1,end=[0,misses],gap=[0,misses];
    if(b&&b.lo>0&&rewards.every(r=>r[2]>0)){
      // Reuse the high-rarity positions only for an identical set of
      // outcomes. A different rare item must not count as the target.
      if(rewards.every(r=>(r[1]===id)===(r[2]===4))){
        lo=b.lo;hi=b.hi;
        if(b.gap>=0&&b.tail>=0){
          end=[b.tail,b.tail];gap=[b.gap,b.gap];
        }else{
          end=hits===1?[n-hi,n-lo]:[0,misses-lo+1];
          gap=[lo-1,misses-end[0]];
        }
      }else if(rewards.every(r=>r[1]!==id||r[2]===4)){
        lo=b.lo;
        end=[b.tail>0?b.tail:0,misses-lo+1];
        hi-=end[0];gap=[lo-1,misses-end[0]];
      }
    }
    if(!first)first=[before+lo,before+hi];
    longest=[lo,hi].map((v,i)=>Math.max(longest?.[i]??0,tail[i]+v-1,gap[i]));
    tail=end;before+=n;
  }
  return {first,longest,tail};
}

// Start at the first observed box of the local calendar day. The first
// four hours may come from the preceding game day. Sum fragments once.
export function memoryScores(entries,scored,overview,lastClosed,rules={}) {
  for(const same of grouped(entries.filter(e=>e.day<=lastClosed),e=>e.pool+'/'+e.day).values()){
    const {pool,day}=same[0],items=same.flatMap(s=>s.rewards),n=total(same.map(s=>s.n));
    const detail=memoryYield(same),{rareCount:high,read,products}=detail;
    const count=new Set(items.map(r=>r[1])).size;
    const details={day,pool,n,high,count,...detail,duplicates:products-count};
    const scope=[day,pool];
    // Keep the outcome ledger out of scored rows. An opened reward
    // does not prove crafting, cost, inventory or the equipped instance.
    const rewards=[...grouped(items,r=>r[1])].map(([id,rows])=>({id,n:total(rows.map(r=>r[5])),
      book:rules.souls?.[id]?'anima':rules.gear?.[id]?'gear':undefined}));
    const personal={rewards};
    overview.push(personal);
    // Keep the existing incremental updates shared by the observations only.
    Object.assign(personal,details);
    if(!detail.paired||!products)continue;
    if(read===n)scored.push(rateResult('D01',scope,high,n,details));
    scored.push(outcome('D06',[...scope,n],count,details));
    // Fitness means matching a published recommendation, never a
    // higher personal drop chance. Count each result only once even
    // when different heroes or two different guides recommend it.
    if(rules.heroes&&items.every(r=>Object.hasOwn(rules.souls||{},r[1])||Object.hasOwn(rules.gear||{},r[1]))){
      const fit=[];
      for(const [id,rows] of grouped(items,r=>r[1])){
        const uses=[];
        for(const [hero,info] of Object.entries(rules.heroes)){
          const role=info.primary.includes(id)?1:info.alternate.includes(id)?2:
            Object.values(info.equipment).some(set=>set.includes(id))?3:0;
          if(role)uses.push([Number(hero),role]);
        }
        if(uses.length)fit.push({id,n:total(rows.map(r=>r[5])),uses});
      }
      const useful=total(fit.map(r=>r.n));
      personal.fits=fit;
      scored.push(outcome('D07',[...scope,n],useful,{day,pool,n,useful,
        types:fit.length,reference:rules.versions?.memory||rules.revision,examples:fit.slice(0,4).map(x=>[x.id,x.uses[0][0]])}));
    }
    const target=rules.target?.('D',day,pool);
    if(target){
      const hits=total(items.filter(r=>r[1]===target).map(r=>r[5]));
      personal.target={id:target,hits,...targetHistory(same,target)};
      scored.push(rateResult('D02',[...scope,target],hits,n,{...details,target}));
    }
    if(!same.every(s=>s.batches)||read!==n)continue;
    for(const [size,rows] of grouped(same.flatMap(s=>s.batches.batches),b=>b[0])) {
      const best=Math.max(...rows.map(b=>b[3])),calls=total(rows.map(b=>b[1]));
      const hits=total(rows.map(b=>b[2]));
      scored.push(outcome('D04',[...scope,size,calls],best,{...details,size,calls,hits,best}));
    }
    let before=0,tail=0,longest=0,exact=true;
    for(const part of same) {
      const {lo,hi,gap,tail:end}=part.batches;
      if(lo&&!details.first){
        personal.first=details.first=[before+lo,before+hi];
        if(lo===hi)scored.push(outcome('D03',scope,before+lo,{...details},'low'));
      }
      if(lo)longest=Math.max(longest,tail+lo-1,gap);
      tail=lo?end:tail+part.n;
      if(gap<0)exact=false;
      before+=part.n;
    }
    if(exact){
      personal.tail=details.tail=tail;
      if(high)scored.push(outcome('D05',[...scope,n],longest,{...details}));
    }
  }
}
