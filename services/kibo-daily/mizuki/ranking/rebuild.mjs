import {transaction} from './database.mjs';
import {hash} from './receipts.mjs';
import {peerBoards} from './peers.mjs';
import {revision} from './measure.mjs';

import {lastCivil} from './dates.mjs';
export {lastCivil} from './dates.mjs';

export function projection(region,calendar,rules) {
  const meta=calendar?.events?.filter(e=>e.region===region).map(e=>[e.version,e.conflict]);
  return hash(JSON.stringify([revision,region,meta,calendar?.curve?.approved,
    rules.revision,lastCivil(region)])).toString('hex');
}

export async function recalculate(pool,region,rules,budget=1) {
  // Take a generation number, not a lock on the hot scheduling row. If
  // the source has changed meanwhile, leave its replacement queued.
  return transaction(pool,async db=>{
    const {rows}=await db.query(
      'SELECT d::text AS day,generation FROM kibo_rank.recalculate WHERE region=$1 AND d<=$2::date '+
      'ORDER BY queued_at,d LIMIT $3',[region,lastCivil(region),budget]);
    let updates=0;
    for(const {day,generation} of rows) {
      const guard=await db.query("SELECT pg_try_advisory_xact_lock(873524,hashtext($1)) AS ready",[region+day]);
      if(!guard.rows[0].ready)continue;
      const people=new Map();
      const get=owner=>{
        let line=people.get(owner);
        if(!line){line={key:owner,pets:[],memory:[]};people.set(owner,line);}
        return line;
      };
      const data=await db.query(
        "SELECT encode(owner,'hex') AS key,channel,facts FROM kibo_rank.claims "+
        "WHERE region=$1 AND fresh AND ((game_day=$2::date AND channel=0) OR "+
        "(channel=2 AND game_day BETWEEN $2::date-1 AND $2::date))",[region,day]);
      for(const {key,channel,facts} of data.rows) {
        if(channel===0)get(key).pets=facts.pets;
        else for(const part of facts.rewards)if(part.day===day)get(key).memory.push(part);
      }
      const ballots=await db.query(
        "SELECT encode(t.owner,'hex') AS key,t.item FROM kibo_rank.targets AS t "+
        "JOIN kibo_rank.members AS m USING(owner) WHERE m.region=$1 AND t.d=$2 AND t.kind='B'",[region,day]);
      for(const row of ballots.rows)get(row.key).favorite=row.item;
      const winners=peerBoards(day,[...people.values()],rules);
      const lock=await db.query('DELETE FROM kibo_rank.recalculate WHERE region=$1 AND d=$2 AND generation=$3',
        [region,day,generation]);
      if(!lock.rowCount)continue;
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
      updates++;
    }
    return updates;
  });
}

export async function queueProfileDays(db,owner,region) {
  await db.query('INSERT INTO kibo_rank.recalculate(region,d,generation) '+
    "SELECT $1,d,nextval('kibo_rank.generation') FROM ("+
    ' SELECT DISTINCT game_day+s AS d FROM kibo_rank.claims '+
    ' CROSS JOIN LATERAL generate_series(0,CASE WHEN channel=2 THEN 1 ELSE 0 END) s '+
    ' WHERE region=$1 AND owner=$2 AND channel IN (0,2) AND fresh) AS affected ORDER BY d '+
    'ON CONFLICT(region,d) DO UPDATE SET generation=excluded.generation',[region,owner]);
}
