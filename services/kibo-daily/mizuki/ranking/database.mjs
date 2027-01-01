import {createHash} from 'node:crypto';
import {lastCivil} from './dates.mjs';
import {attachHistory,unpackClaims} from './history.mjs';
import pg from 'pg';
import {readFile} from 'node:fs/promises';
import {check} from './receipts.mjs';

export function databaseConfig(env=process.env) {
  const url=new URL(env.DATABASE_URL);
  if(!['postgres:','postgresql:'].includes(url.protocol)||!url.hostname||url.search||url.hash||
      !url.username||!/^\/[a-zA-Z0-9_-]+$/.test(url.pathname))throw new Error('Check ranking database settings');
  const local=['127.0.0.1','[::1]'].includes(url.hostname);
  const clear=local&&env.MIZUKI_LOCAL_DATABASE==='1';
  const ca=env.DATABASE_CA_PEM;
  return {
    host:url.hostname.replace(/^\[|\]$/g,''),port:Number(url.port||5432),user:decodeURIComponent(url.username),
    password:env.DATABASE_PASSWORD||decodeURIComponent(url.password),database:url.pathname.slice(1),
    max:Math.max(1,Math.min(10,Number(env.MIZUKI_DB_CONNECTIONS)||3)),
    idleTimeoutMillis:20000,connectionTimeoutMillis:4500,statement_timeout:12000,
    application_name:'daily-rank',ssl:clear?false:{rejectUnauthorized:true,...(ca?{ca}:{})}
  };
}
export async function database(env=process.env) {
  const options=databaseConfig(env);
  if(env.DATABASE_PASSWORD_FILE)options.password=(await readFile(env.DATABASE_PASSWORD_FILE,'utf8')).trim();
  if(!options.password)throw new Error('Missing database credential');
  if(options.ssl&&env.PGSSLROOTCERT) options.ssl.ca=await readFile(env.PGSSLROOTCERT,'utf8');
  const pool=new pg.Pool(options);
  pool.on('error',()=>console.warn('ranking connection closed'));
  const schema=await readFile(new URL('schema.sql',import.meta.url),'utf8');
  const derived=await readFile(new URL('derived.sql',import.meta.url),'utf8');
  try{
    await transaction(pool,async db=>{
      await db.query("SELECT pg_advisory_xact_lock(hashtext('daily-rank-schema-v1'))");
      const namespace=await db.query("SELECT nspowner = current_user::regrole AS owned FROM pg_namespace WHERE nspname='kibo_rank'");
      if(!namespace.rowCount)await db.query('CREATE SCHEMA kibo_rank');
      else if(!namespace.rows[0].owned)throw new Error('Unexpected ranking schema owner');
      await db.query(schema);
      await db.query(derived);
    });
  }catch(e){await pool.end();throw e;}
  await attachHistory(pool,env);
  return pool;
}
// Retry only a transaction that PostgreSQL explicitly aborted. A connection
// loss near COMMIT has an unknown outcome and must not replay an action.
export async function transaction(pool,work) {
  for(let attempt=0;;attempt++){
    try{return await attemptTransaction(pool,work);}
    catch(error){
      if(attempt>=2||!['40P01','40001'].includes(error.code))throw error;
      await new Promise(resolve=>setTimeout(resolve,(attempt+1)*20+Math.random()*30));
    }
  }
}
async function attemptTransaction(pool,work) {
  const db=await pool.connect();
  let release;
  try{
    await db.query('BEGIN');
    const result=await work(db);
    await db.query('COMMIT');
    return result;
  }catch(error){
    try{await db.query('ROLLBACK');}catch{release=true;}
    if(error.code==='23505')check(false,409,'conflict');
    throw error;
  }finally{db.release(release);}
}

// One profile plus one channel per date. A key from another device cannot
// take over a claim. Never merge different reports or downgrade a revision.
export async function putClaims(db,owner,region,claims) {
  const rows=claims.map(x=>({d:x.day,channel:x.channel,stamp:x.stamp.toString('hex'),revision:x.rev,facts:x.facts}));
  // The original V2 receipt is locked and the owner is serialized before
  // this statement. A lost acknowledgement can therefore return success
  // without rewriting the same JSONB or advancing its publication time.
  const {rows:[r]}=await db.query(`WITH input AS MATERIALIZED (
    SELECT d,channel,decode(stamp,'hex') AS stamp,revision,facts
    FROM jsonb_to_recordset($3::jsonb) AS s(d date,channel smallint,stamp text,revision int,facts jsonb)
  ), replay AS (
    SELECT count(*) FROM input s JOIN kibo_rank.claims c
      ON (c.owner,c.game_day,c.channel)=($1,s.d,s.channel)
      AND c.fresh AND (c.region,c.stamp,c.revision)=($2,s.stamp,s.revision)
      AND (c.facts=s.facts OR (c.facts ? 'bundle' AND c.facts->>'proof'=encode(sha256(convert_to(s.facts::text,'UTF8')),'hex')))
  ), changed AS (
    INSERT INTO kibo_rank.claims AS prior(owner,region,game_day,channel,stamp,revision,facts)
    SELECT $1,$2,d,channel,stamp,revision,facts FROM input ORDER BY d,channel
    ON CONFLICT(owner,game_day,channel) DO UPDATE
      SET revision=excluded.revision,facts=excluded.facts,fresh=true,packed=false
      WHERE excluded.stamp=prior.stamp AND (excluded.revision>prior.revision OR
        (NOT prior.fresh AND excluded.revision=prior.revision AND (excluded.facts=prior.facts OR
          (prior.facts ? 'bundle' AND prior.facts->>'proof'=encode(sha256(convert_to(excluded.facts::text,'UTF8')),'hex')))))
    RETURNING channel
  ) SELECT ((SELECT count FROM replay)+count(*))::int AS accepted,
    array_agg(DISTINCT channel) AS channels FROM changed`,
    [owner,region,JSON.stringify(rows)]);
  check(r.accepted===rows.length,409,'changed');
  return r.channels||[];
}
export async function readClaims(db,owner,channels=null) {
  return unpackClaims(db,(await db.query("SELECT game_day::text AS day,channel,facts FROM kibo_rank.claims "+
    "WHERE owner=$1 AND fresh AND ($2::smallint[] IS NULL OR channel=ANY($2)) ORDER BY game_day,channel",[owner,channels])).rows,owner);
}
// Seven catch boards share one denominator, date, owner, revision and
// publication. Store only their counters. Species rows and any future
// noncanonical projection stay independent. The visible view expands the
// same seven logical results for all existing readers.
const formCodes=['B03','B05','B06','B04','B07'];
export function foldDays(rows){
  const groups=new Map();
  for(const r of rows){
    if(!['B01','B08',...formCodes].includes(r.code))continue;
    const s=r.summary,d=s.day;
    if(!/^\d{4}-\d{2}-\d{2}$/.test(d)||r.cohort!==(r.code==='B08'?d+'/'+s.n:d))continue;
    const list=groups.get(d)||[];
    list.push(r);groups.set(d,list);
  }
  const skip=new Set(),replace=new Map();
  for(const list of groups.values()){
    if(list.length!==7)continue;
    const by=Object.fromEntries(list.map(r=>[r.code,r]));
    const first=by.B01,last=by.B08;
    if(!first||!last||!formCodes.every(k=>by[k]))continue;
    const {n,rare}=first.summary,types=last.summary.types;
    if(!Number.isSafeInteger(n)||n<1||n>1e9||!Number.isInteger(types)||types<0||types>rare||
      !Number.isInteger(rare)||rare<0||rare>n||list.some(r=>r.rule!==first.rule||r.summary.n!==n||
        r.summary.order!=='high'||r.summary.value!==Number(r.score)))continue;
    const forms=formCodes.map(k=>by[k].summary.amount);
    if(forms.some((v,i)=>{
      const s=by[formCodes[i]].summary;
      return !Number.isInteger(v)||v<0||v>n||v!==s.value||s.form!==i+1||s.share!==v/n||
        Object.keys(s).length!==7;
    })||rare!==forms.reduce((a,b)=>a+b,0)||first.summary.value!==rare||types!==last.summary.value||
       Object.keys(first.summary).length!==5||Object.keys(last.summary).length!==5)continue;
    replace.set(first,{...first,summary:{...first.summary,counts:[types,...forms]}});
    for(const row of list)if(row!==first)skip.add(row);
  }
  return rows.filter(r=>!skip.has(r)).map(r=>replace.get(r)||r);
}

export async function writeScores(db,owner,region,scored,groups=null) {
  check(scored.length<=20000,413,'size');
  const rows=foldDays(scored.map(({code,cohort,rule,score,summary})=>({code,cohort,rule,score,summary})));
  // Include vanished candidates in the same transaction as their replacements.
  // Grades and community calculations have independent, versioned queues.
  await db.query(`WITH fresh AS MATERIALIZED (
    SELECT * FROM jsonb_to_recordset($3::jsonb)
      AS source(code text,cohort text,rule text,score numeric,summary jsonb)
  ), stale AS (
    DELETE FROM kibo_rank.results AS p WHERE p.owner=$1
      AND ($4::text[] IS NULL OR left(p.code,1)=ANY($4))
      AND NOT EXISTS (SELECT 1 FROM fresh f WHERE (p.code,p.cohort)=(f.code,f.cohort))
  )
  INSERT INTO kibo_rank.results AS p(owner,region,code,cohort,rule,score,summary)
  SELECT $1,$2,code,cohort,rule,score,summary FROM fresh ORDER BY code,cohort
  ON CONFLICT(owner,code,cohort) DO UPDATE
    SET rule=excluded.rule,score=excluded.score,summary=excluded.summary
    WHERE (p.rule,p.score,p.summary) IS DISTINCT FROM (excluded.rule,excluded.score,excluded.summary)`,
    [owner,region,JSON.stringify(rows),groups]);
}

// Safe to include in a downloaded card. The token names a whole regional
// publication, never an account, a session or an individual receipt.
export async function edition(db,region,rule){
  const {rows:[row]}=await db.query(`SELECT sum(tick)::text AS tick,max(published) AS published,
    EXISTS (SELECT FROM kibo_rank.grade_queue WHERE region=$1) OR
    EXISTS (SELECT FROM kibo_rank.recalculate WHERE region=$1 AND d<=$2) OR
    EXISTS (SELECT FROM kibo_rank.members WHERE region=$1 AND dirty_channels<>0) AS pending
    FROM kibo_rank.editions WHERE region=$1`,[region,lastCivil(region)]);
  // No published results yet. A queue alone cannot date a snapshot.
  if(!row?.published)return row?.pending?{settling:true}:{};
  const asOf=row.published.toISOString();
  const version=createHash('sha256').update([region,rule,row.tick,asOf].join('/')).digest('hex').slice(0,12);
  return {batchRef:version,asOf,settling:row.pending};
}

export async function consistent(pool,work) {
  if(!pool.connect||pool.release)return work(pool);
  return transaction(pool,async db=>{
    await db.query('SET TRANSACTION ISOLATION LEVEL REPEATABLE READ, READ ONLY');
    return work(db);
  });
}
