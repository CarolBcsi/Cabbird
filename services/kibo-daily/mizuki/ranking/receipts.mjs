import {execFile} from 'node:child_process';
import {createHash} from 'node:crypto';
import {isAbsolute} from 'node:path';

export class Refusal extends Error {
  constructor(status,code){super(code);this.status=status;}
}
export function check(ok,status=422,code='invalid') {
  if(!ok) throw new Refusal(status,code);
}
export function shape(obj,allowed) {
  check(obj&&typeof obj==='object'&&!Array.isArray(obj)&&
    Object.keys(obj).every(k=>allowed.includes(k)));
}
export const hash=(...chunks)=>{
  const h=createHash('sha256');
  for(const chunk of chunks)h.update(chunk);
  return h.digest();
};
export const regions=['cn','jp','global'];
export const validRegion=r=>regions.includes(r);
export const integer=(v,min=1,max=2147483647)=>Number.isSafeInteger(v)&&min<=v&&v<=max;

// Canonical bytes must be produced by precisely the same parser as v2.
// Pass no credentials to the subprocess, and put no player data in argv.
// A short FIFO holds bursts without starting another native parser. Limit
// both the queue count and the total bytes retained, and never grow the
// queue in response to large or stalled uploads.
export function verificationSlots(maxWait=2400){
  let active=0,bytes=0;
  const line=new Set();
  const enter=size=>new Promise((resolve,reject)=>{
    if(active<2){active++;resolve();return;}
    if(line.size>=8||bytes+size>4*1024*1024){
      reject(new Refusal(503,'verify-busy'));return;
    }
    const give=()=>{
      clearTimeout(timer);
      line.delete(give);bytes-=size;
      resolve();
    };
    const timer=setTimeout(()=>{
      line.delete(give);bytes-=size;
      reject(new Refusal(503,'verify-busy'));
    },maxWait);
    line.add(give);bytes+=size;
  });
  return async(size,work)=>{
    await enter(size);
    try{return await work();}
    finally{
      const next=line.values().next().value;
      if(next)next();else active--;
    }
  };
}

export function normalizer(binary) {
  if(!binary||!isAbsolute(binary))throw new Error('Absolute path to daily binary required');
  const slot=verificationSlots();
  const env=Object.fromEntries(['SystemRoot','PATH','Path','WINDIR','LD_LIBRARY_PATH'].filter(k=>process.env[k])
    .map(k=>[k,process.env[k]]));
  return async docs=>{
    const input=docs.map(d=>JSON.stringify(d.receipt)).join('\n')+'\n';
    const size=Buffer.byteLength(input);
    check(size<=2*1024*1024,413,'size');
    return slot(size,async()=>{
      const data=await new Promise((done,fail)=>{
        const child=execFile(binary,['--normalize-receipts'],{env,windowsHide:true,encoding:'utf8',
          timeout:12000,maxBuffer:4*1024*1024},(err,out)=>{
          if(err)fail(new Refusal(err.code===2?422:503,err.code===2?'invalid':'busy'));
          else done(out);
        });
        child.stdin.on('error',()=>{});child.stdin.end(input);
      });
      const rows=data.trim().split('\n').map(line=>JSON.parse(line));
      check(rows.length===docs.length);
      return rows;
    });
  };
}

// A token alone is not proof. Match the full canonical content AND
// revision under the region and day, in live, sealed or compacted storage.
// Only a matching, settled day may enter a leaderboard.
const accepted=String.raw`
WITH given AS (
 SELECT x.day::date AS d,x.token::uuid AS id,x.rev AS revision,decode(x.fingerprint,'hex') AS proof,x.idx
 FROM json_to_recordset($2::json) AS x(day text,token text,rev integer,fingerprint text,idx integer)
), hot AS (
 SELECT g.idx, s.revision=g.revision AND
   coalesce(s.receipt,sha256(uuid_send(s.token)||convert_to(s.payload,'UTF8')))=g.proof AS ok,
   s.changed OR s.awaiting_close AS pending
 FROM given g JOIN kibo_special.snapshots s ON s.game_day=g.d AND s.region=$1 AND s.token=g.id
 ORDER BY g.d,g.id FOR SHARE OF s
), cold AS (
 SELECT g.idx, c.revisions[p]=g.revision AND c.fingerprints[p]=g.proof AS ok,false AS pending
 FROM given g JOIN kibo_special.cold_receipts c ON c.game_day=g.d AND c.region=$1
   AND c.bucket=get_byte(sha256(uuid_send(g.id)),0)
 CROSS JOIN LATERAL (SELECT array_position(c.tokens,g.id) AS p) AS cursor
 WHERE p IS NOT NULL
)
SELECT * FROM hot UNION ALL SELECT * FROM cold ORDER BY idx`;

export async function inspect(receipts,region,normalize,project) {
  check(validRegion(region)&&Array.isArray(receipts)&&integer(receipts.length,1,60));
  for(const d of receipts) {
    shape(d,['receipt','draws','individuals','runs','memory']);
    check(d.receipt?.region===region && d.receipt?.v===2 && !('days' in d.receipt));
  }
  const rows=await normalize(receipts), seen=new Set();
  return rows.map(([area,day,token,rev,canonical],idx)=>{
    check(area===region && /^[a-f0-9]{32}$/.test(token) && integer(rev));
    const bytes=Buffer.from(token,'hex');
    const payload=JSON.parse(canonical);
    const {channel,facts}=project(day,Array.isArray(payload)?{rows:payload}:payload,receipts[idx]);
    const slot=day+'/'+channel;
    check(!seen.has(slot));seen.add(slot);
    return {idx,day,token,rev,fingerprint:hash(bytes,canonical).toString('hex'),channel,
      stamp:hash(region+'/'+day+'/',bytes),facts};
  });
}

export async function verify(db,region,claims) {
  const batch=claims.map(({idx,day,token,rev,fingerprint})=>({idx,day,token,rev,fingerprint}));
  const {rows}=await db.query(accepted,[region,JSON.stringify(batch)]);
  check(rows.length===batch.length && rows.every((x,i)=>x.idx===i&&x.ok),409,'receipt');
  check(rows.every(x=>!x.pending),425,'pending');
}
