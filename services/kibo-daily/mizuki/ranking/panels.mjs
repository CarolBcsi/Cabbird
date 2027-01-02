import {validateReadings} from './panel-values.mjs';
import {validateCompanion} from './companions.mjs';
import {integer,shape,check} from './receipts.mjs';
import {outcome} from './measure.mjs';

// Private, selected by the player. There are no actor, item-instance or
// replay identifiers in this protocol. Null = the reader could not establish
// the slot. [] = the reader could establish that it was empty.
export const attributes=[1,3,5,6,7,8,21,22,23,24,29,105,229,230,231];
const identical=(a,b)=>JSON.stringify(a)===JSON.stringify(b);
function validatePairs(rows,max,keyOK,valueOK) {
  check(Array.isArray(rows)&&rows.length<=max);
  let previous=0;
  for(const p of rows){
    check(Array.isArray(p)&&p.length===2&&integer(p[0])&&p[0]>previous&&keyOK(p[0])&&valueOK(p[1],p[0]));
    previous=p[0];
  }
}
function item(entry,slot,rules) {
  if(entry===null)return;
  check(Array.isArray(entry));
  if(entry.length===0)return;
  check(entry.length===(slot?4:3)&&entry.every(v=>integer(v,0)));
  const [id,lv,star,quality]=entry;
  check(lv<=250&&star<=50&&(!slot||quality<=100));
  check(slot?rules.gear?.[id]===slot:!!rules.souls?.[id],422,'gear');
}

export function validatePanel(p,rules){
  const fields=['hero','level','rank','star','grade','patch','gear','soul','pet','skills','stats','stable'];
  shape(p,[...fields,'companion']);
  if(Object.hasOwn(p,'companion')){
    validateCompanion(p.companion,rules);
    check(p.companion.species===p.pet&&p.companion.patch===p.patch&&
      !Object.hasOwn(p.companion,'stock'),422,'companion');
  }
  check(fields.every(k=>Object.hasOwn(p,k)));
  const hero=rules.heroes?.[p.hero];
  check(integer(p.hero)&&!!hero&&integer(p.level,1,250)&&integer(p.rank,0,50)&&
    integer(p.star,0,50)&&integer(p.grade,0,50),422,'hero');
  check(typeof p.patch==='string'&&/^[0-9]{1,5}(?:[.][0-9]{1,8}){1,4}$/.test(p.patch)&&p.patch.length<=30);
  check(p.pet===null||integer(p.pet,0)&&(!p.pet||!!rules.pets?.[p.pet]),422,'pet');
  check(Array.isArray(p.gear)&&p.gear.length===5);
  for(let i=0;i<p.gear.length;i++)item(p.gear[i],i+1,rules);
  item(p.soul,0,rules);
  // Use the game's documented scale before any localization. Unknown
  // stats and free-form names cannot enter the ranking service.
  check(typeof p.stable==='boolean');
  validateReadings(p.stats);
  validatePairs(p.skills,18,id=>Math.floor(id/100)===p.hero||!!hero.skills[id],v=>integer(v,1,100));
  check(p.stats.length===0||p.stable,422,'combat');
  return p;
}

export function comparePanels(left,right) {
  if(!left||!right||left.hero!==right.hero)return {status:'character'};
  if(left.patch!==right.patch)return {status:'patch'};
  const changes=[];
  let incomplete=false;
  const pair=(key,a,b)=>{
    if(a===null||b===null){incomplete=true;return;}
    if(!identical(a,b))changes.push(key);
  };
  for(const key of ['level','rank','star','grade','soul','skills'])pair(key,left[key],right[key]);
  // Not sharing a partner is neither an empty slot nor a change of gear.
  if(left.companion&&right.companion)pair('pet',left.pet,right.pet);
  for(let i=0;i<5;i++)pair('gear'+i,left.gear[i],right.gear[i]);
  const previous=new Map(left.stats),diff=[];
  if(left.stable&&right.stable)for(const [id,value] of right.stats)
    if(previous.has(id))diff.push([id,previous.get(id),value,value-previous.get(id)]);
  const state=changes.length>1?'multi':incomplete?'partial':changes.length?'one':'same';
  return {status:state,changes,incomplete,diff};
}

export function describePanel(p,rules) {
  const hero=rules.heroes?.[p.hero];
  if(!hero)return null;
  const stages=Object.entries(hero.equipment).sort((a,b)=>Number(a[0])-Number(b[0]));
  const active=stages.filter(([stage])=>Number(stage)<=p.level).at(-1);
  const upcoming=stages.find(([stage])=>Number(stage)>p.level);
  const essence=p.soul?.[0];
  const preferred=!essence?null:hero.primary.includes(essence)?'primary':hero.alternate.includes(essence)?'alternate':'other';
  return {active,upcoming,preferred,primary:hero.primary,alternate:hero.alternate,
    partners:hero.partners,weapons:rules.weapons?.[p.hero]||[],
    skills:hero.skills,reference:rules.versions?.hero||rules.revision};
}

// Use only persistent, observed panel values against a fixed, unbroken
// target. Burst and repeatable actions have distinct comparison groups.
// C++ uses nearbyint (ties to even) for gauge and round for damage.
const nearestEven=x=>x%1===0.5?Math.floor(x/2+0.5)*2:Math.round(x);
export function rotationScores(panel,model,scope,detail) {
  if(!model||!panel.stable||!model.templates?.[panel.hero])return [];
  const stats=new Map(panel.stats),rows=[];
  const chance=Math.min(1,stats.get(7)/10000),critical=Math.max(1,stats.get(8)/10000);
  for(const mode of ['steady','burst']){
    const window=model.templates[panel.hero][mode];
    if(!window)continue;
    let expected=0,stagger=0;
    for(const [key,ratio,weight] of window.hits){
      const normal=ratio*(stats.get(key)/10000);
      expected+=Math.round(normal)*(1-chance)+Math.round(normal*critical)*chance;
      stagger+=nearestEven(weight*(stats.get(230)/10000));
    }
    const {actions,seconds,end}=window;
    const meta={...detail,mode,stage:model.stage,enemy:model.enemy,enemyLevel:model.level,skill:model.skill,
      actorLevel:model.actorLevel,modelVersion:model.version,seconds,actions,deficit:100-end,hits:window.hits.length};
    const cohort=[...scope,mode,model.stage,model.enemy,model.level,model.key];
    if(expected>0&&expected/seconds<1e12)
      rows.push(outcome('E06',cohort,expected/seconds,{...meta,expected}));
    if(stagger>=0&&stagger/seconds<1e12&&window.hits.some(h=>h[2]>0))
      rows.push(outcome('E08',cohort,stagger/seconds,{...meta,stagger,gauge:model.gauge}));
  }
  return rows;
}

// Direct display values only. The same submitted panel supplies all fields.
// Missing gear, expired bonuses and inferred catalogue attributes are never
// used to fill an absent measurement or to construct a synthetic total.
export function panelScores(panel,rules) {
  const rows=[];
  if(!panel)return rows;
  try{validatePanel(panel,rules);}catch{return rows;}
  const {hero,patch,level,rank,star,grade,pet,stats,skills,gear,soul,stable}=panel;
  const scope=[hero,patch,level,rank,star,grade];
  const detail={hero,patch,level,rank,star,grade,reference:rules.versions?.hero||rules.revision};
  const profile=rules.heroes[hero];
  for(const [id,lv] of skills){
    const cap=profile.skills[id];
    if(!cap||lv>cap)continue;
    rows.push(outcome('E02',[...scope,id,cap],100*lv/cap,{...detail,skill:id,lv,cap}));
  }
  if(!stable)return rows;
  rows.push(...rotationScores(panel,rules.rotations,scope,detail));
  const fixed=gear.every(x=>x?.length===4)&&soul?.length===3;
  const docs=Object.keys(profile.skills);
  const progress=new Map(skills);
  const complete=docs.length>0&&docs.every(k=>progress.has(Number(k))&&progress.get(Number(k))<=profile.skills[k]);
  for(const [id,raw] of stats){
    // A private equipment sheet may carry additional readings. A new
    // reading never opts the player into an additional leaderboard.
    if(!attributes.includes(id))continue;
    const value=id===6?raw:raw/10000;
    const summary={...detail,stat:id,raw};
    if(id===23||id===24)rows.push(outcome('E07',[...scope,id],value,summary));
    rows.push(outcome('E01',[...scope,id],value,summary));
    if(!fixed||!complete)continue;
    const levels=docs.map(k=>progress.get(Number(k))).join('.');
    // Only E03 fixes a partner. A legacy species number alone is not
    // evidence that the player chose to include a companion snapshot.
    if(panel.companion){
      const weapon=gear[0];
      const setup=[...scope,id,weapon.join('.'),soul.join('.'),pet,levels];
      if(setup.join('/').length<180)rows.push(outcome('E03',setup,value,
        {...summary,weapon,soul,pet,gear:gear.slice(1),levels}));
    }
    // E11 describes equivalent observed development only; it never
    // estimates money, time played or undisclosed inventory.
    const band=[...scope,id,gear.map(e=>e.slice(1).join('.')).join('-'),soul.slice(1).join('.'),levels];
    if(band.join('/').length<180)rows.push(outcome('E11',band,value,{...summary,levels}));
  }
  return rows;
}

export async function selectPanels(db,owner,rules) {
  // Project out legacy clear records at the storage boundary, including on rebuild.
  const {rows}=await db.query("SELECT slot,snapshot-'battle' AS snapshot,participate FROM kibo_rank.loadouts WHERE owner=$1 ORDER BY slot",[owner]);
  const selected=rows.find(p=>p.participate);
  return {
    saved:rows.map(({snapshot,...p})=>({...p,guide:describePanel(snapshot,rules),
      snapshot:snapshot.companion?snapshot:{...snapshot,pet:null}})),
    comparison:rows.length===2?comparePanels(rows[0].snapshot,rows[1].snapshot):null,
    scores:panelScores(selected?.snapshot,rules)
  };
}

export async function savePanel(db,owner,info,rules) {
  shape(info,['v','region','consent','slot','participate','snapshot']);
  const {v,consent,slot,participate,snapshot}=info;
  check(v===3&&consent===true,403,'consent');
  check(integer(slot,0,1)&&typeof participate==='boolean');
  if(snapshot===null){
    check(!participate);
    return (await db.query('DELETE FROM kibo_rank.loadouts WHERE owner=$1 AND slot=$2',[owner,slot])).rowCount>0;
  }
  validatePanel(snapshot,rules);
  if(participate)check(panelScores(snapshot,rules).length>0,422,'incomplete');
  if(participate)await db.query('UPDATE kibo_rank.loadouts SET participate=false WHERE owner=$1 AND slot<>$2 AND participate',[owner,slot]);
  const saved=await db.query('INSERT INTO kibo_rank.loadouts AS l(owner,slot,participate,snapshot) VALUES ($1,$2,$3,$4) '+
    'ON CONFLICT(owner,slot) DO UPDATE SET participate=excluded.participate,snapshot=excluded.snapshot '+
    'WHERE (l.snapshot,l.participate) IS DISTINCT FROM (excluded.snapshot,excluded.participate)',
    [owner,slot,participate,snapshot]);
  return saved.rowCount>0;
}
