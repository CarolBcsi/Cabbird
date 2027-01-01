// Compatibility for already distributed plugins and browser-local map notes.
// The old volume is not a second writer. No DB driver, fallback database,
// player payloads on disk or user selectable upstream.
import {pageBudget} from './traffic.mjs';
import {createServer} from 'node:http';
import {request as tlsRequest} from 'node:https';
import {isIP} from 'node:net';
import {pipeline} from 'node:stream';
import {readFile,lstat} from 'node:fs/promises';
import {fileURLToPath} from 'node:url';
import {createPrivateKey,createHmac,randomBytes,sign} from 'node:crypto';

const target='kibo-daily-preview.go.altare.global';
const old='https://kibo-daily-production.up.railway.app';
const upgrade=/^\/v2\/advisory\/live\?region=(cn|jp|global)(&drill=1)?$/;
const forms=new Set(['/atlas/placement','/atlas/trade','/atlas/drawlog']);
const anonymous=['accept','accept-encoding','accept-language','user-agent','if-none-match',
  'if-modified-since','content-type','content-encoding','content-length','sec-fetch-site','range','if-range'];
const replyNames=['content-type','content-length','content-encoding','content-disposition','cache-control',
  'expires','last-modified','etag','vary','content-range','accept-ranges','content-security-policy',
  'referrer-policy','x-content-type-options','cross-origin-resource-policy','retry-after','x-kibo-receipt',
  'x-kibo-revision','x-kibo-mode','x-robots-tag','content-language'];

// Forward a short-lived random rate-limit bucket, never a user's address.
// Signing is confined to the old service. Its public key alone travels to
// the new gateway. The bucket changes when this instance restarts.
export function attestation(key,clock=Date.now){
  if(key.asymmetricKeyType!=='ed25519')throw new Error('Unexpected relay key');
  const epoch=randomBytes(32);
  return req=>{
    const chain=req.headersDistinct['x-forwarded-for'];
    const last=chain?.length===1?chain[0].split(',').at(-1).trim():'';
    const peer=isIP(last)?last:req.socket.remoteAddress;
    const stamp=Math.floor(clock()/1000);
    const tag=createHmac('sha256',epoch).update(Math.floor(stamp/86400)+'/'+peer).digest('hex').slice(0,28);
    const data=stamp+'.'+tag;
    return data+'.'+sign(null,Buffer.from('daily-relay-v1/'+req.method+'/'+req.url.split('?')[0]+'/'+data),key).toString('base64url');
  };
}
function end(res,status=503,seconds=30){
  if(res.headersSent)return res.destroy();
  res.writeHead(status,{'Cache-Control':'no-store','Retry-After':String(seconds)}).end();
}
function open(options,fn){
  return tlsRequest({hostname:target,port:443,servername:target,rejectUnauthorized:true,minVersion:'TLSv1.2',...options},fn);
}
function pathOf(req){
  if(!/^\/(?!\/)/.test(req.url)||req.url.includes('\\')||req.url.length>8192)return '';
  const raw=req.url.split('?')[0];
  if(raw!==new URL(req.url,old).pathname||/%(?:00|2f|5c)/i.test(raw))return '';
  return raw;
}
function socketEnd(socket,status=400){
  socket.end('HTTP/1.1 '+status+' Unavailable\r\nConnection: close\r\nCache-Control: no-store\r\nContent-Length: 0\r\n\r\n');
}
export function makeRelay(key,connect=open){
  const authenticate=attestation(key);
  const admit=pageBudget();
  const sockets=new Set();
  let publicWork=0;
  const server=createServer({headersTimeout:12000,requestTimeout:30000},(req,res)=>{
    try{
      const path=pathOf(req);
      if(!path)return end(res,400);
      const read=['GET','HEAD'].includes(req.method);
      const api=/^\/v[123]\//.test(path);
      const rank=path.startsWith('/v3/rank/');
      if(!read&&(req.method!=='POST'||(!api&&!forms.has(path))))return end(res,405);
      if(path==='/robots.txt'){
        res.writeHead(200,{'content-type':'text/plain','cache-control':'public, max-age=3600'});
        return res.end('User-agent: *\nDisallow: /\n');
      }
      if(!read&&['content-encoding','content-type','sec-fetch-site'].some(k=>req.headersDistinct[k]?.length>1))
        return end(res,400);
      if(Number(req.headers['content-length']||0)>2*1024*1024)return end(res,413);
      if(upgrade.test(req.url))return end(res,400);
      // Leave capacity for uploads and live advisories, including when
      // many crawlers request expensive filtered guides at the same time.
      if(read&&!api&&path!=='/healthz'){
        if(!admit(req,res,path))return;
        if(publicWork>=24)return end(res,429,10);
        ++publicWork;
        res.once('close',()=>--publicWork);
      }
      const h={'x-daily-relay':authenticate(req)};
      for(const k of anonymous)if(req.headers[k]!==undefined)h[k]=req.headers[k];
      if(rank){
        for(const name of ['authorization','origin','cookie','x-daily-rank','sec-fetch-site']){
          if(req.headersDistinct[name]?.length>1)return end(res,400);
        }
        if(req.headers.origin&&req.headers.origin!==old)return end(res,403);
        for(const k of ['authorization','origin','x-daily-rank'])if(k in req.headers)h[k]=req.headers[k];
        const sessions=(req.headers.cookie||'').split(/;\s*/).filter(s=>s.startsWith('__Host-daily-rank='));
        if(sessions.length>1)return end(res,400);
        if(sessions.length)h.cookie=sessions[0];
      }
      const call=connect({method:req.method,path:req.url,headers:h},r=>{
        if(res.destroyed){r.destroy();return;}
        const headers={};
        for(const name of replyNames)if(name in r.headers)headers[name]=r.headers[name];
        if(rank&&r.headers['set-cookie']){
          const cookies=r.headers['set-cookie'].filter(s=>s.startsWith('__Host-daily-rank='));
          if(cookies.length)headers['set-cookie']=cookies;
        }
        const location=r.headers.location;
        if(location&&/^\/(?!\/)[^\\]*$/.test(location))headers.location=location;
        if(!api)headers['x-robots-tag']='noindex, nofollow';
        if(!r.headers['x-kibo-revision']&&path==='/healthz'){
          r.resume();return end(res);
        }
        res.writeHead(r.statusCode,headers);
        pipeline(r,res,()=>{});
      });
      call.setTimeout(45000,()=>call.destroy());
      call.on('error',()=>end(res));
      res.once('close',()=>{if(!res.writableFinished)call.destroy();});
      req.on('error',()=>call.destroy());
      req.pipe(call);
    }catch{end(res);}
  });
  server.on('upgrade',(req,socket,head)=>{
    socket.on('error',()=>socket.destroy());
    const h=req.headers;
    if(req.method!=='GET'||!upgrade.test(req.url)||head.length||'origin' in h||
       'transfer-encoding' in h||('content-length' in h&&h['content-length']!=='0')||
       h.upgrade?.toLowerCase()!=='websocket'||h['sec-websocket-version']!=='13'||
       !/^[A-Za-z0-9+/]{22}==$/.test(h['sec-websocket-key']||''))return socketEnd(socket);
    if(sockets.size>=4096)return socketEnd(socket,503);
    sockets.add(socket);
    const call=connect({method:'GET',path:req.url,agent:false,headers:{
      Connection:'Upgrade',Upgrade:'websocket','Sec-WebSocket-Version':'13',
      'Sec-WebSocket-Key':h['sec-websocket-key'],'User-Agent':'KiboDaily/1',
      'X-Daily-Relay':authenticate(req)}});
    let connected=false;
    call.once('response',r=>{r.resume();socketEnd(socket,503);});
    call.setTimeout(14000,()=>call.destroy());
    call.on('error',()=>{if(!connected)socketEnd(socket,503);});
    socket.once('close',()=>{sockets.delete(socket);call.destroy();});
    call.once('upgrade',(r,remote,initial)=>{
      const accept=r.headers['sec-websocket-accept'];
      if(socket.destroyed||r.statusCode!==101||!/^[A-Za-z0-9+/]{27}=$/.test(accept||'')){
        remote.destroy();return socketEnd(socket,503);
      }
      connected=true;
      remote.on('error',()=>socket.destroy());
      remote.once('close',()=>socket.destroy());
      socket.once('close',()=>remote.destroy());
      for(const s of [socket,remote])s.setTimeout(300000,()=>s.destroy());
      socket.write('HTTP/1.1 101 Switching Protocols\r\nConnection: Upgrade\r\nUpgrade: websocket\r\nSec-WebSocket-Accept: '+accept+'\r\n\r\n');
      if(initial.length)socket.write(initial);
      socket.pipe(remote).pipe(socket);
    });
    call.end();
  });
  server.disconnect=()=>{for(const socket of sockets)socket.destroy();};
  return server;
}

async function run(){
  const path='/var/lib/kibo/daily-relay/identity.pem';
  const meta=await lstat(path);
  if(!meta.isFile()||meta.uid!==process.getuid()||(meta.mode&0o077)||meta.nlink!==1)
    throw new Error('Check relay permissions');
  const server=makeRelay(createPrivateKey(await readFile(path)));
  for(const name of ['SIGINT','SIGTERM'])process.once(name,()=>{
    server.disconnect();
    server.close();
    setTimeout(()=>server.closeAllConnections(),10000).unref();
  });
  server.listen(Number(process.env.PORT||10000),'0.0.0.0',()=>console.log('Daily compatibility service ready'));
}
if(process.argv[1]===fileURLToPath(import.meta.url))run().catch(e=>{
  console.error('Compatibility service unavailable',e.code||e.name);
  process.exitCode=1;
});
