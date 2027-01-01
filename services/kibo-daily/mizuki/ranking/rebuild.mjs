import {transaction} from './database.mjs';
import {unpackClaims} from './history.mjs';
import {hash} from './receipts.mjs';
import {peerBoards} from './peers.mjs';
import {revision} from './measure.mjs';

import {lastCivil} from './dates.mjs';
export {lastCivil} from './dates.mjs';

export function projection(region,calendar,rules) {
  const approved=new Set(calendar?.curve?.approved||[]);
  const meta=calendar?.events?.filter(e=>e.region===region).map(e=>[e.version,e.conflict,approved.has(e.version),
    e.targets?.high,e.targets?.group,e.guaranteed]).sort();
  const civil=lastCivil(region);
  // Keep the four input families separate. Midnight can settle a draw
  // and an opening but it cannot change a pet's original qualifications.
  const ref=rules.versions||{};
  return [[ref.pet||rules.revision,'catch-counts-1'],[meta,calendar?.curve?.version,civil],
    [ref.memory||rules.revision,civil],[ref.hero||rules.revision,'partner-choice-1']].map((data,index)=>
    hash(JSON.stringify(['receipt-details-3',revision,region,index,data])).toString('hex').slice(0,16)).join('.');
}

export function affected(before,after,extra=[],dirty=0) {
  const previous=before?.split('.')||[],expected=after.split('.');
  if(previous.length!==4||expected.length!==4)return null;
  const channels=expected.flatMap((token,i)=>token!==previous[i]||extra.includes(i)||(dirty&(1<<i))?[i]:[]);
  return channels.length===4?null:channels;
}

export async function recalculate(pool,region,rules,budget=1,recentOnly=false) {
  // The queue is ordered by age. Uploads touch the same dates in calendar
  // order. Never carry queue-row locks to the next date (a lock inversion
  // with a multi-day upload). Commit a whole day's replacements atomically.
  const {rows}=await pool.query(
    'SELECT d::text AS day,generation FROM kibo_rank.recalculate WHERE region=$1 AND d<=$2::date '+
    'AND (NOT $4::boolean OR d>=$2::date-1) ORDER BY queued_at,d LIMIT $3',[region,lastCivil(region),budget,recentOnly]);
  let updates=0;
  for(const {day,generation} of rows) {
    updates+=await transaction(pool,async db=>{
      const guard=await db.query("SELECT pg_try_advisory_xact_lock(873524,hashtext($1)) AS ready",[region+day]);
      if(!guard.rows[0].ready)return 0;
      const people=new Map();
      const get=owner=>{
        let line=people.get(owner);
        if(!line){line={key:owner,pets:[],memory:[]};people.set(owner,line);}
        return line;
      };
      const data=await db.query(
        "SELECT encode(owner,'hex') AS key,owner,game_day::text AS day,channel,facts FROM kibo_rank.claims "+
        "WHERE region=$1 AND fresh AND ((game_day=$2::date AND channel=0) OR "+
        "(channel=2 AND game_day BETWEEN $2::date-1 AND $2::date))",[region,day]);
      await unpackClaims(db,data.rows);
      for(const {key,channel,facts} of data.rows) {
        if(channel===0)get(key).pets=facts.pets;
        else for(const part of facts.rewards)if(part.day===day)get(key).memory.push(part);
      }
      const ballots=await db.query(
        "SELECT encode(t.owner,'hex') AS key,t.item FROM kibo_rank.targets AS t "+
        "JOIN kibo_rank.members AS m USING(owner) WHERE m.region=$1 AND t.d=$2 AND t.kind='B'",[region,day]);
      for(const row of ballots.rows)get(row.key).favorite=row.item;
      const winners=peerBoards(day,[...people.values()],rules);
      // New evidence can arrive while the score is being computed. Skip a
      // writer's uncommitted version and leave newer generations queued.
      const lock=await db.query('DELETE FROM kibo_rank.recalculate WHERE ctid IN ('+
        'SELECT ctid FROM kibo_rank.recalculate WHERE region=$1 AND d=$2 AND generation=$3 FOR UPDATE SKIP LOCKED)',
        [region,day,generation]);
      if(!lock.rowCount)return 0;
      await db.query('DELETE FROM kibo_rank.comparisons WHERE region=$1 AND d=$2',[region,day]);
      let batch=[];
      const flush=async()=>{
        if(!batch.length)return;
        await db.query(
          "INSERT INTO kibo_rank.comparisons(region,owner,d,code,cohort,rule,score,summary) "+
          "SELECT $1,decode(k,'hex'),$2,code,cohort,rule,score,summary FROM jsonb_to_recordset($3::jsonb) "+
          "AS x(k text,code text,cohort text,rule text,score numeric,summary jsonb)",[region,day,JSON.stringify(batch)]);
        batch=[];
      };
      for(const [k,items] of winners)for(const row of items) {
        batch.push({k,...row});
        if(batch.length>=500)await flush();
      }
      await flush();
      return 1;
    });
  }
  return updates;
}

export async function queueProfileDays(db,owner,region) {
  await db.query('INSERT INTO kibo_rank.recalculate(region,d,generation) '+
    "SELECT $1,d,nextval('kibo_rank.generation') FROM ("+
    ' SELECT DISTINCT game_day+s AS d FROM kibo_rank.claims '+
    ' CROSS JOIN LATERAL generate_series(0,CASE WHEN channel=2 THEN 1 ELSE 0 END) s '+
    ' WHERE region=$1 AND owner=$2 AND channel IN (0,2) AND fresh) AS affected ORDER BY d '+
    'ON CONFLICT(region,d) DO UPDATE SET generation=excluded.generation',[region,owner]);
}
