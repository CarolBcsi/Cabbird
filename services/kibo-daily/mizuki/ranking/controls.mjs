import {readFile} from 'node:fs/promises';
import {join} from 'node:path';
import {check} from './receipts.mjs';

// Server-only, no network administration endpoint. An empty array resumes
// service. A torn or invalid live update keeps the last complete decision.
const groups={
  affinity:['B12','B14','B15','B16','C08','C09','C10','D07'],
  simulation:['A10','A13','A14','E06','E08'],
  panels:['E01','E02','E03','E06','E07','E08','E10','E11']
};
const known=new Set(['private','works','write','history','affinity','simulation','panels','catalog','cold']);
const source=/^source:(CN|JP|cnRoster|jpRoster|cnIndex|jpPosts|cnEvents|jpEvents|twTools|krTools|curve|post-\d{10,20})$/;
export function switches(list=[]){
  if(!Array.isArray(list)||list.length>160||list.some(v=>typeof v!=='string'||
     !known.has(v)&&!source.test(v)&&!/^board:[A-E]\d\d$/.test(v)))throw Error('Invalid pause list');
  const values=new Set(list);
  const hidden=[...new Set(list.flatMap(v=>groups[v]||(v.startsWith('board:')?[v.slice(6)]:[])))].sort();
  const any=(...ids)=>ids.some(c=>hidden.includes(c));
  return {hidden,any,off:k=>values.has(k),sources:list.filter(k=>source.test(k)),key:hidden.join(',')};
}
export function livePolicy(folder,env=process.env) {
  const fixed=(env.MIZUKI_PAUSE||'').split(',').map(k=>k.trim()).filter(Boolean);
  const initial=switches(fixed);
  let last=initial,until=0,reading;
  return async()=>{
    if(!folder||Date.now()<until)return last;
    if(!reading)reading=(async()=>{
      try{
        const buf=await readFile(join(folder,'pause.json'));
        if(buf.length>8192)throw Error('oversize');
        const value=JSON.parse(buf);
        if(!Array.isArray(value))throw Error('shape');
        last=switches([...fixed,...value]);
      }catch(e){
        if(e.code==='ENOENT')last=initial;
        else console.warn('ranking: invalid pause file, retained prior state');
      }finally{until=Date.now()+5000;reading=null;}
      return last;
    })();
    return reading;
  };
}
// Reserve space for the ordinary report receiver and its corrections.
// One size read per interval per process, coalesced across burst uploads.
// Read-only pages, deletion and revocation never wait on this check.
export function headroom(pool,metrics,env=process.env,clock=Date.now){
  const warn=Number(env.DB_WARN_MIB),limit=Number(env.KIBO_DB_LIMIT_MIB);
  const limits=[warn,limit*.85].filter(n=>Number.isFinite(n)&&n>0);
  if(!limits.length||!pool)return async()=>false;
  const budget=Math.floor(Math.min(...limits)*1048576);
  let below=false,until=0,reading;
  return async()=>{
    if(until>clock())return below;
    if(!reading)reading=(async()=>{
      try{
        const {rows:[r]}=await pool.query('SELECT pg_database_size(current_database()) AS used');
        const used=Number(r.used);
        if(!(used>0))throw Error('Invalid storage measurement');
        below=used>=budget;
        if(below)metrics?.record('storage');
        until=clock()+(used>.8*budget?5000:30000);
      }catch{
        below=true;
        metrics?.record('capacityUnknown');
        until=clock()+5000;
      }finally{reading=null;}
      return below;
    })();
    return reading;
  };
}
export function grows(action,data){
  return action==='upload'||action==='loadout'&&data.snapshot!==null||
    action==='portfolio'&&data.operation==='publish';
}

export function admission(policy,action,data){
  const deny=()=>check(false,503,'paused');
  if(action==='portfolio'&&['remove','list'].includes(data.operation))return;
  if(policy.any(data.code))deny();
  if(action==='review'&&data.operation!=='reject'&&(policy.off('private')||
      policy.off('works')&&data.operation==='showcase'))deny();
  if(policy.off('works')&&['showcase','portfolio'].includes(action))deny();
  if(policy.off('private')&&['mine','insights','goals','choose','reference','companions','code','exchange','authorization','portfolio'].includes(action))deny();
  if(policy.off('write')&&grows(action,data))deny();
  if(policy.off('panels')&&action==='loadout'&&data.snapshot!==null)deny();
  if(policy.off('history')&&['insights','reference','companions'].includes(action))deny();
}

// Aggregate only a fixed vocabulary. Neither a raw request path, query,
// cookie, client address, token, request text nor a team/actor id is logged.
const paths=new Set(['list','mine','insights','reference','companions','showcase','portfolio','upload','loadout','exchange','authorization']);
export function telemetry(log=console.info) {
  const counts=new Map(),events=new Map(),baseline=new Map();
  const record=(name,value=1)=>events.set(name,(events.get(name)||0)+value);
  return {
    begin(res,path){
      const action=path.slice('/v3/rank/'.length),label=paths.has(action)?action:'other';
      const since=performance.now();
      res.once('finish',()=>{
        const key=label+'/'+res.statusCode;
        const m=counts.get(key)||[0,0,0,0,0,0];
        const ms=Math.round(performance.now()-since);
        m[0]++;m[1]+=ms;m[2]=Math.max(m[2],ms);
        m[3]+=Number(res.getHeader('Content-Length')||0);
        if(ms>250)m[4]++;
        if(ms>1000)m[5]++;
        counts.set(key,m);
      });
    },
    record,
    // Only compare the same public distribution across editions. No
    // individual identity, URL or cohort is ever emitted in health logs.
    observe(page){
      if(!page.batchRef)return;
      for(const row of page.items){
        if(!row.code||!row.cohort||row.limited||row.n<20)continue;
        const key=[page.region,page.rule,row.code,row.cohort].join('|');
        const old=baseline.get(key);
        if(old?.ref===page.batchRef)continue;
        const fraction=row.tied/row.n;
        if(old&&(Math.abs(old.fraction-fraction)>.4||row.n<old.n/2))record('shift');
        if(baseline.size>=512)baseline.delete(baseline.keys().next().value);
        baseline.set(key,{ref:page.batchRef,n:row.n,fraction});
      }
    },
    async report(pool,cache){
      const routes=Object.fromEntries(counts),signals=Object.fromEntries(events);
      counts.clear();events.clear();
      const failures=Object.entries(routes).filter(([k])=>/\/5\d\d$/.test(k)).reduce((n,[,v])=>n+v[0],0);
      const total=Object.values(routes).reduce((n,v)=>n+v[0],0);
      const alarms=[];
      if(failures>=3&&failures/total>.02)alarms.push('availability');
      if(signals.replay>=20&&signals.replay*2>Math.max(1,signals.uploads))alarms.push('repeat');
      if(signals.unresolved)alarms.push('pool');
      if(signals.incomplete)alarms.push('evidence');
      if(signals.changed)alarms.push('edition');
      if(signals.shift)alarms.push('distribution');
      if(signals.storage||signals.capacityUnknown)alarms.push('storage');
      if(cache&&(!Date.parse(cache.checkedAt)||Date.now()-Date.parse(cache.checkedAt)>86400000||
        cache.errors?.some(k=>!Date.parse(cache.good?.[k])||Date.now()-Date.parse(cache.good[k])>86400000)))
        alarms.push('stale');
      if(pool){
        const {rows:[lag]}=await pool.query(`SELECT EXISTS(SELECT FROM kibo_rank.grade_queue WHERE queued_at<now()-interval '10 min')
          OR EXISTS(SELECT FROM kibo_rank.recalculate WHERE d<CURRENT_DATE-1 AND queued_at<now()-interval '10 min') AS delayed`);
        if(lag.delayed)alarms.push('backlog');
      }
      if(total||alarms.length)log('rank health',JSON.stringify({routes,signals,alarms,rss:process.memoryUsage().rss}));
      return {routes,signals,alarms};
    }
  };
}
