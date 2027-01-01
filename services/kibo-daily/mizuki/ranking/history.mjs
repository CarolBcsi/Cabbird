// Large, settled contributions are immutable per-owner blocks. Small ones
// stay in the database. No keys, sessions, local instance ids, receipts or
// player names enter the disk archive. The database keeps a compact recovery
// frame so losing a volume never makes an old contribution unreadable.
import {createHash} from 'node:crypto';
import {join} from 'node:path';
import {promisify} from 'node:util';
import {constants,zstdCompress,zstdDecompress} from 'node:zlib';
import {openArchive} from './archive-store.mjs';

const pack=promisify(zstdCompress),unpack=promisify(zstdDecompress);
const max=4*1024*1024;
const digest=b=>createHash('sha256').update(b).digest();
const historic=new WeakMap();
const valid=x=>{if(!x)throw Error('Incomplete ranking history');};
const compressed=raw=>pack(raw,{params:{[constants.ZSTD_c_compressionLevel]:5}});
const expand=data=>unpack(data,{maxOutputLength:max,params:{[constants.ZSTD_d_windowLogMax]:22}});
const lookup=async (db,owner,id)=>{
  const {rows:[p]}=await db.query('SELECT secret,checksum FROM kibo_rank.history_parts WHERE owner=$1 AND id=$2',[owner,id]);
  valid(p);
  const disk=historic.get(db);
  if(disk)try{
    const bytes=await disk.read({id,key:p.secret.toString('base64url')});
    if(digest(bytes).equals(p.checksum))return bytes;
  }catch{/* The compact database frame is independently verified below. */}
  const {rows:[copy]}=await db.query('SELECT recovery FROM kibo_rank.history_parts WHERE owner=$1 AND id=$2',[owner,id]);
  valid(copy);
  const bytes=await expand(copy.recovery);
  valid(digest(bytes).equals(p.checksum));
  return bytes;
};
export async function unpackClaims(db,rows,owner){
  // A peer recalculation can cover many profiles. Bound the decoded block cache.
  const packets=new Map();
  for(const row of rows){
    const id=row.facts?.bundle;
    if(!id)continue;
    const who=owner||row.owner;
    valid(who?.length===32&&/^[0-9a-f]{32}$/.test(id));
    let data=packets.get(id);
    if(!data){
      const bytes=await lookup(db,who,id);
      data={who,entries:JSON.parse(bytes.toString('utf8'))};
      if(packets.size>=3)packets.delete(packets.keys().next().value);
      packets.set(id,data);
    }
    const raw=data.entries[row.day+'/'+row.channel];
    valid(who.equals(data.who)&&typeof raw==='string'&&digest(raw).toString('hex')===row.facts.proof);
    row.facts=JSON.parse(raw);
  }
  return rows;
}

export async function attachHistory(pool,env=process.env){
  // Only the managed service supplies this directory after the persistence
  // probe succeeds. Local tests supply a separate temporary volume.
  if(!env.KIBO_VOLUME_PATH || env.KIBO_READ_ONLY==='1'||env.MIZUKI_PREVIEW==='1')return;
  try{
    const store=await openArchive(join(env.KIBO_VOLUME_PATH,'rank-history-v1'));
    historic.set(pool,store);
    pool.on('acquire',db=>historic.set(db,store));
  }catch{console.warn('History disk unavailable; keeping database records');}
}
export async function closeHistory(pool){await historic.get(pool)?.close();}
const candidate=`
  SELECT m.owner,p.d::text FROM kibo_rank.members m
  JOIN (SELECT owner,game_day AS d FROM kibo_rank.claims
        WHERE fresh AND NOT packed AND game_day < current_date-31
        ORDER BY game_day,owner LIMIT 64) p USING(owner)
  ORDER BY p.d,m.owner LIMIT 1 FOR UPDATE OF m SKIP LOCKED`;

export async function packHistory(db,store=historic.get(db)){
  if(!store)return 0;
  const {rows:[first]}=await db.query(candidate);
  if(!first)return 0;
  const {owner,d}=first;
  const {rows}=await db.query(`
    WITH sizes AS (
      SELECT game_day,channel,sum(octet_length(facts::text)+24) OVER(ORDER BY game_day,channel) AS total
      FROM kibo_rank.claims
      WHERE owner=$1 AND fresh AND NOT packed AND game_day BETWEEN $2::date AND $2::date+30
        AND game_day < current_date-31)
    SELECT c.game_day::text AS day,c.channel,pg_column_size(c.facts) AS bytes,c.facts::text AS raw
    FROM kibo_rank.claims c JOIN sizes s USING(game_day,channel)
    WHERE c.owner=$1 AND (s.total<=3500000 OR c.game_day=$2::date)
    ORDER BY c.game_day,c.channel FOR UPDATE OF c`,[owner,d]);
  if(!rows.length)return 0;
  const block={},keys=[],proofs=[],sizes=[];
  let used=0;
  for(const row of rows){
    const key=row.day+'/'+row.channel;
    const size=Buffer.byteLength(JSON.stringify(row.raw))+key.length+6;
    if(size+used>max-2)break;
    keys.push(key);proofs.push(digest(row.raw).toString('hex'));sizes.push(row.bytes);
    block[key]=row.raw;used+=size;
  }
  const raw=Buffer.from(JSON.stringify(block));
  const recovery=keys.length&&raw.length>=4096?await compressed(raw):null;
  let handle;
  if(recovery && recovery.length+keys.length*146+600 < sizes.reduce((a,b)=>a+b,0)*0.85){
    // The old rows stay intact if any step fails. A block left behind by
    // an interrupted transaction is unreferenced and lapses after a grace period.
    valid((await expand(recovery)).equals(raw));
    handle=await store.put(raw);
    await db.query('INSERT INTO kibo_rank.history_parts(id,owner,secret,checksum,recovery) VALUES($1,$2,$3,$4,$5)',
      [handle.id,owner,Buffer.from(handle.key,'base64url'),digest(raw),recovery]);
  }
  if(!keys.length){keys.push(rows[0].day+'/'+rows[0].channel);proofs.push(null);}
  const saved=await db.query(`UPDATE kibo_rank.claims AS c SET packed=true,
    facts=CASE WHEN $2::text IS NULL THEN c.facts ELSE jsonb_build_object('bundle',$2::text,'proof',t.proof) END
    FROM unnest($3::text[],$4::text[]) AS t(ref,proof) WHERE c.owner=$1 AND c.fresh AND NOT c.packed
      AND c.game_day::text||'/'||c.channel=t.ref
      AND ($2::text IS NULL OR sha256(convert_to(c.facts::text,'UTF8'))=decode(t.proof,'hex'))`,
    [owner,handle?.id||null,keys,proofs]);
  valid(saved.rowCount===keys.length);
  return keys.length;
}


// Retire disk blocks only after the database commit is acknowledged. Losing
// the DB handle revokes access even if removal must wait for a later sweep.
export async function prepareErasure(db,owner){
  const store=historic.get(db);
  if(!store)return;
  const {rows}=await db.query('SELECT id,secret FROM kibo_rank.history_parts WHERE owner=$1',[owner]);
  return async()=>{
    for(const {id,secret} of rows){
      try{await store.remove({id,key:secret.toString('base64url')});}
      catch{/* Retain the grace-period sweeper as a fallback. */}
      finally{secret.fill(0);}
    }
  };
}

// For a planned downgrade only. Call within an offline transaction with the
// current schema installed, after stopping writers. Reconstruct from proven
// bytes (including numeric precision) instead of recalculating dates or scores.
export async function expandProfile(db,owner){
  const locked=await db.query('SELECT owner FROM kibo_rank.members WHERE owner=$1 FOR UPDATE',[owner]);
  valid(locked.rowCount===1);
  const {rows:[{previous}]}=await db.query("SELECT current_setting('kibo_rank.restore',true) AS previous");
  await db.query("SET LOCAL kibo_rank.restore='checked'");
  const {rows:blocks}=await db.query('SELECT id FROM kibo_rank.history_parts WHERE owner=$1',[owner]);
  for(const {id} of blocks){
    const data=await lookup(db,owner,id);
    await db.query(`UPDATE kibo_rank.claims c SET packed=false,facts=p.value::jsonb
      FROM jsonb_each_text($3::jsonb) p
      WHERE c.owner=$1 AND c.facts->>'bundle'=$2 AND c.game_day::text||'/'||c.channel=p.key
        AND sha256(convert_to(p.value,'UTF8'))=decode(c.facts->>'proof','hex')`,[owner,id,data.toString('utf8')]);
  }
  valid(!(await db.query("SELECT FROM kibo_rank.claims WHERE owner=$1 AND facts ? 'bundle'",[owner])).rowCount);
  await db.query('UPDATE kibo_rank.claims SET packed=false WHERE owner=$1 AND packed',[owner]);
  const {rowCount:days}=await db.query("SELECT FROM kibo_rank.results WHERE owner=$1 AND code='B01' AND summary ? 'counts'",[owner]);
  if(days){
    const insert=await db.query(`INSERT INTO kibo_rank.results(owner,region,code,cohort,rule,score,summary)
      SELECT v.owner,v.region,v.code,v.cohort,v.rule,v.score,v.summary
      FROM kibo_rank.visible v JOIN kibo_rank.results t ON t.owner=v.owner AND t.region=v.region
      AND t.code='B01' AND t.summary ? 'counts'
      AND v.cohort=CASE WHEN v.code='B08' THEN t.cohort||'/'||(t.summary->>'n') ELSE t.cohort END
      WHERE v.owner=$1 AND v.code IN ('B03','B04','B05','B06','B07','B08')`,[owner]);
    valid(insert.rowCount===6*days);
    await db.query("UPDATE kibo_rank.results SET summary=summary-'counts' WHERE owner=$1 AND code='B01' AND summary ? 'counts'",[owner]);
  }
  await db.query("SELECT set_config('kibo_rank.restore',$1,true)",[previous||'']);
}

const maintenance=`
  WITH retired AS (
    DELETE FROM kibo_rank.sessions WHERE ctid IN (
      SELECT ctid FROM kibo_rank.sessions WHERE expiry<=now() ORDER BY expiry LIMIT 256 FOR UPDATE SKIP LOCKED)
  ), unused AS (
    DELETE FROM kibo_rank.admissions WHERE ctid IN (
      SELECT ctid FROM kibo_rank.admissions WHERE expiry<=now() ORDER BY expiry LIMIT 256 FOR UPDATE SKIP LOCKED)
  ), cards AS (
    DELETE FROM kibo_rank.showcase WHERE ctid IN (
      SELECT ctid FROM kibo_rank.showcase WHERE expiry<=now() ORDER BY expiry LIMIT 128 FOR UPDATE SKIP LOCKED)
  )
  DELETE FROM kibo_rank.history_parts WHERE id IN (
    SELECT h.id FROM kibo_rank.history_parts h WHERE NOT EXISTS (
      SELECT FROM kibo_rank.claims c WHERE c.facts ? 'bundle' AND c.facts->>'bundle'=h.id)
    LIMIT 64 FOR UPDATE OF h SKIP LOCKED)`;

// Cooperative, bounded background work. Never wait behind foreground requests.
// Unreferenced files have a grace period even following a failed transaction.
const busy=new WeakSet();
export async function maintainHistory(pool,transaction,clean=true,archive=true){
  if(busy.has(pool)||pool.waitingCount)return;
  busy.add(pool);
  try{
    const store=historic.get(pool);
    if(clean){
      await pool.query(maintenance);
      if(store)await store.sweep(async ids=>new Set((await pool.query(
        'SELECT id FROM kibo_rank.history_parts WHERE id=ANY($1::text[])',[ids])).rows.map(r=>r.id)));
    }
    if(store&&archive){
      for(let i=0;i<4&&!pool.waitingCount;i++)if(!await transaction(pool,packHistory))break;
    }
  }finally{busy.delete(pool);}
}
