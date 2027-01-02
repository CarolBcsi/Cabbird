import {validateSix} from './panel-values.mjs';
import {candidateSets} from './ordinal.mjs';
import {check,integer} from './receipts.mjs';
import {suitability,coreStats,matchingTraits,firstHatch,permittedForms} from './affinity.mjs';
import {outcome,rateResult,grouped,total} from './measure.mjs';

const key=v=>v.slice(0,5).join('/');
const extras=values=>new Map((values||[]).map(v=>[key(v),v[6]]));
const keyOf=r=>[r[0],r[1],r[2],r[7]?.[0]||0,r[7]?.[1]??-1];
const quantity=rows=>total(rows.map(r=>r[3]));
const classes=['','B03','B05','B06','B04','B07'];
const countMap=(arr=[])=>new Map(arr.map(row=>[row.slice(0,-1).join('/'),row.at(-1)]));

function acquire(row,individuals,talents,jobs){
  const identity=keyOf(row);
  const bins=countMap(row[6]),rainbow=countMap(row[5]?.[2]);
  const talent=countMap(talents),labor=countMap(jobs);
  const consume=(map,k)=>{check(map.get(k)>0);map.set(k,map.get(k)-1);};
  const records=[];
  const measured=total([...bins].filter(([bin])=>+bin>=6&&+bin<15).map(([,count])=>count));
  if(!individuals.length&&row[3]===1){
    // With exactly one individual, the six marginals are a true joint
    // record. Larger rows must supply the original joint readings.
    const levels=Array(6).fill(0);
    for(const [k,n] of bins)if(+k>=6&&n===1)levels[Math.floor((+k-6)/9)]=(+k-6)%9+1;
    if(levels.every(n=>n>0)) individuals=[[...identity,levels,row[5]?.[0]===1?(row[5][2][0]?.[0]||0):-1,
      (talents||[]).map(v=>v[0]),(jobs||[]).map(v=>v.slice(0,2))]];
  }
  // Missing joint observations may leave the row out, but may not
  // cherry-pick its strongest individual or duplicate an axis.
  check(!individuals.length||individuals.length===measured);
  let plain=(row[5]?.[0]||0)-(row[5]?.[1]||0);
  for(const item of individuals){
    check(Array.isArray(item)&&[9,10,11,12].includes(item.length)&&key(item)===identity.join('/'));
    const [axes,factor,traits,work,genes=[],values,initialLevel]=item.slice(5);
    if(initialLevel!==undefined)check(integer(initialLevel,1,999));
    if(values!==undefined&&!(initialLevel&&Array.isArray(values)&&!values.length))validateSix(values);
    check(Array.isArray(genes)&&genes.length<=8&&genes.every(n=>integer(n))&&new Set(genes).size===genes.length);
    check(!genes.length||factor<=0||genes.includes(factor));
    check(Array.isArray(axes)&&axes.length===6&&axes.every(x=>integer(x,1,9))&&integer(factor,-1));
    axes.forEach((v,i)=>consume(bins,String(6+i*9+v-1)));
    if(factor>0)consume(rainbow,String(factor));
    else if(factor===0)check(plain-->0);
    check(Array.isArray(traits)&&traits.length<=16&&new Set(traits).size===traits.length);
    for(const trait of traits){check(integer(trait));consume(talent,String(trait));}
    check(Array.isArray(work)&&work.length<=9&&work.every(w=>Array.isArray(w)&&w.length===2&&w.every(n=>integer(n))));
    check(new Set(work.map(w=>w[0])).size===work.length);
    for(const pair of work)consume(labor,pair.join('/'));
    records.push({axes,factor,traits,work,genes,...(values?.length?{values}:{}),...(initialLevel?{initialLevel}:{})});
  }
  if(records.length===row[3]){
    check(plain===0&&[talent,labor,rainbow].every(bins=>[...bins.values()].every(n=>n===0)));
  }
  return records;
}

export function collectPets(data,individuals=[],runs=[]) {
  check(Array.isArray(individuals)&&individuals.length<=2048&&individuals.every(item=>Array.isArray(item)&&
    [9,10,11,12].includes(item.length)&&item.slice(0,5).every(Number.isSafeInteger)));
  const sets=grouped(individuals,key),traits=extras(data.talents),labor=extras(data.labor);
  const pets=[];
  const wild=data.rows.filter(v=>v[1]===5),hatched=data.rows.filter(v=>v[1]===6);
  const order=new Map();
  for(const [pair,rows] of grouped((data.hours||[]).filter(r=>r[1]===6&&r[3]&&r[4]>=0),r=>r[3]+'/'+r[4]))
    order.set(pair,firstHatch(rows,hatched));
  for(const row of [...wild,...hatched]){
    const k=keyOf(row).join('/');
    const joint=acquire(row,sets.get(k)||[],traits.get(k),labor.get(k));
    sets.delete(k);
    pets.push({species:row[0],from:row[1],form:row[2],n:row[3],egg:row[7]?.[0]||0,
      affix:row[7]?.[1]??-1,joint,work:labor.get(k)||[],rainbow:row[5]||[],
      first:row[7]?order.get(row[7].join('/'))?.get(row[0]):undefined});
  }
  check(!sets.size);
  const survey=(data.hours||[]).filter(v=>v[5]&&[8,9].includes(v[1]));
  const scans=[];
  check(Array.isArray(runs)&&runs.length<=3);
  const seen=new Set();
  for(const r of runs) {
    check(Array.isArray(r)&&r.length===7&&r.every(Number.isSafeInteger));
    const [world,complete,minutes,deaths,before,renewed,stars]=r;
    check([100,101,200].includes(world)&&!seen.has(world)&&integer(complete,0,1)&&integer(minutes,0,1440)&&
      integer(deaths,0,100000)&&integer(renewed,0,100000)&&integer(before,-1,deaths)&&integer(stars,0,100000));
    seen.add(world);
    const records=survey.filter(v=>v[5]===world);
    const count=(s,k)=>total(records.filter(v=>v[1]===s&&(!k||k===v[2])).map(v=>v[8]));
    const observed=total((data.watch||[]).filter(v=>v[0]===world).map(v=>v[2]));
    check(renewed===count(9)&&stars===count(8,4)&&(before===-1||renewed>0));
    check(minutes>0&&minutes===Math.floor(observed/60));
    scans.push({world,minutes,deaths,before,renewed,stars,initial:count(8),complete:!!complete});
  }
  const defeated=quantity(data.rows.filter(r=>r[1]===7));
  check(total(scans.map(s=>s.deaths))<=defeated);
  // These are raw upload rows, not public aggregate categories. 3 is
  // legacy/unclassified here, 8 and 9 are separate observations. Count
  // confirmed special captures missing from the scan at species/form/day
  // level, never as an additional map visit or a known respawn.
  const sightings={},recovered={};
  for(const rows of grouped(data.rows.filter(r=>r[0]&&r[2]&&[3,5,8,9].includes(r[1])),
      r=>r[0]+'/'+r[2]).values()){
    const id=rows[0][0],seen=quantity(rows.filter(r=>r[1]!==5)),caught=quantity(rows.filter(r=>r[1]===5));
    sightings[id]=(sightings[id]||0)+Math.max(seen,caught);
    if(caught>seen)recovered[id]=(recovered[id]||0)+caught-seen;
  }
  return {pets,defeated,scans,sightings,recovered,observed:quantity(data.rows.filter(r=>r[1]===8)),
    renewed:quantity(data.rows.filter(r=>r[1]===9))};
}

export function petScores(day,facts,scored,overview,rules,candidates) {
  const groups=candidates||candidateSets();
  const caught=facts.pets.filter(p=>p.from===5),eggs=facts.pets.filter(p=>p.from===6);
  const count=rows=>total(rows.map(p=>p.n));
  const special=caught.filter(p=>p.form>0),n=count(caught),rare=count(special),hatched=count(eggs);
  const types=new Set(special.map(p=>p.species)).size;
  const obj={day,n,rare,hatched,types,defeated:facts.defeated,initial:facts.observed,renewed:facts.renewed};
  const missingEgg=count(eggs.filter(r=>!r.egg||r.affix<0));
  if(missingEgg)obj.missingEgg=missingEgg;
  overview.push(obj);
  if(n){
    scored.push(outcome('B01',[day],rare,{day,n,rare}));
    scored.push(outcome('B08',[day,n],types,{day,n,types}));
    for(let form=1;form<=5;form++){
      const amount=count(special.filter(p=>p.form===form));
      scored.push(outcome(classes[form],[day],amount,{day,n,form,amount,share:amount/n}));
      for(const [species,items] of grouped(caught,p=>p.species)) {
        const local=count(items.filter(p=>p.form===form));
        if(local)scored.push(outcome(classes[form],[day,species],local,{day,n:count(items),form,species,amount:local}));
      }
    }
  }
  for(const run of facts.scans) {
    const {world,initial,stars,minutes,deaths,renewed,before}=run;
    scored.push(outcome('B02',[day,world],initial,{day,world,initial}));
    if(renewed&&before>=0)scored.push(outcome('B19',[day,world,stars],before,{day,world,stars,before},'low'));
    if(run.complete&&deaths>0&&minutes>0)scored.push(outcome('B20',[day,world,stars,Math.ceil(minutes/30)],100*renewed/deaths,{day,world,stars,minutes,renewed,deaths}));
  }
  for(const row of facts.pets){
    const hatch=row.from===6;
    if(hatch&&(!row.egg||row.affix<0))continue;
    const context=hatch?[row.species,row.egg,row.affix]:[row.species];
    const head={day,species:row.species,form:row.form,...(hatch?{egg:row.egg,affix:row.affix}:{})};
    const profile=rules.pets?.[row.species];
    for(const [job,grade] of row.work){
      const match=row.joint.filter(j=>j.work.some(([id,score])=>id===job&&score===grade));
      const traits=match.length===1?matchingTraits(match[0],job,profile,rules):[];
      scored.push(outcome(hatch?'C09':'B15',[...context,job,row.form],grade,{...head,job,grade,traits,reference:rules.versions?.pet||rules.revision}));
    }
    for(const joint of row.joint){
      const {axes,factor}=joint,full=axes.filter(v=>v===9).length;
      const stats={...head,axes,full,factor};
      groups.add(hatch?'C05':'B10',context,stats);
      scored.push(outcome(hatch?'C06':'B11',context,full,stats));
      const core=coreStats(joint,profile);
      if(!hatch&&core)groups.add('B12',[...context,row.form],{...stats,preferred:core.preferred,reference:rules.versions?.pet||rules.revision});
      const fit=suitability(joint,profile,rules);
      if(fit) {
        const {value,...match}=fit;
        const parts={...stats,...match,reference:rules.versions?.pet||rules.revision};
        scored.push(outcome(hatch?'C08':'B14',[...context,row.form,fit.slots],value,parts));
        // The V2 factor field can identify at most one gene. With the
        // complete slot list, count all verified non-innate rainbow genes.
        if(factor>=0||fit.rainbow?.length)scored.push(outcome(hatch?'C07':'B13',
          [...context,row.form,fit.slots],fit.rainbow?.length||Number(factor>0),parts));
      }
    }
  }
  if(!candidates)scored.push(...groups.local());
  for(const same of grouped(eggs.filter(e=>e.egg&&e.affix>=0),e=>e.egg+'/'+e.affix).values()){
    const {egg,affix}=same[0];
    const scope=[day,egg,affix],n=count(same),desc={day,egg,affix,n};
    const target=rules.target?.('C',day,egg);
    if(target){
      const hits=same.filter(x=>x.species===target);
      scored.push(rateResult('C02',[...scope,target],count(hits),n,{...desc,target}));
      const first=hits.find(x=>x.first)?.first;
      if(first){
        if(first[0]===first[1])scored.push(outcome('C03',[...scope,target],first[0],{...desc,target},'low'));
        else (obj.bounds??=[]).push({...desc,target,first});
      }
    }
    for(const form of permittedForms(egg,affix,rules))
      scored.push(rateResult('C04',[...scope,form],count(same.filter(x=>x.form===form)),n,{...desc,form}));
  }
}
