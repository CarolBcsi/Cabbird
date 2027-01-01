import {check} from './receipts.mjs';
import {revision} from './measure.mjs';
import {transaction} from './database.mjs';
import {addGrades,histogram,summarizeGrades} from './ordinal.mjs';

// A replayed receipt or unrelated equipment change must not schedule work.
export async function storeGrades(db,owner,region,groups){
  check(groups.length<=20000,413,'size');
  await db.query(`WITH updated AS MATERIALIZED (
    SELECT * FROM jsonb_to_recordset($3::jsonb) AS x(code text,cohort text,candidates jsonb)
  ), stale AS (
    DELETE FROM kibo_rank.grade_sets g WHERE g.owner=$1 AND NOT EXISTS (
      SELECT 1 FROM updated u WHERE (u.code,u.cohort)=(g.code,g.cohort))
  )
  INSERT INTO kibo_rank.grade_sets AS g(owner,region,code,cohort,rule,candidates)
    SELECT $1,$2,code,cohort,$4,candidates FROM updated ORDER BY code,cohort
  ON CONFLICT(owner,code,cohort) DO UPDATE SET rule=excluded.rule,candidates=excluded.candidates,summary=NULL,score=NULL
    WHERE g.rule<>excluded.rule OR g.candidates<>excluded.candidates`,
    [owner,region,JSON.stringify(groups),revision]);
}

// Compute the peer histogram once per changed group. Keyset pagination
// bounds memory even for very popular species. Writer locks are never waited on
// while publishing another owner. Concurrent writes invalidate
// the generation; never publish a partial or mixed group.
async function rebuildOne(db,region,{code,cohort,generation}){
  const params=[region,code,cohort,revision];
  const guard=await db.query('SELECT pg_try_advisory_xact_lock(873525,hashtext($1)) AS ready',[region+'/'+code+'/'+cohort]);
  if(!guard.rows[0].ready)return 0;
  const hist=histogram();
  const scan=async(visitor,locking=false)=>{
    let after=Buffer.alloc(0),count=0;
    for(;;){
      const {rows}=await db.query(`SELECT owner,candidates FROM kibo_rank.grade_sets
        WHERE region=$1 AND code=$2 AND cohort=$3 AND rule=$4 AND owner>$5 ORDER BY owner LIMIT 128${locking?' FOR NO KEY UPDATE NOWAIT':''}`,[...params,after]);
      if(!rows.length)break;
      count+=rows.length;
      await visitor(rows);
      if(rows.length<128)break;
      after=rows.at(-1).owner;
    }
    return count;
  };
  const count=await scan(rows=>{
    for(const {candidates} of rows)for(const sample of candidates)addGrades(hist,sample.axes);
  });
  // A concurrent updater owns a row before queuing its generation. Skip
  // that generation, and let the next maintenance turn finish the work.
  const mark=await db.query(`DELETE FROM kibo_rank.grade_queue WHERE ctid IN (
    SELECT ctid FROM kibo_rank.grade_queue WHERE region=$1 AND code=$2 AND cohort=$3 AND generation=$4
    FOR UPDATE SKIP LOCKED)`,[region,code,cohort,generation]);
  if(!mark.rowCount)return 0;
  if(!count){
    await db.query('DELETE FROM kibo_rank.grade_distributions WHERE region=$1 AND code=$2 AND cohort=$3',params.slice(0,3));
    return 1;
  }
  await db.query(`INSERT INTO kibo_rank.grade_distributions(region,code,cohort,rule,bins)
    VALUES($1,$2,$3,$4,$5) ON CONFLICT(region,code,cohort) DO UPDATE SET bins=excluded.bins,rule=excluded.rule`,
    [...params,JSON.stringify(hist)]);
  await scan(async rows=>{
    const batch=rows.map(({owner,candidates})=>{
      const {summary,score}=summarizeGrades(code,cohort,candidates,hist);
      return {k:owner.toString('hex'),summary,score};
    });
    await db.query(`UPDATE kibo_rank.grade_sets g SET summary=s.summary,score=s.score
      FROM jsonb_to_recordset($5::jsonb) AS s(k text,summary jsonb,score numeric)
      WHERE g.owner=decode(s.k,'hex') AND g.region=$1 AND g.code=$2 AND g.cohort=$3 AND g.rule=$4
      AND (g.score,g.summary) IS DISTINCT FROM (s.score,s.summary)`,[...params,JSON.stringify(batch)]);
  },true);
  return 1;
}
export async function refreshGrades(pool,region,limit){
  const {rows}=await pool.query(`SELECT code,cohort,generation FROM kibo_rank.grade_queue
    WHERE region=$1 ORDER BY queued_at,code,cohort LIMIT $2`,[region,limit]);
  let changed=0;
  for(const row of rows){
    try{changed+=await transaction(pool,db=>rebuildOne(db,region,row));}
    catch(e){if(e.code!=='55P03')throw e;} // Active writer, retry from the intact queue.
  }
  return changed;
}
