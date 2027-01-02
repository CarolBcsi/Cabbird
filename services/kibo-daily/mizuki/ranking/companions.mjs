import {validateReadings,validateSix} from './panel-values.mjs';
import {unpackClaims} from './history.mjs';
import {matched as visibleWork} from './showcase.mjs';
import {coreStats,matchingTraits,suitability,permittedForms} from './affinity.mjs';
import {revision} from './measure.mjs';
import {measureGrades} from './ordinal.mjs';
import {check,integer,shape} from './receipts.mjs';

const source=`
 FROM kibo_rank.claims c
 CROSS JOIN LATERAL jsonb_array_elements(c.facts->'pets') AS pet
 WHERE c.owner=$1 AND c.channel=0 AND c.fresh`;
const indexSql=`
 SELECT (pet->>'species')::int AS id,sum((pet->>'n')::int)::int AS total,
 sum(jsonb_array_length(pet->'joint'))::int AS observed`+source+`
 GROUP BY 1 ORDER BY 3 DESC,1`;
// Stream only this participant's linked acquisition rows for one species.
// No inventory id, post-upgrade value, sequence or time is inferred here.
const selectSql=`
 SELECT c.game_day::text AS day,(pet->>'from')::int AS origin,
 (pet->>'form')::int AS form,(pet->>'egg')::int AS egg,(pet->>'affix')::int AS affix,
 individual AS sample
 FROM kibo_rank.claims c
 CROSS JOIN LATERAL jsonb_array_elements(c.facts->'pets') WITH ORDINALITY AS p(pet,idx)
 CROSS JOIN LATERAL jsonb_array_elements(pet->'joint') WITH ORDINALITY AS j(individual,seq)
 WHERE c.owner=$1 AND c.channel=0 AND c.fresh AND pet->>'species'=$2
 ORDER BY c.game_day DESC,p.idx,j.seq
 LIMIT 25 OFFSET $3`;
const frequencies=`
 SELECT g.id, count(*)::int AS n
 FROM kibo_rank.claims c
 CROSS JOIN LATERAL jsonb_array_elements(c.facts->'pets') AS pet
 CROSS JOIN LATERAL jsonb_array_elements(pet->'joint') AS sample
 CROSS JOIN LATERAL (SELECT 0 AS id UNION ALL
    SELECT v::int FROM jsonb_array_elements_text(sample->'genes') AS v) AS g
 WHERE c.owner=$1 AND c.channel=0 AND c.fresh AND pet->>'species'=$2
 AND jsonb_array_length(sample->'genes')>0
 GROUP BY 1`;
// No other person's value is transferred to the browser. For B10/C05 each
// participating profile has one best six-axis record in the comparison.
const peers=`
 WITH choices AS (SELECT * FROM jsonb_to_recordset($3::jsonb)
   AS q(idx int,code text,cohort text,score numeric))
 SELECT q.idx,count(*)::int AS n,
   count(*) FILTER(WHERE a.score<q.score)::int AS below,
   count(*) FILTER(WHERE a.score=q.score)::int AS tied
 FROM choices q JOIN kibo_rank.visible a USING(code,cohort)
 WHERE a.region=$1 AND a.rule=$2 AND a.owner<>$4
 GROUP BY q.idx HAVING count(*)>=2`;

export function acquisition(row,id,rules){
  const {day,origin,form,egg,affix,sample}=row;
  const profile=rules.pets?.[id];
  const {axes,genes=[],work=[],factor,traits=[]}=sample;
  const core=coreStats(sample,profile),fit=suitability(sample,profile,rules);
  const jobs=work.map(([job,grade])=>({job,grade,matched:matchingTraits(sample,job,profile,rules)}));
  const source=origin===6&&egg&&affix>=0&&rules.eggs?.[egg];
  const hatch=source?{forms:permittedForms(egg,affix,rules),outcomes:source.species?.length,
    guaranteed:[4,6,8,10,12].some(i=>(affix&(1<<(i-1)))&&source.affixes?.includes(i))}:undefined;
  return {day,origin,form,egg,affix,axes,genes,traits,factor,values:sample.values,initialLevel:sample.initialLevel,jobs,core,fit,hatch};
}

// A selected pet is an owner-only current snapshot. Never append to a
// claim, a grade histogram or an acquisition series, including on retry.
export function validateCompanion(p,rules){
  shape(p,['species','form','patch','level','day','axes','factor','genes','traits','work','stock','stats','values','potential','crown','rank','favor','variant','ceilings']);
  if(p.values!==undefined)validateSix(p.values);
  if(p.stats!==undefined)validateReadings(p.stats);
  if(p.potential!==undefined)check(Array.isArray(p.potential)&&p.potential.length===6&&
    p.potential.some(v=>v!==null)&&p.potential.every(v=>v===null||integer(v,0)));
  if(p.crown!==undefined)check(integer(p.crown,1,6));
  if(p.rank!==undefined)check(integer(p.rank,0,100));
  if(p.favor!==undefined)check(integer(p.favor,0,1000));
  if(p.variant!==undefined)check([1,3].includes(p.form)&&integer(p.variant,1,3));
  if(p.ceilings!==undefined)check(Array.isArray(p.ceilings)&&p.ceilings.length<=9&&p.ceilings.every((v,i)=>
    Array.isArray(v)&&v.length===2&&integer(v[0])&&integer(v[1],1,10000)&&(!i||v[0]>p.ceilings[i-1][0])&&
    Array.isArray(p.work)&&p.work.some(w=>w?.[0]===v[0]&&w?.[1]<=v[1])));
  check(p.stock===undefined||integer(p.stock,1,4095));
  check(integer(p.species)&&!!rules.pets?.[p.species]&&integer(p.form,0,5)&&integer(p.level,1,999));
  check(typeof p.patch==='string'&&p.patch.length<=30&&/^\d+(?:\.\d+)+$/.test(p.patch));
  check(typeof p.day==='string'&&/^20\d\d-\d\d-\d\d$/.test(p.day)&&Number.isFinite(Date.parse(p.day))&&
    new Date(p.day).toISOString().slice(0,10)===p.day&&Date.parse(p.day)<Date.now()+2*86400000);
  check(Array.isArray(p.axes)&&p.axes.length===6&&p.axes.every(v=>integer(v,1,9)));
  check(Array.isArray(p.genes)&&p.genes.length<=8&&new Set(p.genes).size===p.genes.length&&
    p.genes.every(g=>integer(g)&&!!rules.factors?.[g]));
  check(integer(p.factor,-1)&&(p.factor<=0||p.genes.includes(p.factor)));
  check(Array.isArray(p.traits)&&p.traits.length<=16&&new Set(p.traits).size===p.traits.length&&
    p.traits.every(t=>integer(t)&&!!rules.talents?.[t]));
  check(Array.isArray(p.work)&&p.work.length<=9&&p.work.every(pair=>Array.isArray(pair)&&pair.length===2&&
    [1,2,3,4,5,6,7,9,11].includes(pair[0])&&integer(pair[1],1,10000))&&new Set(p.work.map(w=>w[0])).size===p.work.length);
}

export async function saveCompanion(db,owner,body,rules){
  shape(body,['v','subject','region','consent','slot','participate','snapshot']);
  check(body.v===3&&body.consent===true,403,'consent');
  const {slot,snapshot:p}=body;
  check(body.subject==='companion'&&integer(slot,0,1)&&body.participate===false);
  if(p===null){
    await db.query('DELETE FROM kibo_rank.companion_views WHERE owner=$1 AND slot=$2',[owner,slot]);
    return;
  }
  validateCompanion(p,rules);
  await db.query(`INSERT INTO kibo_rank.companion_views AS v(owner,slot,snapshot) VALUES($1,$2,$3)
    ON CONFLICT(owner,slot) DO UPDATE SET snapshot=excluded.snapshot
    WHERE v.snapshot IS DISTINCT FROM excluded.snapshot`,[owner,slot,p]);
}

// Packed rows are resolved for this profile only. Stream one month at a
// time, newest first, in the same repeatable-read snapshot as the hot path.
// Retain only the requested page, counters and optional factor histogram.
async function storedCompanions(db,owner,id,offset) {
  if(!(await db.query(`SELECT FROM kibo_rank.claims WHERE owner=$1 AND channel=0 AND fresh
    AND facts ? 'bundle' LIMIT 1`,[owner])).rowCount)return null;
  const species=new Map(),hist=new Map(),entries=[];
  const stages={days:0,measured:0,seen:0,recovered:0,caught:null};
  let before='infinity',skip=offset;
  for(;;){
    const {rows}=await db.query(`SELECT game_day::text AS day,channel,facts FROM kibo_rank.claims
      WHERE owner=$1 AND channel=0 AND fresh AND game_day<$2::date ORDER BY game_day DESC LIMIT 31`,[owner,before]);
    for(const {day,facts} of await unpackClaims(db,rows,owner)){
      stages.days++;
      if('sightings' in facts)stages.measured++;
      stages.seen+=Number(facts.sightings?.[id]||0);
      stages.recovered+=Number(facts.recovered?.[id]||0);
      for(const pet of facts.pets||[]){
        const key=Number(pet.species);
        if(!id){
          const row=species.get(key)||{id:key,total:0,observed:0};
          row.total+=Number(pet.n);
          row.observed+=pet.joint?.length||0;
          species.set(key,row);
        }else if(id===key){
          if(pet.from===5)stages.caught=(stages.caught||0)+pet.n;
          for(const sample of pet.joint||[]){
            if(!offset&&sample.genes?.length)
              for(const gene of [0,...sample.genes])hist.set(gene,(hist.get(gene)||0)+1);
            if(skip){--skip;continue;}
            if(entries.length<25)entries.push({day,origin:pet.from,form:pet.form,egg:pet.egg??null,affix:pet.affix??null,sample});
          }
        }
      }
    }
    if(rows.length<31)break;
    before=rows.at(-1).day;
  }
  if(id){
    const {rows:[{cards}]}=await db.query(`SELECT count(*)::int AS cards FROM kibo_rank.showcase s
      WHERE s.owner=$1 AND s.rule=$3 AND expiry>now() AND snapshot#>>'{item,summary,species}'=$2 AND ${visibleWork}`,
      [owner,String(id),revision]);
    stages.cards=cards;
  }
  return {species:[...species.values()].sort((a,b)=>b.observed-a.observed||a.id-b.id),entries,stages,
    counts:[...hist].map(([id,n])=>({id,n}))};
}

export async function companions(db,owner,region,rules,query){
  shape(query,['form','id','offset']);
  const {id=0,offset=0}=query;
  check(integer(id,0)&&integer(offset,0,1000000)&&offset%24===0&&(id||!offset));
  const saved=(await db.query('SELECT slot,snapshot FROM kibo_rank.companion_views WHERE owner=$1 ORDER BY slot',[owner])).rows;
  const packed=await storedCompanions(db,owner,id,offset);
  if(!id){
    const rows=packed?.species??(await db.query(indexSql,[owner])).rows;
    for(const {snapshot:{species}} of saved){
      let item=rows.find(row=>row.id===species);
      if(!item){item={id:species,total:0,observed:0};rows.push(item);}
      item.current=(item.current||0)+1;
    }
    return {region,revision,species:rows};
  }
  const current=saved.filter(r=>r.snapshot.species===id).map(({slot,snapshot:p})=>({
    ...acquisition({day:p.day,origin:0,form:p.form,egg:0,affix:-1,sample:p},id,rules),
    current:true,slot,level:p.level,patch:p.patch,stock:p.stock,
    stats:p.stats,potential:p.potential,crown:p.crown,rank:p.rank,favor:p.favor,variant:p.variant,ceilings:p.ceilings,
  }));
  const rows=packed?.entries??(await db.query(selectSql,[owner,String(id),offset])).rows;
  const items=rows.slice(0,24).map(r=>acquisition(r,id,rules));
  const projection=[],groups=new Map();
  for(const [idx,v] of items.entries()){
    const hatch=v.origin===6;
    if(hatch&&(!v.egg||v.affix<0))continue;
    const cohort=hatch?[id,v.egg,v.affix].join('/'):String(id);
    const code=hatch?'C05':'B10';
    groups.set(code+'/'+cohort,{code,cohort});
    projection.push({idx,cohort,code});
    if(!hatch&&v.core){
      const scope=cohort+'/'+v.form;
      groups.set('B12/'+scope,{code:'B12',cohort:scope});
    }
  }
  if(projection.length){
    const norms=await db.query(`SELECT d.code,d.cohort,d.bins FROM
      jsonb_to_recordset($3::jsonb) AS x(code text,cohort text)
      JOIN kibo_rank.grade_distributions d USING(code,cohort)
      WHERE d.region=$1 AND d.rule=$2 AND NOT EXISTS (
        SELECT 1 FROM kibo_rank.grade_queue q WHERE (q.region,q.code,q.cohort)=(d.region,d.code,d.cohort))`,
      [region,revision,JSON.stringify([...groups.values()])]);
    const map=new Map(norms.rows.map(r=>[r.code+'/'+r.cohort,r.bins]));
    for(const q of projection){
      const v=items[q.idx],bins=map.get(q.code+'/'+q.cohort);
      if(!bins)continue;
      const {value,positions}=measureGrades(bins,v.axes);
      q.score=value.toFixed(9);
      v.score=value;
      v.positions=positions;
      const focus=map.get('B12/'+id+'/'+v.form);
      if(v.origin===5&&v.core&&focus){
        const result=measureGrades(focus,v.axes,v.core.preferred);
        v.core.value=result.value;
        v.core.n=result.positions[0].n;
      }
    }
    // Compute hypothetical standings for each selected use, never a
    // second public representative. The index identifies a question
    // within this response only, not an individual in storage.
    const comparisons=[];
    for(const {idx,score,cohort} of projection){
      const v=items[idx],hatch=v.origin===6;
      const add=(key,code,scope,value)=>{
        if(!Number.isFinite(value))return;
        comparisons.push({idx:comparisons.length,code,cohort:scope,score:value.toFixed(9),key,record:idx});
      };
      if(score)add('axes',hatch?'C05':'B10',cohort,Number(score));
      if(!hatch&&v.core?.n>1)add('partner','B12',cohort+'/'+v.form,v.core.value);
      if(v.fit){
        const slots=cohort+'/'+v.form+'/'+v.fit.slots;
        add('battle',hatch?'C08':'B14',slots,v.fit.value);
        if(v.factor>=0||v.fit.rainbow?.length)
          add('rainbow',hatch?'C07':'B13',slots,v.fit.rainbow?.length||Number(v.factor>0));
      }
      for(const job of v.jobs)add(String(job.job),hatch?'C09':'B15',cohort+'/'+job.job+'/'+v.form,job.grade);
    }
    if(comparisons.length){
      const ref=await db.query(peers,[region,revision,JSON.stringify(comparisons),owner]);
      for(const {idx,n,tied,below} of ref.rows){
        const q=comparisons[idx],row=items[q.record];
        if(q.key==='axes')row.comparison={n,tied,below};
        else (row.uses??={})[q.key]={n,tied,below,code:q.code};
      }
    }
  }
  const counts=!offset&&items.length?packed?.counts??(await db.query(frequencies,[owner,String(id)])).rows:[];
  const partners=Object.entries(rules.heroes||{}).filter(([,v])=>v.partners?.includes(id)).map(([k])=>Number(k));
  const profile=rules.pets?.[id],matched=new Set([...items,...current].flatMap(r=>[...r.genes,...r.traits]));
  const notes={};
  for(const key of matched)if(rules.notes?.[key])notes[key]=rules.notes[key];
  const alternate=(profile?.recommended||[]).filter(key=>rules.notes?.[key]).slice(0,24);
  for(const key of alternate)notes[key]=rules.notes[key];
  const rainbow=[...matched].filter(key=>rules.factors?.[key]?.[0]===6);
  const guidance={notes,alternate,rainbow,innate:profile?.innate||[],careers:profile?.careers||[]};
  const stages=packed?.stages??(await db.query(`WITH days AS (
    SELECT game_day,facts FROM kibo_rank.claims
    WHERE owner=$1 AND channel=0 AND fresh
  ) SELECT count(*)::int AS days, count(facts->'sightings')::int AS measured,
    sum(coalesce((facts->'sightings'->>($2::text))::int,0))::int AS seen,
    sum(coalesce((facts->'recovered'->>($2::text))::int,0))::int AS recovered,
    (SELECT sum((p->>'n')::int)::int FROM days,
      jsonb_array_elements(facts->'pets') p WHERE p->>'species'=$2 AND p->>'from'='5') AS caught,
    (SELECT count(*)::int FROM kibo_rank.showcase s WHERE owner=$1 AND s.rule=$3 AND expiry>now()
      AND snapshot#>>'{item,summary,species}'=$2 AND ${visibleWork}) AS cards FROM days`,
    [owner,String(id),revision])).rows[0];
  return {region,id,offset,more:rows.length>24,items,current,stages,revision,reference:rules.versions?.pet||rules.revision,partners,guidance,
    frequencies:Object.fromEntries(counts.map(({id,n})=>[id,n]))};
}
