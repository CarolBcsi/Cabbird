import {attributes} from './panels.mjs';
import {unpackClaims} from './history.mjs';
import {measureGrades} from './ordinal.mjs';

// Match on acquisition evidence, never on the species alone. Two pets with
// the same visible grades but different genes must not exchange attributes.
// Restrict the read to this page, in a single query on fresh owner receipts.
async function acquiredDetails(db,owner,region,revision,items,hidden){
  const pets=items.filter(({code,summary:s})=>s.species&&s.day&&
    /^[BC]/.test(code)&&(s.axes?.length===6||s.job)&&
    !(code[0]==='B'?['B10','B11','B13','B14','B15']:['C05','C06','C07','C08','C09'])
      .some(id=>hidden.includes(id)));
  if(!pets.length)return;
  // At most the distinct acquisition days on this page. Hot rows project
  // only relevant species. Archived rows use the same verified unpacker
  // as the personal archive, scoped to this owner.
  const days=[...new Set(pets.map(x=>x.summary.day))];
  const ids=[...new Set(pets.map(x=>String(x.summary.species)))];
  const {rows}=await db.query(`
    SELECT game_day::text AS day,channel,
      CASE WHEN facts ? 'bundle' THEN facts ELSE jsonb_build_object('pets',
        (SELECT jsonb_agg(p) FROM jsonb_array_elements(facts->'pets') p WHERE p->>'species'=ANY($3::text[]))) END AS facts
    FROM kibo_rank.claims WHERE owner=$1 AND channel=0 AND fresh AND game_day=ANY($2::date[])
    ORDER BY game_day`,[owner,days,ids]);
  const claims=new Map((await unpackClaims(db,rows,owner)).map(row=>[row.day,row.facts.pets||[]]));
  const targets=new Map();
  for(const row of pets){
    const {summary:s,code}=row,origin=code[0]==='B'?5:6;
    const matching=new Map();
    for(const pet of claims.get(s.day)||[]){
      if(pet.species!==s.species||pet.from!==origin||pet.form!==s.form||
         (s.egg&&(s.egg!==pet.egg||s.affix!==pet.affix)))continue;
      for(const {axes,factor,traits,work,genes,values,initialLevel} of pet.joint||[]){
        if(s.axes&&!s.axes.every((v,i)=>v===axes[i]))continue;
        if(s.factor!=null&&factor!==s.factor)continue;
        if(s.job&&!work?.some(([job,grade])=>job===s.job&&grade===s.grade))continue;
        const value={axes,factor,traits,work,genes,values,initialLevel};
        matching.set(JSON.stringify(value),value);
        if(matching.size>1)break;
      }
      if(matching.size>1)break;
    }
    if(matching.size===1)row.profile=matching.values().next().value;
    const axes=row.profile?.axes||s.axes;
    if(!axes||s.axesReference||origin===6&&(!s.egg||s.affix<0))continue;
    const reference=origin===5?'B10':'C05';
    const cohort=origin===5?String(s.species):[s.species,s.egg,s.affix].join('/');
    const key=reference+'/'+cohort;
    if(!targets.has(key))targets.set(key,{code:reference,cohort,rows:[]});
    targets.get(key).rows.push({row,axes});
  }
  if(!targets.size)return;
  const groups=Array.from(targets.values(),({code,cohort})=>({code,cohort}));
  const {rows:bins}=await db.query(`
    SELECT d.code,d.cohort,d.bins FROM jsonb_to_recordset($3::jsonb) AS z(code text,cohort text)
    JOIN kibo_rank.grade_distributions d USING(code,cohort)
    WHERE d.region=$1 AND d.rule=$2 AND NOT EXISTS (
      SELECT FROM kibo_rank.grade_queue q WHERE (q.region,q.code,q.cohort)=(d.region,d.code,d.cohort))`,
    [region,revision,JSON.stringify(groups)]);
  for(const g of bins)for(const {row,axes} of targets.get(g.code+'/'+g.cohort).rows){
    const {positions}=measureGrades(g.bins,axes);
    if(positions.some(x=>!x||x.n<3||!x.tied))continue;
    row.profile={...row.profile,individuals:positions[0].n,
      axesReference:positions.map(({below,tied,median})=>[below,tied,median])};
  }
}

// Enrich the selected private results from the same transaction as the
// standings. No extra writes, inventory, player token or off-page requests.
export async function addCardDetails(db,owner,region,revision,items,hidden) {
  await acquiredDetails(db,owner,region,revision,items,hidden);
  const days=items.filter(r=>/^B0[1345678]$/.test(r.code)&&!r.summary.species);
  const codes=['B03','B05','B06','B04','B07'];
  if(days.length&&!codes.some(code=>hidden.includes(code))){
    const dates=[...new Set(days.map(r=>r.summary.day))];
    // Independent species counters are already present. Do not join them
    // into the ranking calculation, where they would multiply each score.
    const {rows}=await db.query(`
      SELECT left(cohort,10) AS day,code,(summary->>'species')::int AS species,
             (summary->>'amount')::int AS amount
        FROM kibo_rank.results
       WHERE owner=$1 AND region=$2 AND rule=$3 AND code=ANY($4::text[])
         AND left(cohort,10)=ANY($5::text[]) AND summary ? 'species' AND score>0
       ORDER BY 1,2,3`,[owner,region,revision,codes,dates]);
    const daily=new Map();
    for(const row of rows){
      const group=daily.get(row.day)||[];
      group.push(row);daily.set(row.day,group);
    }
    for(const {code,summary:s} of days){
      const featured=new Map(),counts=[0,0,0,0,0];
      for(const r of daily.get(s.day)||[]){
        if(!r.species||!r.amount)continue;
        counts[codes.indexOf(r.code)]+=r.amount;
        if(!s.form||r.code===code)featured.set(r.species,(featured.get(r.species)||0)+r.amount);
      }
      const total=[...featured.values()].reduce((a,b)=>a+b,0);
      if(!total||total!==(s.rare??s.amount??total)||total>s.n)continue;
      if(code==='B08'&&featured.size!==s.types)continue;
      s.specimens=[...featured].sort((a,b)=>b[1]-a[1]||a[0]-b[0]).slice(0,5);
      s.kinds=featured.size;
      if(code==='B01')s.forms=counts;
    }
  }
  const panels=items.filter(r=>['E01','E02','E03','E07','E11'].includes(r.code));
  if(panels.length){
    // The same character may have two saved builds. Only one can
    // participate, and the builds are never combined.
    const {rows:[source]}=await db.query(`
      SELECT snapshot->'hero' AS hero,snapshot->'patch' AS patch,
             snapshot->'level' AS level,snapshot->'grade' AS grade,
             snapshot->'rank' AS rank,snapshot->'star' AS star,
             snapshot->'skills' AS skills,snapshot->'stable' AS stable,snapshot->'stats' AS readings,
             CASE WHEN snapshot ? 'companion' THEN snapshot->'companion'->'species' END AS partner,
             snapshot->'gear' AS gear,snapshot->'soul' AS soul
      FROM kibo_rank.loadouts WHERE owner=$1 AND participate`,[owner]);
    if(!source||!Array.isArray(source.gear))return;
    for(const item of panels){
      const {summary:s}=item;
      if(!['hero','patch','level','grade','rank','star'].every(key=>source[key]===s[key]))continue;
      item.profile={};
      if(!hidden.includes('E02')&&Array.isArray(source.skills))item.profile.skills=source.skills;
      if(!hidden.includes('E03')&&source.partner)item.profile.partner=source.partner;
      const [weapon,...gear]=source.gear;
      if(weapon)s.weapon=weapon;
      if(gear.some(Boolean))s.gear=gear.filter(Boolean);
      if(source.soul)s.soul=source.soul;
    }
    // Pull only the current build's public attribute cohorts. One indexed
    // join covers every E01/E07 sheet, including entries on another page.
    const stats=panels.filter(row=>row.profile&&source.stable!==false);
    if(!stats.length||hidden.includes('E01'))return;
    const keys=[5,1,3,7,8,230,229,23,24,6,105,21,22,29,231];
    const prefix=[source.hero,source.patch,source.level,source.rank,source.star,source.grade].join('/');
    const {rows:values}=await db.query(`
      WITH matches AS MATERIALIZED (
        SELECT me.cohort,me.summary,v.score,me.score AS mine,v.owner
          FROM kibo_rank.results me JOIN kibo_rank.results v USING(region,rule,code,cohort)
         WHERE me.owner=$1 AND me.region=$2 AND me.rule=$3 AND me.code='E01'
           AND me.cohort=ANY($4::text[])
      ), kits AS MATERIALIZED (
        -- Compare an owner's current participating slot at most once per
        -- request, even when the page shows all of its measured attributes.
        SELECT o.owner,
          (($5::jsonb) IS NOT NULL AND l.snapshot->'gear'->0=$5::jsonb) AS weapon,
          (($6::jsonb) IS NOT NULL AND l.snapshot->'gear'=$6::jsonb AND
            l.snapshot->'soul'=$7::jsonb AND l.snapshot->'skills'=$8::jsonb) AS loadout
          FROM (SELECT DISTINCT owner FROM matches) o
          JOIN kibo_rank.loadouts l ON l.owner=o.owner AND l.participate
      )
      SELECT (summary->>'stat')::int AS id,(summary->>'value')::float8 AS value,
             array[count(*) FILTER (WHERE weapon),count(*) FILTER (WHERE weapon AND score>mine),
                   count(*) FILTER (WHERE weapon AND score=mine)]::int[] AS weapon,
             array[count(*) FILTER (WHERE loadout),count(*) FILTER (WHERE loadout AND score>mine),
                   count(*) FILTER (WHERE loadout AND score=mine)]::int[] AS loadout,
             CASE WHEN count(*)>=3 THEN
              (count(*) FILTER (WHERE score<mine)+count(*) FILTER (WHERE score=mine)*0.5)::float8/count(*)
             END AS mid
        FROM matches LEFT JOIN kits USING(owner)
       GROUP BY cohort,summary`,[owner,region,revision,keys.map(id=>prefix+'/'+id),
      source.gear[0]?.length===4?JSON.stringify(source.gear[0]):null,
      source.gear.length===5&&source.gear.every(x=>x?.length===4)&&source.soul?.length===3&&
        source.skills?.length&&!hidden.includes('E02')?JSON.stringify(source.gear):null,
      JSON.stringify(source.soul),JSON.stringify(source.skills)]);
    const byKey=new Map(values.map(r=>[r.id,r]));
    for(const {summary:s,profile,code,cohort} of stats){
      if(code!=='E02'&&(!cohort.startsWith(prefix+'/'+s.stat)||byKey.get(s.stat)?.value!==s.value))continue;
      const active=keys.filter(k=>byKey.has(k));
      // Fixed order, with the chosen attribute always visible. Never pick
      // whichever stats happened to score highest. No made-up zero axes.
      profile.stats=active.map(id=>[id,byKey.get(id).value]);
      for(const [id,raw] of source.readings||[]){
        if(!attributes.includes(id))profile.stats.push([id,raw/10000]);
      }
      if(!s.stat||!active.includes(s.stat))continue;
      if(code==='E01'){
        const {weapon,loadout}=byKey.get(s.stat);
        const position=([n,ahead,tied])=>n>1&&tied>0?{n,rank:ahead+1,tied}:null;
        if(weapon&&loadout)profile.matched={weapon:position(weapon),loadout:position(loadout)};
      }
      const visible=active.includes(s.stat)&&active.indexOf(s.stat)<6?active.slice(0,6):
        [...active.slice(0,5),s.stat];
      s.cardStats=visible.map(id=>{
        const {value,mid}=byKey.get(id);
        return [id,value,mid===null?null:Math.round(10000*mid)];
      });
    }
  }
}
