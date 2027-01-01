import {isIP} from 'node:net';
import {request} from 'node:http';

import {createPublicKey,verify} from 'node:crypto';

const priorOrigin='https://kibo-daily-production.up.railway.app';
const verified=new WeakMap();
const configured=process.env.KIBO_FORWARD_PUBLIC;
const relayKey=configured?createPublicKey({key:Buffer.from(configured,'base64'),format:'der',type:'spki'}):null;
if(relayKey&&relayKey.asymmetricKeyType!=='ed25519')throw new Error('Check compatibility service key');

// Only the old service can attest a transient, pseudonymous quota bucket.
// Never trust an address or an origin supplied by an arbitrary client.
function relayedPeer(req) {
  if(!relayKey)return;
  if(verified.has(req))return verified.get(req);
  const values=req.headersDistinct['x-daily-relay'];
  if(values?.length!==1)return;
  const parts=/^([0-9]{10})\.([a-f0-9]{28})\.([A-Za-z0-9_-]{86})$/.exec(values[0]);
  if(!parts||Math.abs(Math.floor(Date.now()/1000)-Number(parts[1]))>90)return;
  const proof=Buffer.from('daily-relay-v1/'+req.method+'/'+req.url.split('?')[0]+'/'+parts[1]+'.'+parts[2]);
  if(!verify(null,proof,relayKey,Buffer.from(parts[3],'base64url')))return;
  const peer='fd00:'+parts[2].match(/.{4}/g).join(':');
  verified.set(req,peer);
  return peer;
}

export function trustedOrigin(req,siteOrigin) {
  return req.headers.origin===(verified.has(req)?priorOrigin:siteOrigin);
}

export function fromRelay(req,hops){
  return hops>0&&Boolean(relayedPeer(req));
}

// TRUST_PROXY_HOPS=1 on the loopback-only service. This is the number of
// trusted hops *in front of* the gateway. Ignore any untrusted prefix.
export function clientPeer(req,hops=0) {
  const peer=req.socket.remoteAddress;
  if (hops===0) return peer;
  const forwarded=relayedPeer(req);
  if(forwarded)return forwarded;
  const list=req.headersDistinct['x-forwarded-for'];
  if (list?.length!==1) return peer;
  const value=list[0].split(',').at(-hops)?.trim();
  return value && isIP(value)?value:peer;
}

function close(socket,status=400) {
  if (socket.destroyed) return;
  socket.end('HTTP/1.1 '+status+' Refused\r\nCache-Control: no-store\r\nConnection: close\r\nContent-Length: 0\r\n\r\n');
}

// Only the original plugin's fixed advisory protocol may upgrade. The
// service checks connection budgets, region, opt-out and expiry itself.
export function wireAdvisories(server,port,hops) {
  const connections=new Set();
  server.on('upgrade',(req,socket,head)=>{
    socket.on('error',()=>socket.destroy());
    const h=req.headers;
    if (req.method!=='GET'||!/^\/v2\/advisory\/live\?region=(cn|jp|global)(&drill=1)?$/.test(req.url)||
        'origin' in h || 'transfer-encoding' in h || head.length ||
        ('content-length' in h && h['content-length']!=='0') ||
        h.upgrade?.toLowerCase()!=='websocket'||h['sec-websocket-version']!=='13'||
        !/^[A-Za-z0-9+/]{22}==$/.test(h['sec-websocket-key']||'')) {
      return close(socket);
    }
    const upstream=request({hostname:'127.0.0.1',port,path:req.url,method:'GET',agent:false,
      headers:{Connection:'Upgrade',Upgrade:'websocket','Sec-WebSocket-Version':'13',
        'Sec-WebSocket-Key':h['sec-websocket-key'],'X-Forwarded-For':clientPeer(req,hops)}});
    let accepted=false;
    upstream.setTimeout(12000,()=>upstream.destroy());
    upstream.once('error',()=>{if(!accepted) close(socket,502);});
    upstream.once('response',res=>{res.resume();close(socket,res.statusCode===503?503:400);});
    socket.once('close',()=>{connections.delete(socket);upstream.destroy();});
    upstream.once('upgrade',(res,remote,initial)=>{
      const accept=res.headers['sec-websocket-accept'];
      if (socket.destroyed || res.statusCode!==101 || !/^[A-Za-z0-9+/]{27}=$/.test(accept||'')) {
        remote.destroy();
        return close(socket,502);
      }
      accepted=true;
      connections.add(socket);
      remote.on('error',()=>socket.destroy());
      remote.once('close',()=>socket.destroy());
      socket.once('close',()=>remote.destroy());
      // Observe the existing 120 s heartbeat. Do not synthesize application
      // messages or add any polling.
      remote.setTimeout(300000,()=>remote.destroy());
      socket.setTimeout(300000,()=>socket.destroy());
      socket.write('HTTP/1.1 101 Switching Protocols\r\nConnection: Upgrade\r\nUpgrade: websocket\r\nSec-WebSocket-Accept: '+accept+'\r\n\r\n');
      if (initial.length) socket.write(initial);
      socket.pipe(remote).pipe(socket);
    });
    upstream.end();
  });
  return ()=>{for(const s of connections)s.destroy();};
}
