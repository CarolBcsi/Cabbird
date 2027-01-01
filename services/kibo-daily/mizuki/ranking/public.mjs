import {check,validRegion,integer} from './receipts.mjs';
import {revision} from './measure.mjs';

// The value used for sorting a rate is its lower confidence limit. Keep
// it separate from the observed fraction. Select only the counts required
// for that fraction and the public reward for a verified first pull.
// A tied group may have different rewards. In that case no single reward
// is attributed to the entire group. No identity or arbitrary JSON leaves SQL.
const evidence=`
  CASE WHEN bool_and(summary->>'method' IS NOT DISTINCT FROM 'wilson') THEN
    jsonb_build_object('hits',sum((summary->>'hits')::bigint),
                       'trials',sum((summary->>'trials')::bigint))
    WHEN code IN ('A01','A02','A10') AND count(summary->>'item')=count(*) AND
         min(summary->>'item')=max(summary->>'item') THEN
    jsonb_build_object('item',min((summary->>'item')::int))
    WHEN code='A09' AND count(summary->>'awards')=count(*) AND
         min(summary->>'awards')=max(summary->>'awards') THEN
    jsonb_build_object('awards',min(summary->>'awards')::jsonb)
    ELSE NULL END AS evidence`;

export async function standings(pool,{region,code='',cohort='',group='',offset=0}) {
  check(validRegion(region)&&(!group||/^[A-E]$/.test(group)&&(!code||code.startsWith(group)))&&(!code||/^[A-E][0-9]{2}$/.test(code))&&
    (!cohort||(code&&cohort.length<=180&&/^[0-9a-z./-]+$/.test(cohort)))&&integer(offset,0,20000),400);
  if(cohort) {
    const {rows}=await pool.query(
      'WITH scores AS (SELECT score,count(*)::int AS tied,'+evidence+' FROM kibo_rank.visible '+
      'WHERE region=$1 AND rule=$2 AND code=$3 AND cohort=$4 GROUP BY code,score) '+
      'SELECT abs(score)::float8 AS value,tied,evidence, sum(tied) OVER()::int AS n,'+
      '(1 + coalesce(sum(tied) OVER (ORDER BY score DESC ROWS BETWEEN UNBOUNDED PRECEDING AND 1 PRECEDING),0))::int AS rank '+
      'FROM scores ORDER BY score DESC LIMIT 41 OFFSET $5',[region,revision,code,cohort,offset]);
    return {v:3,region,rule:revision,code,cohort,items:rows.slice(0,40),more:rows.length>40};
  }
  // Compute totals first. Only inspect the leading score for the current
  // 41 groups rather than reading every participant's details for a page.
  const {rows}=await pool.query(
    'WITH leaders AS (SELECT code,cohort,max(score) AS high,min(score) AS low,count(*)::int AS n '+
    "FROM kibo_rank.visible WHERE region=$1 AND rule=$2 AND ($3='' OR code=$3) AND ($5='' OR left(code,1)=$5) "+
    'GROUP BY code,cohort ORDER BY code,cohort DESC LIMIT 41 OFFSET $4) '+
    'SELECT l.code,l.cohort,abs(high)::float8 AS best,abs(low)::float8 AS last,n,top.tied,top.evidence '+
    'FROM leaders l CROSS JOIN LATERAL (SELECT count(*)::int AS tied,'+evidence+' FROM kibo_rank.visible v '+
    'WHERE region=$1 AND rule=$2 AND v.code=l.code AND v.cohort=l.cohort AND score=l.high GROUP BY v.code) top '+
    'ORDER BY l.code,l.cohort DESC',[region,revision,code,offset,group]);
  return {v:3,region,rule:revision,items:rows.slice(0,40),more:rows.length>40};
}
