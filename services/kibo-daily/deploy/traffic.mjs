// Page scraping can consume a small instance's entire rendering and
// bandwidth allowance even when each IP asks for a single distinct filter.
// This is a load shedder, not authentication. No address or user ID is saved.
// Normal navigation, static assets, calculators and plugin traffic skip it.
import {createHash} from 'node:crypto';
const page=/^\/(?:atlas|wild|hatch|memory|draws|news|notices|rank)?$/;
const marker='__Host-daily-browse=1';
const hasMarker=header=>(header||'').split(/;\s*/).includes(marker);
// At high demand, re-open the same link in place, including its fragment.
// Identical for every browser. No storage permission means one plain 429,
// never a reload loop. A page that succeeds does not set a cookie.
const retry="try{document.cookie='"+marker+"; Secure; Path=/; Max-Age=1800; SameSite=Lax';"+
  "if(document.cookie.split(/;\\s*/).includes('"+marker+"'))location.reload()}catch{}";
const csp="default-src 'none'; frame-ancestors 'none'; base-uri 'none'; script-src 'sha256-"+
  createHash('sha256').update(retry).digest('base64')+"'";
const notice='<!doctype html><meta charset=utf-8><meta name=viewport content="width=device-width, initial-scale=1">'+
  '<title>蓝源日报</title><script>'+retry+'</script>当前访问较多，请稍等几秒再刷新。';
export function pageBudget(now=Date.now){
  let tokens=16,at=now();
  return (req,res,path)=>{
    if(req.method!=='GET'||!page.test(path)||hasMarker(req.headers.cookie))return true;
    if(req.headers['sec-fetch-site']==='same-origin'&&
       ['cors','same-origin','navigate'].includes(req.headers['sec-fetch-mode']))return true;
    const t=now();
    tokens=Math.min(16,tokens+Math.max(0,t-at)/3000);
    at=t;
    if(tokens>=1){--tokens;return true;}
    res.writeHead(429,{'Content-Security-Policy':csp,'Content-Type':'text/html; charset=utf-8',
      'Cache-Control':'private, no-store','Referrer-Policy':'no-referrer','Retry-After':'4',
      'X-Content-Type-Options':'nosniff'}).end(notice);
    return false;
  };
}
