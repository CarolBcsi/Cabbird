import {revision} from './measure.mjs';

// A01 proves the position of the first SSR in this banner, including the
// starting carry. A13 proves a continuous, guaranteed-target path even when
// no SSR has dropped yet. A05 alone proves neither. Join these in one DB
// snapshot; never retrieve the identity, receipt or sequence into the page.
const ledger=`
  WITH paths AS (
    SELECT owner,cohort,summary,(summary->>'n')::int AS n
    FROM kibo_rank.results WHERE region=$1 AND rule=$2 AND code='A05'
      AND cohort=ANY($3::text[]) AND summary->>'version'=($4::jsonb->>cohort)
  ), opens AS (
    SELECT owner,cohort,(summary->>'carry')::int AS carry,summary->>'version' AS version
    FROM kibo_rank.results WHERE region=$1 AND rule=$2 AND code='A13'
      AND cohort=ANY($3::text[]) AND summary->>'version'=($4::jsonb->>cohort)
  ), source AS (
    SELECT p.cohort,p.n,(f.summary->>'first')::int AS pos,
      (f.summary->>'gap')::int AS gap,(f.summary->>'item')::int AS item,
      -- First of any SSR is a verifiable hit independently of a rate-up
      -- or a probability curve. With no hit we need a full verified prefix.
      (f.summary IS NOT NULL OR (o.carry IS NOT NULL AND p.summary->>'gold'='0')) AS complete
    FROM paths p LEFT JOIN opens o ON o.owner=p.owner AND o.cohort=p.cohort
      AND o.version=p.summary->>'version'
    LEFT JOIN kibo_rank.results f ON p.owner=f.owner AND f.region=$1 AND f.rule=$2
      AND f.code='A01' AND split_part(f.cohort,'/',3)=split_part(p.cohort,'/',3)
      AND f.cohort=p.cohort||'/'||(f.summary->>'carry')
      AND f.summary->>'version'=p.summary->>'version'
  ), fastest AS (
    SELECT cohort,min(pos) AS best FROM source GROUP BY cohort
  )
  SELECT cohort,k,count(*)::int AS total,
    count(pos)::int AS located,
    count(*) FILTER(WHERE complete AND pos<=k)::int AS hits,
    count(*) FILTER(WHERE complete AND n>=k AND (pos IS NULL OR pos>k))::int AS misses,
    count(*) FILTER(WHERE complete AND n<k AND pos IS NULL)::int AS pending,
    count(*) FILTER(WHERE complete AND pos IS NULL)::int AS waiting,
    max(n) FILTER(WHERE complete AND pos IS NULL)::int AS longest,
    min(best) AS best,
    count(*) FILTER(WHERE pos=best)::int AS tied,
    min(gap) FILTER(WHERE pos=best) AS low,
    max(gap) FILTER(WHERE pos=best) AS high,
    CASE WHEN count(DISTINCT item) FILTER(WHERE pos=best)=1
      THEN min(item) FILTER(WHERE pos=best) END AS reward
  FROM source JOIN fastest USING(cohort)
  CROSS JOIN unnest(ARRAY[10,30,50]) AS k
  GROUP BY cohort,k ORDER BY cohort,k`;

export async function openings(pool,region,events) {
  const groups=new Map();
  const keys=new Set(events.filter(x=>x.market===region&&x.id&&x.occurrence&&x.version&&
    x.through&&x.start&&['active','closed','update'].includes(x.phase))
    .map(x=>[x.kind,x.id,x.occurrence].join('/')));
  if(!pool||!keys.size)return groups;
  const versions=Object.fromEntries(events.filter(x=>x.market===region&&x.occurrence&&x.version)
    .map(x=>[[x.kind,x.id,x.occurrence].join('/'),x.version]));
  const {rows}=await pool.query(ledger,[region,revision,[...keys],JSON.stringify(versions)]);
  for(const {cohort,k,hits,misses,pending,...base} of rows){
    if(!groups.has(cohort))groups.set(cohort,{...base,milestones:[]});
    const observed=hits+misses+pending;
    groups.get(cohort).milestones.push({k,hits,misses,pending,unknown:base.total-observed});
  }
  return groups;
}

// Coalesce different date and language requests. The source generation is
// evicted on rank writes; a slow, older query cannot repopulate this cache.
export function openingCache(pool) {
  const cache=new Map();
  return {
    clear:()=>cache.clear(),
    get(calendar){
      const {region,version,lastClosed,events}=calendar;
      const entry=cache.get(region),key=version+'/'+lastClosed;
      if(entry?.key===key&&Date.now()<entry.until)return entry.value;
      const value=openings(pool,region,events).catch(()=>null);
      cache.set(region,{key,until:Date.now()+20000,value});
      return value;
    }
  };
}
