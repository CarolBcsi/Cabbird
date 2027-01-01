import {check,hash,shape,validRegion} from './receipts.mjs';
import {transaction} from './database.mjs';

export const secret=x=>typeof x==='string'&&/^[0-9a-f]{64}$/.test(x);
export function identity(key,region) {
  check(validRegion(region)&&secret(key),401,'credential');
  return hash('member/'+region+'/',key);
}
export const retired=(key,region)=>hash('retired/'+region+'/',key);
export const ownerLock=async(db,owner)=>db.query('SELECT pg_advisory_xact_lock(873523,$1)',[owner.readInt32BE(0)]);
const lockKey=async(db,id)=>db.query('SELECT pg_advisory_xact_lock(873524,$1)',[id.readInt32BE(0)]);
const attached=async(db,d)=>(await db.query('SELECT owner,admitted FROM kibo_rank.devices WHERE device=$1',[d])).rows[0];
const active=async(db,digest)=>check(!(await db.query('SELECT 1 FROM kibo_rank.retired WHERE digest=$1',[digest])).rowCount,410,'retired');

// Resolve a device inside the same transaction as the mutation. Acquire
// the key lock before the member lock, then recheck any delegated access.
// This serializes a first upload against joining and all writes against
// unlinking. A read-only snapshot can never enroll a fresh credential.
export async function principal(db,key,region,write=false){
  const id=identity(key,region);
  if(write)await lockKey(db,id);
  const linked=await attached(db,id),owner=linked?.owner||id;
  if(write){
    await ownerLock(db,owner);
    if(linked)check((await attached(db,id))?.owner.equals(owner),410,'retired');
  }
  return owner;
}

export async function disconnect(db,owner,one=null){
  await db.query('WITH removed AS (DELETE FROM kibo_rank.devices WHERE owner=$1 AND ($2::bytea IS NULL OR device=$2) RETURNING stop) '+
    'INSERT INTO kibo_rank.retired SELECT stop FROM removed ON CONFLICT DO NOTHING',[owner,one]);
  if(!one)await db.query('DELETE FROM kibo_rank.admissions WHERE owner=$1',[owner]);
  await db.query('DELETE FROM kibo_rank.sessions WHERE owner=$1',[owner]);
}

// This endpoint only accepts the native bearer flow. The client derives
// the admission proof locally, bound to the current verified character.
// Neither a browser code nor a public player number can grant a device.
export async function devices(pool,key,doc){
  const {region,operation,proof}=doc;
  const id=identity(key,region),stop=retired(key,region);
  const pairing=['offer','accept'].includes(operation);
  check(pairing||['unlink','leave','cancel'].includes(operation));
  shape(doc,pairing?['region','operation','proof']:['region','operation']);
  if(pairing)check(secret(proof));
  const digest=pairing?hash('admit/'+region+'/',proof):null;
  return transaction(pool,async db=>{
    if(operation==='accept'){
      await lockKey(db,id);
      await active(db,stop);
      const linked=await attached(db,id);
      if(linked){
        await ownerLock(db,linked.owner);
        check((await attached(db,id))?.admitted.equals(digest),409,'changed');
        return {region,status:'linked'};
      }
      // Only a new installation can join. Never merge existing owners
      // based on a nickname, screenshot, day or coinciding receipts.
      check(!(await db.query('SELECT 1 FROM kibo_rank.members WHERE owner=$1',[id])).rowCount,409,'changed');
      const q=await db.query('SELECT owner FROM kibo_rank.admissions WHERE digest=$1 AND expiry>clock_timestamp()',[digest]);
      check(q.rowCount===1,401,'expired');
      const {owner}=q.rows[0];
      await ownerLock(db,owner);
      check((await db.query('DELETE FROM kibo_rank.admissions WHERE owner=$1 AND digest=$2 AND expiry>clock_timestamp()',[owner,digest])).rowCount===1,401,'expired');
      await db.query('INSERT INTO kibo_rank.devices(device,owner,stop,admitted) VALUES ($1,$2,$3,$4)',[id,owner,stop,digest]);
      return {region,status:'linked'};
    }
    if(operation==='leave'){
      await lockKey(db,id);
      const link=await attached(db,id);
      if(link){
        await ownerLock(db,link.owner);
        if(await attached(db,id))await disconnect(db,link.owner,id);
      }
      check(!(await db.query('SELECT 1 FROM kibo_rank.members WHERE owner=$1',[id])).rowCount,403,'denied');
      // Repeating leave after losing the response is harmless. Refuse
      // arbitrary credentials so unknown installs cannot grow retired.
      if(!link)check((await db.query('SELECT 1 FROM kibo_rank.retired WHERE digest=$1',[stop])).rowCount,401,'credential');
      return {region,status:'left'};
    }
    const owner=await principal(db,key,region,true);
    check(owner.equals(id),403,'denied');
    check((await db.query('SELECT 1 FROM kibo_rank.members WHERE owner=$1 AND region=$2 FOR UPDATE',[id,region])).rowCount,401,'credential');
    if(operation==='unlink'){
      await disconnect(db,id);
      return {region,status:'unlinked'};
    }
    if(operation==='cancel'){
      await db.query('DELETE FROM kibo_rank.admissions WHERE owner=$1',[id]);
      return {region,status:'cancelled'};
    }
    await db.query('DELETE FROM kibo_rank.admissions WHERE expiry<=now()');
    await db.query("INSERT INTO kibo_rank.admissions(owner,digest,expiry) VALUES ($1,$2,clock_timestamp()+interval '10 minutes') "+
      "ON CONFLICT (owner) DO UPDATE SET digest=excluded.digest,expiry=excluded.expiry",[id,digest]);
    return {region,status:'offered',seconds:600};
  });
}
