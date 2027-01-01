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
  const {rowCount}=await db.query(
    "INSERT INTO kibo_rank.claims AS prior(owner,region,game_day,channel,stamp,revision,facts) "+
    "SELECT $1,$2,d,channel,decode(stamp,'hex'),revision,facts "+
    "FROM jsonb_to_recordset($3::jsonb) AS s(d date,channel smallint,stamp text,revision int,facts jsonb) "+
    "ORDER BY d,channel ON CONFLICT(owner,game_day,channel) DO UPDATE SET "+
    "revision=excluded.revision, facts=excluded.facts, fresh=true "+
    "WHERE excluded.stamp=prior.stamp AND (excluded.revision>prior.revision OR "+
    "(excluded.revision=prior.revision AND excluded.facts=prior.facts))",
    [owner,region,JSON.stringify(rows)]);
  check(rowCount===rows.length,409,'changed');
}
export async function readClaims(db,owner) {
  return (await db.query("SELECT game_day::text AS day,channel,facts FROM kibo_rank.claims "+
    "WHERE owner=$1 AND fresh ORDER BY game_day,channel",[owner])).rows;
}
export async function writeScores(db,owner,region,scored) {
  check(scored.length<=20000,413,'size');
  const rows=scored.map(({code,cohort,rule,score,summary})=>({code,cohort,rule,score,summary}));
  await db.query('DELETE FROM kibo_rank.results WHERE owner=$1',[owner]);
  if(rows.length)await db.query(
    "INSERT INTO kibo_rank.results(owner,region,code,cohort,rule,score,summary) "+
    "SELECT $1,$2,code,cohort,rule,score,summary FROM jsonb_to_recordset($3::jsonb) "+
    "AS source(code text,cohort text,rule text,score numeric,summary jsonb)",
    [owner,region,JSON.stringify(rows)]);
}
