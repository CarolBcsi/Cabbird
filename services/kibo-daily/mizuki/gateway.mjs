import {createServer,request} from 'node:http';
import {readFile,readdir,stat,rename,writeFile} from 'node:fs/promises';
import {createReadStream} from 'node:fs';
import {fileURLToPath} from 'node:url';
import {resolve,sep,extname} from 'node:path';
import {pipeline} from 'node:stream/promises';
import {createHash} from 'node:crypto';
import {gzipSync,brotliCompress,gzip,constants} from 'node:zlib';
import {promisify} from 'node:util';
import {watchCatalog} from './catalog.mjs';
import {syncLoop} from './sync-loop.mjs';
import {rankPage,rankScope} from './ranking/view.mjs';
import {Refusal,normalizer} from './ranking/receipts.mjs';
import {lastCivil} from './ranking/dates.mjs';
import {nativeDisplay} from './ranking/native-display.mjs';
import {openingCache} from './ranking/openings.mjs';
import {livePolicy,telemetry,headroom} from './ranking/controls.mjs';
import {Rankings} from './ranking/service.mjs';
import {database,transaction} from './ranking/database.mjs';
import {maintainHistory,closeHistory} from './ranking/history.mjs';
import {api} from './ranking/http.mjs';
import {publicCalendar,regions} from './pools.mjs';
import {withSeedTargets} from './pool-members.mjs';
import {pageBudget} from '../deploy/traffic.mjs';
import {clientPeer,wireAdvisories,fromRelay} from './transport.mjs';
import {prepareTemplate, render, renderHome} from './render.mjs';

const ui=fileURLToPath(new URL('dist/',import.meta.url));
const types={'.mjs':'text/javascript','.css':'text/css','.woff2':'font/woff2','.png':'image/png',
 '.gif':'image/gif','.svg':'image/svg+xml','.webp':'image/webp','.avif':'image/avif','.jpeg':'image/jpeg',
 '.jpg':'image/jpeg','.ico':'image/x-icon','.xml':'application/xml','.json':'application/json',
 '.txt':'text/plain','.js':'text/javascript','.wasm':'application/wasm','.html':'text/html','.mp4':'video/mp4'};
const publicRoutes=new Set(['/','/draws','/wild','/memory','/hatch','/news','/notices','/atlas']);
const calculators=new Set(['/atlas/placement','/atlas/trade','/atlas/drawlog']);
const policy=[
 "default-src 'self'", "base-uri 'self'", "frame-ancestors 'none'", "object-src 'none'",
 "form-action 'self'", "connect-src 'self'", "font-src 'self' data:",
 "img-src 'self' https: data: blob:", "media-src 'self' https: blob:",
 "style-src 'self' 'unsafe-inline'", "script-src 'self' 'unsafe-inline' 'wasm-unsafe-eval'",
 "worker-src 'self' blob:", "frame-src https://www.youtube-nocookie.com https://player.bilibili.com"
].join('; ');

function send(res,status,msg='') {
  if (res.headersSent) return res.destroy();
  res.writeHead(status,{'Cache-Control':'private, no-store','Content-Type':'text/plain; charset=utf-8'}).end(msg);
}

// Only immutable build outputs and public game files can enter this
// small cache. Keep user-specific API responses and forms out of it.
const encoders={br:promisify(brotliCompress),gzip:promisify(gzip)};
const encodings=new Map();
const compressible=new Set(['.mjs','.js','.css','.json','.svg','.xml','.txt','.wasm']);
function accepts(req,codec) {
  return (req.headers['accept-encoding']||'').toLowerCase().split(',').some(part=>{
    const [name,rate]=part.trim().split(/\s*;\s*q\s*=\s*/);
    return name===codec&&(rate===undefined||Number(rate)>0);
  });
}
function encode(bytes,codec) {
  return encoders[codec](bytes,codec==='br'?{params:{[constants.BROTLI_PARAM_QUALITY]:4}}:{level:5});
}
async function compact(dest,meta,codec) {
  const key=[dest,meta.size,meta.mtimeMs,codec].join('|');
  if(encodings.has(key))return encodings.get(key);
  // Keep at most 32 files up to 768 KiB, including in-flight requests.
  if(encodings.size>=32)encodings.delete(encodings.keys().next().value);
  const encoded=readFile(dest).then(buf=>encode(buf,codec));
  encodings.set(key,encoded);
  try{return await encoded;}
  catch(error){if(encodings.get(key)===encoded)encodings.delete(key);throw error;}
}

// Five published projections are keyed by object identity. A successful swap
// releases the previous generation, including its encoded representations.
// A file's validator must change when its projection code or locale changes.
const published=new WeakMap();
async function referenceFile(req,res,value){
  let entry=published.get(value);
  if(!entry){
    const bytes=Buffer.from(JSON.stringify(value));
    entry={bytes,tag:'W/"'+createHash('sha256').update(bytes).digest('base64url')+'"',formats:{}};
    published.set(value,entry);
  }
  const headers={'Content-Type':'application/json; charset=utf-8','Cache-Control':'public, max-age=300',
    'X-Content-Type-Options':'nosniff','Vary':'Accept-Encoding',ETag:entry.tag};
  if(req.headers['if-none-match']===entry.tag)return res.writeHead(304,headers).end();
  let body=entry.bytes;
  const codec=body.length>1024&&['br','gzip'].find(key=>accepts(req,key));
  if(codec){
    const task=entry.formats[codec]??=encode(body,codec);
    try{body=await task;}
    catch(e){if(entry.formats[codec]===task)delete entry.formats[codec];throw e;}
    headers['Content-Encoding']=codec;
  }
  headers['Content-Length']=body.length;
  res.writeHead(200,headers).end(req.method==='HEAD'?undefined:body);
}

function html(req,res,body,control) {
  const bytes=Buffer.from(body);
  const headers={'Content-Type':'text/html; charset=utf-8','Cache-Control':control,'Vary':'Accept-Encoding',
    'Content-Security-Policy':policy,'Referrer-Policy':'no-referrer','X-Content-Type-Options':'nosniff'};
  if (!control.includes('private')&&!control.includes('no-store')) {
    headers.ETag='W/"'+createHash('sha256').update(bytes).digest('base64url')+'"';
    if (req.headers['if-none-match']===headers.ETag) return res.writeHead(304,headers).end();
  }
  if (req.method==='HEAD') return res.writeHead(200,headers).end();
  const gzip=bytes.length>1024 && accepts(req,'gzip');
  if (gzip) headers['Content-Encoding']='gzip';
  res.writeHead(200,headers).end(gzip?gzipSync(bytes,{level:4}):bytes);
}

async function assets(req,res,folder,path) {
  // Only built files are public. Never expose the checkout or cache directory.
  let part;
  try {part=decodeURIComponent(path);} catch {return false;}
  if (/[\u0000-\u001f\\:]/.test(part)||part.split('/').some(p=>p.startsWith('.'))) return false;
  let dest=resolve(folder,'.'+part);
  if (dest!==folder && !dest.startsWith(resolve(folder)+sep)) return false;
  let meta=await stat(dest).catch(()=>null);
  if (meta?.isDirectory()) {
    dest=resolve(dest,'index.html');
    meta=await stat(dest).catch(()=>null);
  }
  if (!meta?.isFile()) return false;
  const ext=extname(dest).toLowerCase();
  if (ext==='.html') {
    html(req,res,prepareTemplate(await readFile(dest,'utf8'),true).replace(/<template id="daily-components"[^>]*>[\s\S]*?<\/template>/,''),'public, max-age=60');
  } else {
    const headers={'Content-Type':types[ext]||'application/octet-stream','Content-Length':meta.size,
      'X-Content-Type-Options':'nosniff','Cache-Control':path.startsWith('/_astro/')?'public, max-age=31536000, immutable':'public, max-age=600'};
    if(compressible.has(ext)&&meta.size>1024&&meta.size<=768*1024){
      headers.Vary='Accept-Encoding';
      const codec=['br','gzip'].find(key=>accepts(req,key));
      if(codec){
        const encoded=await compact(dest,meta,codec);
        headers['Content-Encoding']=codec;
        headers['Content-Length']=encoded.length;
        res.writeHead(200,headers).end(req.method==='HEAD'?undefined:encoded);
        return true;
      }
    }
    res.writeHead(200,headers);
    if(req.method==='HEAD') res.end();
    else await pipeline(createReadStream(dest),res);
  }
  return true;
}

async function backend(req,res,port,hops,translate,publication) {
  // No incoming host, authentication, cookies or proxy headers are forwarded.
  const headers={};
  for (const key of ['content-length','content-type','content-encoding','accept','user-agent','if-modified-since','sec-fetch-site']) {
    if(req.headers[key]!=null) headers[key]=req.headers[key];
  }
  if (!translate) for(const key of ['accept-encoding','if-none-match']) if(req.headers[key]!=null) headers[key]=req.headers[key];
  const peer=clientPeer(req,hops);
  if (peer) headers['x-forwarded-for']=peer;
  const reply=await new Promise((accept,reject)=>{
    const call=request({hostname:'127.0.0.1',port,path:publication||req.url,method:req.method,headers,agent:false},accept);
    call.on('error',reject);
    call.setTimeout(req.url.startsWith('/v2/advisory/live')?180000:60000,()=>call.destroy());
    res.once('close',()=>call.destroy());
    req.pipe(call);
  });
  if (res.destroyed) {reply.destroy();return;}
  if (translate && reply.statusCode===200 && /^text\/html\b/.test(reply.headers['content-type']||'')) {
    let size=0;
    const chunks=[];
    for await(const data of reply) {
      if ((size+=data.length)>12*1024*1024) throw new Error('Page too large');
      chunks.push(data);
    }
    const cc=req.method==='POST'?'private, no-store':reply.headers['cache-control']||'no-store';
    html(req,res,translate(Buffer.concat(chunks).toString('utf8')),cc);
  } else {
    const safe={...reply.headers};
    for (const key of ['transfer-encoding','keep-alive','connection','set-cookie']) delete safe[key];
    if(publication){
      safe['content-type']='text/plain; charset=utf-8';
      safe['content-security-policy']="sandbox; default-src 'none'";
      safe['x-content-type-options']='nosniff';
    }
    res.writeHead(reply.statusCode,safe);
    await pipeline(reply,res);
  }
}

async function archiveFor(path,syncDir){
  const built=JSON.parse(await readFile(resolve(path,'game/films.json'),'utf8').catch(()=>'{}'));
  if(!syncDir)return built;
  const file=resolve(syncDir,'official-films.json');
  const prior=JSON.parse(await readFile(file,'utf8').catch(error=>{
    if(error.code!=='ENOENT')throw error;
    return '{}';
  }));
  const published={};
  for(const code of regions){
    const seen=new Set();
    const keep=[...(built[code]||[]),...(prior[code]||[])];
    published[code]=keep.filter(row=>{
      if(!row?.id||seen.has(row.id))return false;
      seen.add(row.id);return true;
    }).slice(0,128);
  }
  if(JSON.stringify(prior)!==JSON.stringify(published)){
    await writeFile(file+'.tmp',JSON.stringify(published),{mode:0o600});
    await rename(file+'.tmp',file);
  }
  return published;
}

export async function createSite({theme,port,fixture,hops=0,calendarFile,rankConfig,syncDir,catalogFile}) {
  if (!Number.isInteger(hops)||hops<0||hops>8) throw new RangeError('Invalid trusted proxy count');
  if (!Number.isInteger(port)||port<1||port>65535) throw new RangeError('Invalid backend port');
  const path=resolve(theme);
  const films=await archiveFor(path,syncDir).catch(()=>{
    console.warn('Keeping the published film archive');
    return archiveFor(path);
  });
  const portraits=new Set((await readdir(resolve(path,'game/portraits')).catch(()=>[]))
    .filter(name=>/^\d+\.webp$/.test(name)).map(name=>name.slice(0,-5)));
  const sheetBook=JSON.parse(await readFile(resolve(path,'game/sheets.json'),'utf8').catch(error=>{
    if(error.code==='ENOENT')return '{}';
    throw error;
  }));
  const art=JSON.parse(await readFile(resolve(path,'game/art.json'),'utf8').catch(()=>'{}'));
  const localArt=raw=>raw.replace(/(\bsrc=")(https:\/\/[^"\s]+)"/g,(whole,before,url)=>Object.hasOwn(art,url)?before+art[url]+'"':whole);
  const [standard,home]=await Promise.all(['about/index.html','index.html'].map(file=>readFile(resolve(path,file),'utf8').then(prepareTemplate)));
  if (!standard.includes('蓝源日报') || !home.includes('post-list-container')) throw new Error('Check the Mizuki build');
  const policy=livePolicy(syncDir),metrics=telemetry();
  const seed=syncDir?await readFile(new URL('calendar.json',import.meta.url),'utf8').then(JSON.parse).catch(()=>null):null;
  let cached,readAfter=0;
  async function calendar(region) {
    if (!calendarFile||!regions.includes(region)) return;
    const now=Date.now();
    if (now>=readAfter) {
      readAfter=now+5000;
      try {
        const next=JSON.parse(await readFile(calendarFile,'utf8'));
        for(const r of regions) publicCalendar(next,r,now);
        const stamp=Date.parse(next.checkedAt),known=Date.parse(cached?.checkedAt);
        if(cached&&(Number.isFinite(known)&&!(stamp>=known)||stamp>now+60000))
          throw Error('Calendar revision outside publication window');
        cached=withSeedTargets(next,seed,now,(await policy()).sources);
      } catch {readAfter=now+30000;}
    }
    if (!cached) return;
    const stale=!cached.checkedAt || now-Date.parse(cached.checkedAt)>86400000 ||
      cached.errors?.some(s=>s.toLowerCase().startsWith(region)||region==='cn'&&s.startsWith('post-')||
        (region==='global'?/^(tw|kr)Tools$/:/^(cn|jp)Roster$/).test(s));
    const lastClosed=lastCivil(region,now);
    return {...publicCalendar(cached,region,now),stale,checked:cached.checkedAt,lastClosed};
  }
  await calendar('jp');
  const references=JSON.parse(await readFile(resolve(path,'game/rulebook.json'),'utf8').catch(error=>{
    if(error.code==='ENOENT')return '{}';
    throw error;
  }));
  const builtStages=JSON.parse(await readFile(resolve(path,'game/encounters.json'),'utf8').catch(()=>'{}'));
  const builtNames=new Map();
  const namesFor=async lang=>{
    if(catalog?.names[lang])return catalog.names[lang];
    if(!builtNames.has(lang))builtNames.set(lang,readFile(resolve(path,'game/names-'+lang+'.json'),'utf8').then(JSON.parse).catch(()=>({})));
    return builtNames.get(lang);
  };
  const normalize=rankConfig?normalizer(rankConfig.binary):null;
  const rankings=rules=>rankConfig?new Rankings(rankConfig.pool,normalize,
    async()=>{await calendar('jp');return cached;},rules):null;
  let rank=rankings(references),catalog;
  const stopCatalog=syncDir&&catalogFile?await watchCatalog({
    dir:syncDir,source:catalogFile,theme:path,policy,
    publish(data){
      if(rank&&rank.rules.revision!==data.rules.revision)rank=rankings(data.rules);
      catalog=data;
    }
  }):null;
  const firsts=openingCache(rankConfig?.pool);
  const pluginPage=async(page,lang,sheets)=>nativeDisplay(page,lang,await namesFor(lang),
    catalog?.encounters||builtStages,await calendar(page.region),sheets,sheetBook);
  const lowSpace=headroom(rankConfig?.pool,metrics);
  const ranking=rank?api(()=>rank,hops,rankConfig.origin,firsts.clear,pluginPage,policy,metrics,lowSpace):null;
  const admit=pageBudget();
  const readOnly=process.env.MIZUKI_PREVIEW==='1'||process.env.KIBO_READ_ONLY==='1';
  const server=createServer(async(req,res)=>{
    try {
      if (!/^\/(?!\/)/.test(req.url)||req.url.includes('\\')) return send(res,400);
      if (req.url.length>8192) return send(res,414);
      for (const field of ['content-type','content-encoding','sec-fetch-site'])
        if (req.headersDistinct[field]?.length>1) return send(res,400);
      const url=new URL(req.url,'http://localhost');
      const route=url.pathname;
      const read=req.method==='GET'||req.method==='HEAD';
      if(/^[0-9a-f]{40}$/.test(process.env.KIBO_REVISION||''))res.setHeader('X-Kibo-Revision',process.env.KIBO_REVISION);
      res.setHeader('X-Kibo-Mode',readOnly?'read-only':'live');
      if(hops>0&&read&&!fromRelay(req,hops)&&!admit(req,res,route))return;
      // Until transfer verification has finished, preserve a single writer.
      if(readOnly && /^\/v[123]\//.test(route) && !read)
        return send(res,503,'数据迁移核验中，请保留本地记录并稍后重试。');
      if(['/anime','/ai-tools','/skills'].includes(route.replace(/\/(?:index\.html)?$/,'')))return send(res,404,'页面不存在');
      const isForm=req.method==='POST' && calculators.has(route);
      // The publisher needs the original (pre-theme) public feed for its
      // independent cross-check against /v2/stats. No passthrough path,
      // cookies, arbitrary queries or executable HTML on this endpoint.
      const edition=/^\/v3\/edition\/(jp|cn|global)\/(news|draws)$/.exec(route);
      if(read&&edition&&!url.search){
        const [_,region,section]=edition;
        return await backend(req,res,port,hops,null,
          '/'+section+'?region='+region+'&period=7&lang=zh-CN');
      }
      if (route.startsWith('/v3/rank/')) {
        if(!ranking)return send(res,503,'查榜服务尚未就绪');
        return await ranking(req,res,url);
      }
      if (route==='/rank'&&read) {
        try{
          const scope=rankScope(url.searchParams);
          const labels=await namesFor(scope.lang);
          const body=await rankPage(standard,scope,rank?.pool,await calendar(scope.region),labels,(catalog?.rules||references).recipes,catalog?.encounters||builtStages,(await policy()).hidden,(catalog?.rules||references).rotations,portraits);
          return html(req,res,body,'private, no-store');
        }catch(error){
          if(error instanceof Refusal)return send(res,400,'请检查排行条件。');
          throw error;
        }
      }
      if (read && route==='/v3/pools') {
        const region=url.searchParams.get('region');
        if (url.searchParams.size!==1 || !regions.includes(region)) return send(res,400);
        const info=await calendar(region);
        if (!info) return send(res,503);
        const body=JSON.stringify(info);
        const headers={'Content-Type':'application/json; charset=utf-8','Cache-Control':'public, max-age=60',
          'X-Content-Type-Options':'nosniff',ETag:'W/"'+createHash('sha256').update(body).digest('base64url')+'"'};
        if (req.headers['if-none-match']===headers.ETag) return res.writeHead(304,headers).end();
        return res.writeHead(200,headers).end(req.method==='HEAD'?undefined:body);
      }
      if ((publicRoutes.has(route) && read)||isForm) {
        const info=route==='/'||route==='/draws'?await calendar(url.searchParams.get('region')||'jp'):undefined;
        if(route==='/draws'&&info&&rank){
          const locale=['zh-CN','zh-TW','ja-JP'].find(v=>v===url.searchParams.get('lang'))||'zh-CN';
          [info.firsts,info.rewardNames]=await Promise.all([(await policy()).any('A01','A05','A13')?{}:firsts.get(info),namesFor(locale)]);
          info.heroIndex=(catalog?.rules||references).actorInfo;
        }
        let crafting;
        if(route==='/memory'){
          const lang=['zh-CN','zh-TW','ja-JP'].find(v=>v===url.searchParams.get('lang'))||'zh-CN';
          const region=['cn','global','jp'].find(v=>v===url.searchParams.get('region'))||'jp';
          const recipes=(catalog?.rules||references).recipes||{};
          const ids=Object.keys(recipes).concat(Object.values(recipes).flatMap(r=>r.costs.map(x=>String(x[0]))));
          const names=await namesFor(lang),labels=Object.fromEntries(ids.map(k=>[k,names[k]]));
          const pool=Number(url.searchParams.get('pool'));
          if(ids.length)crafting={lang,region,recipes,labels,pool:Object.hasOwn(recipes,pool)?pool:0};
        }
        let fitting;
        if(route==='/atlas'&&url.searchParams.get('book')==='hero'){
          const hero=Number(url.searchParams.get('entry'));
          const lang=['zh-CN','zh-TW','ja-JP'].find(v=>v===url.searchParams.get('lang'))||'zh-CN';
          const edition=['zh-CN','zh-TW','ja-JP','en-US'].find(v=>v===url.searchParams.get('edition'))||lang;
          const region=['cn','global','jp'].find(v=>v===url.searchParams.get('region'))||'jp';
          if((catalog?.rules||references).actorInfo?.[hero])fitting={region,lang,hero,edition};
        }
        const convert=raw=>route==='/' && !url.searchParams.has('source') && !url.searchParams.has('day') && !url.searchParams.has('from') &&
          !url.searchParams.has('issue') && raw.includes('layout--home') ? renderHome(localArt(raw),home,info) :
          render(localArt(raw),standard,route,info,
            route==='/news'?films[url.searchParams.get('region')||'jp']:undefined,crafting,fitting,url.searchParams,portraits);
        if (fixture && req.method==='GET' && route!=='/atlas' &&
          ![...url.searchParams.keys()].some(key=>!['region','period','lang','source'].includes(key)) &&
          (url.searchParams.get('period')||'7')==='7' && (url.searchParams.get('lang')||'zh-CN')==='zh-CN') {
          const code=url.searchParams.get('region')||'jp';
          const source=url.searchParams.get('source');
          if (/^(jp|cn|global)$/.test(code)&&(!source || source===({'/draws':'12','/wild':'3','/hatch':'-5','/memory':'13'})[route])) {
            const file=resolve(fixture,(route.slice(1)||'home')+'-'+code+'.html');
            const data=await readFile(file,'utf8').catch(()=>null);
            if (data) return html(req,res,convert(data),'private, no-store');
          }
        }
        return await backend(req,res,port,hops,req.method==='HEAD'?null:convert);
      }
      if (/^\/(v[12]\/|icons\/|art\/|covers\/|healthz$|robots\.txt$)/.test(route)) return await backend(req,res,port,hops);
      if (!read) return send(res,405);
      if(route==='/game/encounters.json')return await referenceFile(req,res,catalog?.encounters||builtStages);
      if(/^\/game\/(?:names-(?:zh-CN|zh-TW|ja-JP|en-US)|rulebook|sheets)\.json$/.test(route)) {
        const value=route==='/game/sheets.json'?sheetBook:route==='/game/rulebook.json'?(catalog?.rules||references):await namesFor(route.slice(12,-5));
        return await referenceFile(req,res,value);
      }
      if(syncDir&&/^\/game\/portraits\/(?:\d+\.webp|sources\.json)$/.test(route)&&
        await assets(req,res,syncDir,route.slice(5)))return;
      if (route.startsWith('/ui/')) {
        if(await assets(req,res,ui,route.slice(3))) return;
      } else if(await assets(req,res,path,route)) return;
      send(res,404,'页面不存在');
    } catch (e) {
      // Never include a query, user form or account data in diagnostics.
      if(res.destroyed || req.aborted) return;
      console.error('Page error',e.code||e.name,e.stack?.split('\n')[1]?.trim());
      send(res,502,'读取失败，请稍后重试。');
    }
  });
  if(rank&&!readOnly){
    // The queue is durable. Recompute a bounded number of obsolete snapshots
    // on start, after a schedule correction, at rollover or after a revision.
    let iterations=0,working=false;
    const tick=async()=>{
      if(working)return;
      working=true;
      const turn=iterations++;
      try{
        let archive=false;
        try{
          const pauseCold=(await policy()).off('cold');
          if(await rank.maintain(8,pauseCold||await lowSpace()))ranking.invalidate();
          archive=!pauseCold;
        }catch(e){console.warn('ranking upkeep deferred',e.code||e.name);}
        // Failed writes and full disks must never disable the next cleanup.
        try{await maintainHistory(rank.pool,transaction,turn%10===0,archive);}
        catch(e){console.warn('history upkeep deferred',e.code||e.name);}
        if(turn%5===4)await metrics.report(rank.pool,cached);
      }catch(e){console.warn('ranking metrics deferred',e.code||e.name);}
      finally{working=false;}
    };
    const timer=setInterval(tick,60000);
    timer.unref();
    server.once('listening',tick);
    server.once('close',()=>clearInterval(timer));
  }
  if(stopCatalog)server.once('close',stopCatalog);
  server.disconnectAdvisories=wireAdvisories(server,port,hops);
  return server;
}
if (process.argv[1]===fileURLToPath(import.meta.url)) {
  const bind=process.env.MIZUKI_BIND||'127.0.0.1';
  if (!['127.0.0.1','0.0.0.0'].includes(bind)) throw new Error('Invalid bind address');
  const fixture=process.env.MIZUKI_FIXTURE;
  if (fixture && bind!=='127.0.0.1') throw new Error('Fixtures are local only');
  const dir=process.env.MIZUKI_SYNC_DIR;
  if (dir&&(process.env.MIZUKI_CALENDAR||fixture)) throw new Error('Configure a single calendar origin');
  const calendarFile=dir?resolve(dir,'calendar.json'):process.env.MIZUKI_CALENDAR || (fixture?resolve(fixture,'../mz-resource/calendar.json'):undefined);
  const rankConfig=process.env.MIZUKI_VERIFY_BIN?{
    binary:process.env.MIZUKI_VERIFY_BIN,pool:await database(),
    origin:process.env.MIZUKI_ORIGIN||(bind==='127.0.0.1'?'http://127.0.0.1:'+(process.env.MIZUKI_PORT||4370):'')
  }:undefined;
  const server=await createSite({calendarFile,rankConfig,syncDir:dir,catalogFile:process.env.KIBO_GUIDE_CACHE,theme:process.env.MIZUKI_THEME||'theme/dist',port:Number(process.env.KIBO_PORT||10000),fixture,
    hops:Number(process.env.MIZUKI_TRUST_PROXY_HOPS||0)});
  const stopSync=dir?syncLoop(dir):null;
  for(const sig of ['SIGINT','SIGTERM']) process.once(sig,()=>{
    stopSync?.();
    server.disconnectAdvisories();
    server.close(async()=>{if(rankConfig){await rankConfig.pool.end();await closeHistory(rankConfig.pool);}});
    setTimeout(()=>server.closeAllConnections(),10000).unref();
  });
  server.listen(Number(process.env.MIZUKI_PORT||4370), bind,()=>console.log('Mizuki',server.address()));
}
