import {check,validRegion,integer} from './receipts.mjs';
import {edition,consistent} from './database.mjs';
import {narrowing} from './filters.mjs';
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

// An exact E03/E11 key contains multiple equipment, companion and skill
// fields. It is an owner-only comparison, never a public filter or URL.
// The public part ends after the development stage and measured attribute.
// Small character groups keep their count, without a reconstructible stat.
import {groupDepth,restricted,publicScope} from './catalog.mjs';
export {publicScope};
import {limited} from './criteria.mjs';
// Generate SQL only from fixed schema constants in the same module that
// creates public links. Aggregates never receive a user-supplied SQL key.
const prefix=depth=>`array_to_string((string_to_array(cohort,'/'))[1:${depth}],'/')`;
const dimension='CASE code '+Object.entries(groupDepth).map(([code,depth])=>{
  const scope=code==='E10'?`concat_ws('/',${prefix(depth)},nullif(split_part(cohort,'/',11),''))`:prefix(depth);
  return `WHEN '${code}' THEN ${scope}`;
}).join(' ')+' ELSE cohort END';


export async function standings(pool,scope,hidden=[]){
  return consistent(pool,async db=>{
    if(hidden.includes(scope.code))return {v:3,region:scope.region,rule:revision,paused:true,items:[],more:false};
    const result=await groups(db,scope,hidden);
    return Object.assign(result,await edition(db,scope.region,revision));
  });
}
async function groups(pool,{region,code='',cohort='',group='',offset=0,...filters},hidden) {
  check(validRegion(region)&&(!group||/^[A-E]$/.test(group)&&(!code||code.startsWith(group)))&&(!code||/^[A-E][0-9]{2}$/.test(code))&&
    (!cohort||(code&&cohort.length<=180&&/^[0-9a-z./-]+$/.test(cohort)))&&integer(offset,0,20000),400);
  if(cohort) {
    cohort=publicScope(code,cohort);
    const response={v:3,region,rule:revision,code,cohort,items:[],more:false};
    if(restricted(code)){
      if(offset===0){
        const {rows:[{n}]}=await pool.query(
          'SELECT count(distinct owner)::int AS n FROM kibo_rank.visible WHERE region=$1 AND rule=$2 AND code=$3 AND '+
          (code==='E10'&&cohort.split('/').length===groupDepth.E10?prefix(groupDepth.E10):dimension)+'=$4',[region,revision,code,cohort]);
        if(n)response.items.push({n,limited:true});
      }
      return response;
    }
    const {rows}=await pool.query(
      'WITH scores AS (SELECT score,count(*)::int AS tied,'+evidence+' FROM kibo_rank.visible '+
      'WHERE region=$1 AND rule=$2 AND code=$3 AND cohort=$4 GROUP BY code,score) '+
      'SELECT abs(score)::float8 AS value,tied,evidence, sum(tied) OVER()::int AS n,'+
      '(1 + coalesce(sum(tied) OVER (ORDER BY score DESC ROWS BETWEEN UNBOUNDED PRECEDING AND 1 PRECEDING),0))::int AS rank '+
      'FROM scores ORDER BY score DESC LIMIT 41 OFFSET $5',[region,revision,code,cohort,offset]);
    if(rows.length&&limited(code,rows[0].n)){
      if(offset===0)response.items.push({n:rows[0].n,limited:true});
      return response;
    }
    return {...response,items:rows.slice(0,40),more:rows.length>40};
  }
  // Compute totals first. Only inspect the leading score for the current
  // 41 groups rather than reading every participant's details for a page.
  const params=[region,revision,code,offset,group,hidden];
  const where=narrowing(filters,group||code[0],code,params);
  const {rows}=await pool.query(
    'WITH leaders AS (SELECT code,'+dimension+' AS cohort,max(score) AS high,min(score) AS low,count(distinct owner)::int AS n '+
    "FROM kibo_rank.visible WHERE region=$1 AND rule=$2 AND ($3='' OR code=$3) AND ($5='' OR left(code,1)=$5) AND NOT (code=ANY($6::text[])) "+where+' '+
    'GROUP BY 1,2 ORDER BY code,cohort DESC LIMIT 41 OFFSET $4) '+
    'SELECT l.code,l.cohort,abs(high)::float8 AS best,abs(low)::float8 AS last,n,top.tied,top.evidence '+
    'FROM leaders l LEFT JOIN LATERAL (SELECT count(*)::int AS tied,'+evidence+' FROM kibo_rank.visible v '+
    'WHERE region=$1 AND rule=$2 AND v.code=l.code AND v.cohort=l.cohort AND score=l.high GROUP BY v.code) top ON true '+
    'ORDER BY l.code,l.cohort DESC',params);
  return {v:3,region,rule:revision,items:rows.slice(0,40).map(row=>limited(row.code,row.n)?
    {code:row.code,cohort:row.cohort,n:row.n,limited:true}:row),more:rows.length>40};
}
