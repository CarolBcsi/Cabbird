// Compare catalogue values only. Stored player attributes, combat state,
// ownership and rating tables are never inputs to these sums.
const slots=[0,1,2,3,4];
export const targets={
  damage:[0,1,2,3,4,6,7,8,9,10,11,12,13,14,15],
  healing:[20,5,19],shield:[16,17,19],support:[5,19],break:[18,5,19],
};
export const gearIds=p=>p.gear.map(entry=>entry===null?null:(entry[0]||0));

export function outfit(rules,hero,stage) {
  const plan=rules.heroes[hero]?.equipment?.[stage];
  return plan?.length===5&&plan.every((id,i)=>rules.gear[id]===i+1)?[...plan]:null;
}
export function suits(rules,items){
  const counts=new Map();
  let missing=0;
  for(const id of items.slice(1)){
    if(id===0)continue;
    const group=rules.gearSets?.[id];
    if(group==null){missing++;continue;}
    if(group)counts.set(group,(counts.get(group)||0)+1);
  }
  const active=[...counts].find(([,count])=>count===4)?.[0]||null;
  return {active,missing,counts:[...counts]};
}
function addRows(rules,id,multiplier,record){
  if(id===0)return true;
  const lines=rules.gear[id]===1?rules.weaponValues?.[id]:rules.armorValues?.[id];
  if(!lines?.length)return false;
  for(const [kind,raw] of lines){
    const pct=raw.endsWith('%'),v=parseFloat(raw);
    if(!Number.isFinite(v))return false;
    const key=kind+(pct?'%':'');
    const entry=record.get(key)||{kind,pct,left:0,right:0};
    entry[multiplier]+=Math.round(v*10000);
    record.set(key,entry);
  }
  return true;
}
export function previewSwap(rules,base,mode,candidate,goal){
  const {hero,items}=base;
  const profile=rules.heroes?.[hero],role=rules.actorInfo?.[hero];
  if(!role||!profile||!Array.isArray(items)||items.length!==5||!Object.hasOwn(targets,goal))return null;
  const picked=mode==='set'?[1,2,3,4]:[mode];
  if(!picked.every(i=>slots.includes(i)))return null;
  const next=items.map((old,i)=>picked.includes(i)?candidate?.[i]:old);
  if(!picked.every(i=>Number.isSafeInteger(next[i])&&rules.gear[next[i]]===i+1))return null;
  if(mode===0&&next[0]!==items[0] &&
     !(rules.weapons?.[hero]||[]).includes(next[0])&&
     !Object.values(profile.equipment).some(g=>g[0]===next[0]))return null;
  const changes=picked.filter(i=>next[i]!==items[i]);
  const map=new Map(),unread=[];
  for(const i of changes){
    if(items[i]===null||!addRows(rules,items[i],'left',map)||!addRows(rules,next[i],'right',map))unread.push(i);
  }
  const priority=kind=>targets[goal].includes(kind)?0:1;
  const rows=unread.length?[]:[...map.values()].map(({kind,pct,left,right})=>({
    kind,pct,from:left/10000,to:right/10000,difference:(right-left)/10000,
    focus:!priority(kind),near:Math.abs(right-left)<50,
    offElement:kind>=6&&kind<16&&!role.elements.includes(kind-6),
  })).sort((a,b)=>priority(a.kind)-priority(b.kind)||a.kind-b.kind);
  const old=suits(rules,items),now=suits(rules,next);
  const sameSuit=old.active===now.active&&!old.missing&&!now.missing&&
    JSON.stringify(old.counts.slice().sort())===JSON.stringify(now.counts.slice().sort());
  const soulJob=rules.animaInfo?.[base.soul]?.job,partner=rules.petInfo?.[base.pet];
  return {hero,next,changes,rows,unread,old,now,
    lost:!!old.active&&now.active!==old.active&&!now.missing,
    gained:!!now.active&&now.active!==old.active&&!old.missing,
    close:!unread.length&&sameSuit&&rows.every(x=>x.near)&&!rows.some(x=>x.offElement),
    match:soulJob&&role.job?soulJob===role.job:null,
    shared:partner?.elements.some(e=>role.elements.includes(e))??null};
}
export function soloCopy(first,second,index){
  if(!second||first.hero===second.hero||!first.changes.includes(index)||!second.changes.includes(index))return false;
  return first.next[index]===second.next[index];
}
