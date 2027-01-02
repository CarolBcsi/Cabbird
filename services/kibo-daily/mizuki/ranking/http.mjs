import {gzipSync,inflateSync} from 'node:zlib';
import {createHash} from 'node:crypto';
import {clientPeer,trustedOrigin} from '../transport.mjs';
import {Refusal,check,shape} from './receipts.mjs';
import {standings} from './public.mjs';

const maxBody=2*1024*1024;
const cookies='__Host-daily-rank';
const privateHeaders={'Content-Type':'application/json; charset=utf-8','X-Content-Type-Options':'nosniff',
  'Cache-Control':'private, no-store','Referrer-Policy':'no-referrer','Cross-Origin-Resource-Policy':'same-origin',
  'Content-Security-Policy':"default-src 'none'; frame-ancestors 'none'"};
const cookie=(token,lifetime)=>cookies+'='+token+'; Path=/; Secure; HttpOnly; SameSite=Strict; Max-Age='+lifetime;

export function rateFence(capacity=8192) {
  const buckets=new Map();
  return (peer,group,max)=>{
    const key=group+'/'+peer, mark=Date.now();
    let budget=buckets.get(key);
    if(!budget||mark>=budget.until){
      if(buckets.size>=capacity)for(const [k,v] of buckets)if(mark>=v.until)buckets.delete(k);
      check(buckets.size<capacity,429,'retry');
      budget={until:mark+60000,used:0};buckets.set(key,budget);
    }
    check(++budget.used<=max,429,'retry');
  };
}
async function read(req,large=false) {
  const limit=large?maxBody:4096;
  check(/^application\/json(?:\s*;\s*charset=utf-8)?$/i.test(req.headers['content-type']||''),415,'type');
  const enc=req.headers['content-encoding']||'identity';
  check(enc==='identity'||(large&&enc==='deflate'),415,'type');
  check(Number(req.headers['content-length']||0)<=limit,413,'size');
  const chunks=[];let total=0;
  for await(const chunk of req) {
    total+=chunk.length;check(total<=limit,413,'size');
    chunks.push(chunk);
  }
  try{
    const data=Buffer.concat(chunks);
    const raw=enc==='deflate'?inflateSync(data,{maxOutputLength:limit}):data;
    return JSON.parse(new TextDecoder('utf-8',{fatal:true}).decode(raw));
  }catch{throw new Refusal(400,'json');}
}
function result(req,res,status,value,extra={},isPublic=false) {
  const payload=Buffer.from(JSON.stringify(value));
  const headers={...privateHeaders,...extra,'Vary':'Accept-Encoding'};
  if(isPublic) {
    headers['Cache-Control']='public, max-age=0, must-revalidate';
    headers.ETag='W/"'+createHash('sha256').update(payload).digest('base64url')+'"';
    if(req.headers['if-none-match']===headers.ETag)return res.writeHead(304,headers).end();
  }
  const gzip=payload.length>1024 && /(?:^|,\s*)gzip(?:,|$)/.test(req.headers['accept-encoding']||'');
  if(gzip)headers['Content-Encoding']='gzip';
  const body=gzip?gzipSync(payload,{level:4}):payload;
  res.setHeader('Content-Length',body.length);
  res.writeHead(status,headers).end(req.method==='HEAD'?undefined:body);
}
import {filterKeys,filtersOf} from './filters.mjs';
export function queryScope(search){
  const allow=['region','code','cohort','offset','group',...filterKeys];
  for(const n of search.keys())check(allow.includes(n)&&search.getAll(n).length===1,400,'query');
  const obj=Object.fromEntries(search);
  if(obj.offset!==undefined){check(/^\d{1,5}$/.test(obj.offset),400,'query');obj.offset=Number(obj.offset);}
  if(filterKeys.some(k=>k in obj)){
    check(!obj.cohort&&filterKeys.every(k=>!(k in obj)||obj[k]),400,'query');
    filtersOf(obj,obj.group||obj.code?.[0],obj.code);
  }
  return obj;
}
import {admission,grows,switches,telemetry} from './controls.mjs';
import {showcase} from './showcase.mjs';
export function api(service,hops,siteOrigin,changed=()=>{},pluginPage=page=>page,policy=()=>switches(),metrics=telemetry(),lowSpace=null) {
  const invalidate=()=>{cache.clear();changed();};
  const limit=rateFence(),cache=new Map();
  const local=siteOrigin.startsWith('http://127.0.0.1:');
  if(!local&&!/^https:\/\//.test(siteOrigin))throw new Error('Production requires HTTPS');
  if(new URL(siteOrigin).origin!==siteOrigin)throw new Error('Invalid public origin');
  const handle=async (req,res,url)=>{
    // Keep each request on one projection, preserving quotas across updates.
    const app=typeof service==='function'?service():service;
    metrics.begin(res,url.pathname);
    const ok=(value,extra)=>result(req,res,200,value,extra);
    try{
      const peer=clientPeer(req,hops);
      const path=url.pathname,active=await policy();
      if(path==='/v3/rank/list') {
        check(['GET','HEAD'].includes(req.method),405,'method');
        limit(peer,'list',180);
        const scope=queryScope(url.searchParams);
        const key=(app.rules?.revision||'')+active.key+JSON.stringify(scope);
        let item=cache.get(key);
        if(!item||Date.now()>=item.until){
          metrics.record('miss');
          if(cache.size>=128)cache.delete(cache.keys().next().value);
          item={value:standings(app.pool,scope,active.hidden),until:Date.now()+15000};
          cache.set(key,item);
        }else metrics.record('hit');
        try{
          const view=await item.value;
          if(!item.observed){metrics.observe?.(view);item.observed=true;}
          if(cache.get(key)!==item)check(false,425,'changed');
          return result(req,res,200,view,{},true);
        }catch(e){if(cache.get(key)===item)cache.delete(key);throw e;}
      }
      check(!url.search&&req.method==='POST',405,'method');
      const action=path.slice('/v3/rank/'.length);
      for(const n of ['authorization','origin','cookie','content-encoding','content-type'])
        check(!(req.headersDistinct[n]?.length>1),400);
      const credential=req.headers.authorization;
      const native=typeof credential==='string';
      if(native) {
        check(!req.headers.origin&&!req.headers['sec-fetch-site']&&!req.headers.cookie&&
          /^Bearer [0-9a-f]{64}$/.test(credential),403,'origin');
      }else{
        check(trustedOrigin(req,siteOrigin)&&req.headers['x-daily-rank']==='3'&&
          (!req.headers['sec-fetch-site']||req.headers['sec-fetch-site']==='same-origin'),403,'origin');
      }
      if(!native&&action==='showcase')limit(peer,'gallery',60);
      else if(!native&&action==='authorization')limit(peer,'authorization',150);
      else limit(peer,'private',100);
      if(action==='exchange')limit(peer,'exchange',10);
      if(action==='upload')limit(peer,'upload',30);
      const data=await read(req,native&&action==='upload');
      check(data!==null&&typeof data==='object'&&!Array.isArray(data),400,'json');
      admission(active,action,data);
      if(lowSpace&&grows(action,data))check(!await lowSpace(),503,'storage');
      const key=native?credential.slice(7):undefined;
      const session=(req.headers.cookie||'').split(/;\s*/).find(v=>v.startsWith(cookies+'='))?.slice(cookies.length+1);
      if(native&&action==='dismiss'){
        check(Object.keys(data).length===0,400,'shape');
        return ok(await app.dismiss(key));
      }
      if(!native&&action==='exchange'){
        shape(data,['code']);
        const {token,...pending}=await app.exchange(data.code);
        return ok(pending,{'Set-Cookie':cookie(token,pending.seconds+1800)});
      }
      if(!native&&action==='authorization'){
        shape(data,['form']);
        const {token,...reply}=await app.authorization(session,data.form);
        return ok(reply,token?{'Set-Cookie':cookie(token,reply.seconds)}:{});
      }
      if(native&&action==='review'){
        limit(peer,'review',24);
        return ok(await app.review(key,data));
      }
      if(!native&&action==='logout'){
        shape(data,[]);await app.logout(session);
        return ok({status:'revoked'},{'Set-Cookie':cookie('',0)});
      }
      if(!native&&(action==='goals'||action==='choose')){
        const {form,...choice}=data;
        if(action==='goals')shape(choice,[]);
        return ok(await app.goals(session,action==='choose'?choice:null,form));
      }
      if(!native&&action==='insights'){
        limit(peer,'insights',20);
        const view=await app.insights(session,data,active);
        if(view.observations.draws.some(x=>x.status==='schedule'))metrics.record('unresolved');
        if(view.observations.draws.some(x=>x.status==='rarity'))metrics.record('incomplete');
        return ok(view);
      }
      if(!native&&action==='companions'){
        limit(peer,'companions',24);
        return ok(await app.companions(session,data));
      }
      if(!native&&action==='showcase')return ok(await showcase(app.pool,data,active.hidden));
      if(!native&&action==='portfolio'){
        limit(peer,'portfolio',48);
        return ok(await app.portfolio(session,data));
      }
      if(!native&&action==='reference')return ok(await app.reference(session,data));
      if(action==='mine'){
        shape(data,native?['region','code','offset','compact','lang','sheets']:['code','offset','overview']);
        if(data.sheets!==undefined)check(native&&data.sheets===1&&data.lang!==undefined,400,'sheets');
        if(data.lang!==undefined)check(native&&data.compact===true&&
          ['zh-CN','zh-TW','ja-JP','en-US'].includes(data.lang),400,'lang');
        const page=await app.mine({...data,key,session},active);
        if(page.observations?.draws?.some(x=>x.status==='schedule'))metrics.record('unresolved');
        if(page.observations?.draws?.some(x=>x.status==='rarity'))metrics.record('incomplete');
        return ok(data.lang?await pluginPage(page,data.lang,data.sheets===1):page);
      }
      check(native,403,'denied');
      if(action==='upload') {
        metrics.record('uploads');
        let replay=false;
        const receipt=await app.upload(key,data,{record(name){
          metrics.record(name);
          if(name==='replay')replay=true;
        }});
        if(!replay)invalidate();
        return ok(receipt);
      }
      if(action==='loadout'){
        limit(peer,'loadout',20);
        const receipt=await app.loadout(key,data);
        if(receipt.subject!=='companion')invalidate();
        return ok(receipt);
      }
      if(action==='devices'){
        limit(peer,'devices',10);
        return ok(await app.devices(key,data));
      }
      shape(data,['region']);
      if(action==='code')return ok(await app.issue(key,data.region));
      if(action==='forget'||action==='revoke'){
        const receipt=await app.revoke(key,data.region,action==='forget');
        invalidate();return ok(receipt);
      }
      throw new Refusal(404,'route');
    }catch(e){
      if(res.destroyed||req.aborted)return;
      const status=e instanceof Refusal?e.status:503;
      if(status===409||status===425)metrics.record('changed');
      if(!(e instanceof Refusal))console.warn('ranking service unavailable',e.code||e.name);
      return result(req,res,status,{error:e instanceof Refusal?e.message:'busy'},
        status===429||status===425||status===503?{'Retry-After':e.message==='storage'?'900':status===425?'10':status===503&&e.message==='verify-busy'?'3':'60'}:{});
    }
  };
  handle.invalidate=invalidate;
  return handle;
}
