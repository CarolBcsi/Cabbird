import {total} from './measure.mjs';

// Report ordered grades. Comparisons require a measured reference cohort.
export function coreStats(joint,profile){
  if(!profile?.core?.length||new Set(profile.core).size!==profile.core.length||
      !profile.core.every(i=>Number.isInteger(i)&&i>=0&&i<6))return null;
  const preferred=profile.core;
  const levels=preferred.map(i=>joint.axes[i]);
  return {preferred,levels};
}

export function matchingTraits(joint,job,profile,rules){
  if(!profile||!joint.traits?.length||!rules.talents)return [];
  return joint.traits.filter(id=>{
    const item=rules.talents[id];
    return item&&item[1]===job&&profile.careers.includes(item[0]);
  });
}

export function suitability(joint,profile,rules){
  const ids=joint.genes;
  if(!ids?.length||!profile||!rules.factors||ids.some(id=>!rules.factors[id]))return null;
  if(new Set(ids).size!==ids.length)return null;
  // Count actual replacements only. Innate genes confer no extra draw.
  const available=ids.filter(id=>!profile.innate.includes(id));
  const slots=available.length;
  if(!slots)return null;
  const rainbow=available.filter(id=>rules.factors[id][0]===6);
  if(joint.factor===0&&rainbow.length||joint.factor>0&&!rainbow.includes(joint.factor))return null;
  const matched=[],penalty=[],other=[],overlap=[];
  // Do not add rainbow points here. One piece of guidance per confirmed
  // family; a second grade has a slot cost, not a second recommendation.
  const winners=new Map();
  for(const id of available){
    const note=rules.notes?.[id];
    if(!note?.family)continue;
    const earlier=winners.get(note.family);
    if(!earlier||rules.notes[earlier].tier<note.tier)winners.set(note.family,id);
  }
  for(const id of available){
    const family=rules.notes?.[id]?.family;
    if(family&&winners.get(family)!==id){overlap.push(id);continue;}
    if(rules.factors[id][1]<0)penalty.push(id);
    else if(profile.recommended.includes(id)||profile.flash.includes(id))matched.push(id);
    else other.push(id);
  }
  const value=100*Math.max(0,matched.length-penalty.length)/slots;
  return {slots,matched,penalty,other,value,...(overlap.length?{overlap}:{}),
    ...(rainbow.length>1||rainbow.length&&joint.factor<0?{rainbow}:{})};
}

// The hatch receipt's acquisition time (basis 1) can prove a first index
// only if its hour is unambiguous. Scheduled finish times and incomplete
// logs must not stand in for acquisition evidence.
export function firstHatch(rows,dayRows){
  const measured=dayRows.filter(r=>r[1]===6&&r[7]?.[0]===rows[0]?.[3]&&r[7]?.[1]===rows[0]?.[4]);
  if(!rows.length||rows.some(r=>r[7]!==1)||total(rows.map(r=>r[8]))!==total(measured.map(r=>r[3])))return new Map();
  const first=new Map();
  let before=0;
  for(let i=0;i<24;i++) {
    const bucket=rows.filter(r=>r[6]===(4+i)%24);
    const size=total(bucket.map(r=>r[8]));
    for(const id of new Set(bucket.map(r=>r[0]))){
      if(first.has(id))continue;
      const hits=total(bucket.filter(r=>r[0]===id).map(r=>r[8]));
      first.set(id,[before+1,before+1+size-hits]);
    }
    before+=size;
  }
  return first;
}

export function permittedForms(egg,mask,rules) {
  if(mask<0)return [];
  if(rules.hatchForms?.[egg])return rules.hatchForms[egg];
  const book=rules.eggs?.[egg];
  if(!book)return [];
  // The published affix table names only these three variants. Guaranteed
  // results and unlisted compound outcomes are not random opportunities.
  const has=i=>(mask&(1<<(i-1)))!==0;
  const odds=[];
  for(const [form,increased,guaranteed] of [[1,[3,9],[4,10]],[2,[5],[6]],[4,[7,11],[8,12]]])
    if(!guaranteed.some(has)&&increased.some(i=>has(i)&&book.affixes.includes(i)))odds.push(form);
  return odds;
}
