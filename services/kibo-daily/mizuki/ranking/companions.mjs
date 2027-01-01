import {coreStats,matchingTraits,suitability} from './affinity.mjs';
import {revision,total} from './measure.mjs';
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
 FROM choices q JOIN kibo_rank.results a USING(code,cohort)
 WHERE a.region=$1 AND a.rule=$2 AND a.owner<>$4
 GROUP BY q.idx HAVING count(*)>=2`;

export function acquisition(row,id,rules){
  const {day,origin,form,egg,affix,sample}=row;
  const profile=rules.pets?.[id];
  const {axes,genes=[],work=[],factor,traits=[]}=sample;
  const score=(total(axes)-6)*100/48;
  const core=coreStats(sample,profile),fit=suitability(sample,profile,rules);
  const jobs=work.map(([job,grade])=>({job,grade,matched:matchingTraits(sample,job,profile,rules)}));
  return {day,origin,form,egg,affix,axes,score,genes,traits,factor,jobs,core,fit};
}

export async function companions(db,owner,region,rules,query){
  shape(query,['form','id','offset']);
  const {id=0,offset=0}=query;
  check(integer(id,0)&&integer(offset,0,1000000)&&offset%24===0&&(id||!offset));
  if(!id){
    const {rows}=await db.query(indexSql,[owner]);
    return {region,revision,species:rows};
  }
  const {rows}=await db.query(selectSql,[owner,String(id),offset]);
  const items=rows.slice(0,24).map(r=>acquisition(r,id,rules));
  const projection=[];
  for(const [idx,v] of items.entries()){
    const hatch=v.origin===6;
    if(hatch&&(!v.egg||v.affix<0))continue;
    const cohort=hatch?[id,v.egg,v.affix].join('/'):String(id);
    projection.push({idx,cohort,code:hatch?'C05':'B10',score:v.score.toFixed(9)});
  }
  if(projection.length){
    const ref=await db.query(peers,[region,revision,JSON.stringify(projection),owner]);
    for(const {idx,n,tied,below} of ref.rows)items[idx].comparison={n,tied,below};
  }
  const counts=!offset&&items.length?(await db.query(frequencies,[owner,String(id)])).rows:[];
  const partners=Object.entries(rules.heroes||{}).filter(([,v])=>v.partners?.includes(id)).map(([k])=>Number(k));
  return {region,id,offset,more:rows.length>24,items,revision,reference:rules.revision,partners,
    frequencies:Object.fromEntries(counts.map(({id,n})=>[id,n]))};
}
