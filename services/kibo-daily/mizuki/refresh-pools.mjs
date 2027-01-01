import {members,attachTargets} from './pool-members.mjs';
import {modelReview} from './ranking/model-source.mjs';
import {readFile,mkdir,rename,writeFile} from 'node:fs/promises';
import {join,resolve} from 'node:path';
import {fileURLToPath} from 'node:url';
import {execFile} from 'node:child_process';
import {promisify} from 'node:util';
import {cnLinks,consolidate,parseCN,parseCNCalendar,parseJP,parseJPCalendar,parseLabels,
  publicCalendar,regions,parseTerritory} from './pools.mjs';

const exec=promisify(execFile);
const sources={
  JP:'https://raw.githubusercontent.com/X-Zero-L/AzurPromiliaData/main/JP/tables/gacha.json',
  CN:'https://raw.githubusercontent.com/X-Zero-L/AzurPromiliaData/main/CN/tables/gacha.json',
  cnRoster:'https://raw.githubusercontent.com/X-Zero-L/AzurPromiliaData/main/CN/tables/gacha_pool.json',
  jpRoster:'https://raw.githubusercontent.com/X-Zero-L/AzurPromiliaData/main/JP/tables/gacha_pool.json',
  twTools:'https://promiliatools.com/zh-tw/events/',
  krTools:'https://promiliatools.com/ko/events/',
  cnIndex:'https://www.taptap.cn/app/593829/topic?type=official',
  cnEvents:'https://promilia.wiki/events',
  jpEvents:'https://promiliaguide.com/ja/guides/banner-schedule/',
  jpPosts:'https://azurpromilia.jp/official/api/webcms/official?key=news&index=1&size=50'
};

const etag=value=>typeof value==='string'&&/^(?:W\/)?"[\x21\x23-\x7e]{1,150}"$/.test(value)?value:'';
const modified=value=>typeof value==='string'&&Number.isFinite(Date.parse(value))&&
  new Date(value).toUTCString()===value?value:'';
async function download(url,prior={}) {
  const headers=[];
  const tag=etag(prior.etag),date=modified(prior.modified);
  if(tag)headers.push('-H','If-None-Match: '+tag);
  if(date)headers.push('-H','If-Modified-Since: '+date);
  const {stdout}=await exec(process.platform==='win32'?'curl.exe':'curl',
    ['-fsSL','--compressed','--proto','=https','--proto-redir','=https','--max-redirs','2',
      '--connect-timeout','7','--max-time','20','--max-filesize','3000000',...headers,
      '--write-out','\n%{response_code}\n%header{etag}\n%header{last-modified}',url],
    {encoding:'utf8',timeout:23000,maxBuffer:3500000,windowsHide:true});
  const parts=stdout.replaceAll('\r\n','\n').split('\n');
  const [status,e,m]=parts.splice(-3);
  if(status==='304'&&headers.length)return {unchanged:true};
  const text=parts.join('\n');
  if(status!=='200'||!text)throw new Error('Empty response');
  return {text,etag:etag(e),modified:modified(m)};
}

export async function collect(previous={},fetch=download,{paused=[],now=Date.now()}={}) {
  const facts=[],previews=[],labels=[],links=new Set(),errors=[];
  const good={...previous.good},rosters={...previous.rosters};
  const validators={...previous.validators},retry={...previous.retry},index={...previous.index};
  const at=new Date(now).toISOString();
  async function update(name,url,parse) {
    const kept=()=>{for(const id of index[name]||[])links.add(id);};
    if(paused.includes('source:'+name)||Number(retry[name]?.after)>now){
      kept();errors.push(name);return;
    }
    try{
      const prior=validators[name];
      const response=await fetch(url,prior);
      if(response?.unchanged){
        if(!prior||!good[name])throw Error('No validated response');
        kept();
      }else{
        const text=typeof response==='string'?response:response?.text;
        if(!text)throw Error('Missing source');
        const found=parse(text);
        if(found){index[name]=found;kept();}
        // Do not send validators from a failed parse. Store only the
        // approved projection and response validators, never HTML bodies.
        validators[name]={etag:etag(response.etag),modified:modified(response.modified)};
      }
      good[name]=at;delete retry[name];
    }catch{
      const failures=Math.min(5,1+(retry[name]?.failures||0));
      retry[name]={failures,after:now+Math.min(360,15*2**(failures-1))*60000};
      kept();errors.push(name);
    }
  }
  const add=({list,previews:notes})=>{facts.push(...list);previews.push(...notes);};
  for(const [first,second] of [
    ['CN','JP'],['cnIndex','jpPosts'],['cnEvents','jpEvents'],['twTools','krTools']
  ]) await Promise.all([first,second].map(source=>update(source,sources[source],text=>{
    switch(source) {
    case 'CN':
    case 'JP': {
      const list=parseLabels(source.toLowerCase(),text);
      const before=(previous.labels||[]).filter(row=>row.region===source.toLowerCase());
      if(before.length>4&&list.length<Math.floor(before.length/2)) throw new Error('Unexpected table shrinkage');
      labels.push(...list);break;
    }
    case 'twTools':
    case 'krTools':facts.push(...parseTerritory(text,source.slice(0,2)));break;
    case 'cnIndex':
      if(!text.includes('moment-article__link')) throw new Error('Empty channel');
      return cnLinks(text);
    case 'jpPosts':add(parseJP(text));break;
    case 'cnEvents':{
      const data=parseCNCalendar(text);
      facts.push(...data.list);
      return data.links;
    }
    case 'jpEvents':facts.push(...parseJPCalendar(text,[...labels,...previous.labels||[]]));break;
    }
  })));
  for(const id of [...links].slice(0,10)) {
    // Only official moments explicitly linked from the fixed calendars.
    if(!/^\d{10,20}$/.test(id)) continue;
    const name='post-'+id;
    const age=now-Date.parse(good[name]);
    if(age>=0 && age<3*3600000) continue;
    await update(name,'https://www.taptap.cn/moment/'+id,text=>add(parseCN(text,id)));
  }
  if (!labels.length&&!previous.labels?.length) throw new Error('No pool table available');
  const data=consolidate(facts,labels,previews,previous);
  if(data.events.some(e=>e.id&&['cn','jp'].includes(e.region))&&(previous.good||labels.length)){
    // An HTTP 304 is useful only when the corresponding parsed table
    // exists. An older or partially restored volume needs a full response.
    for(const region of ['cn','jp'])if(!Array.isArray(rosters[region])||!rosters[region].length)
      delete validators[region+'Roster'];
    await Promise.all(['cn','jp'].map(region=>update(region+'Roster',sources[region+'Roster'],raw=>{
      const next=members(raw);
      if(rosters[region]?.length>next.length*2)throw Error('Missing pool memberships');
      rosters[region]=next;
    })));
    attachTargets(data,rosters,previous,now);
  }
  for(const items of [good,validators,retry])for(const k of Object.keys(items))
    if(k.startsWith('post-')&&!links.has(k.slice(5)))delete items[k];
  const curve=await modelReview(previous.curve,data.events,async url=>{
    if(paused.includes('source:curve'))throw Error('paused');
    const result=await fetch(url);
    return typeof result==='string'?result:result?.text;
  },at,paused.includes('source:curve'));
  if(!curve.supported)errors.push('curve');
  return {...data,curve,rosters,checkedAt:at,good,validators,index,retry,errors:errors.sort()};
}

export async function refresh(folder,fetch=download) {
  await mkdir(folder,{recursive:true});
  const dest=join(folder,'calendar.json');
  let before={};
  try {before=JSON.parse(await readFile(dest,'utf8'));}
  catch(e) {if(e.code!=='ENOENT')throw e;}
  const paused=(process.env.MIZUKI_PAUSE||'').split(',');
  const result=await collect(before,fetch,{paused});
  const tmp=dest+'.'+process.pid+'.part';
  await writeFile(tmp,JSON.stringify(result)+'\n');
  await rename(tmp,dest);
  return result;
}

if (process.argv[1]===fileURLToPath(import.meta.url)) {
  if (!process.argv[2]) throw new Error('Usage: node refresh-pools.mjs <cache>');
  const result=await refresh(resolve(process.argv[2]));
  console.log(JSON.stringify({checked:result.checkedAt,incomplete:result.errors,
    regions:regions.map(region=>{const c=publicCalendar(result,region);
      return [region,c.labels.length,c.events.length,c.version];})}));
}
