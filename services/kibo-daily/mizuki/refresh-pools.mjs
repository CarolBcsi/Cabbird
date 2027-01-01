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
  twTools:'https://promiliatools.com/zh-tw/events/',
  krTools:'https://promiliatools.com/ko/events/',
  cnIndex:'https://www.taptap.cn/app/593829/topic?type=official',
  cnEvents:'https://promilia.wiki/events',
  jpEvents:'https://promiliaguide.com/ja/guides/banner-schedule/',
  jpPosts:'https://azurpromilia.jp/official/api/webcms/official?key=news&index=1&size=50'
};

async function download(url) {
  const {stdout}=await exec(process.platform==='win32'?'curl.exe':'curl',
    ['-fsSL','--compressed','--proto','=https','--proto-redir','=https','--max-redirs','2',
      '--connect-timeout','7','--max-time','20','--max-filesize','3000000',url],
    {encoding:'utf8',timeout:23000,maxBuffer:3500000,windowsHide:true});
  if (!stdout) throw new Error('Empty response');
  return stdout;
}

export async function collect(previous={},fetch=download) {
  const facts=[],previews=[],labels=[],links=new Set(),errors=[];
  const good={...previous.good};
  const at=new Date().toISOString();
  async function update(name,job) {
    try {await job();good[name]=at;}
    catch(e) {errors.push(name);}
  }
  const add=({list,previews:notes})=>{facts.push(...list);previews.push(...notes);};
  for(const [first,second] of [
    ['CN','JP'],['cnIndex','jpPosts'],['cnEvents','jpEvents'],['twTools','krTools']
  ]) await Promise.all([first,second].map(source=>update(source,async()=>{
    const text=await fetch(sources[source]);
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
      for(const id of cnLinks(text)) links.add(id);break;
    case 'jpPosts':add(parseJP(text));break;
    case 'cnEvents':{
      const data=parseCNCalendar(text);
      facts.push(...data.list);
      for(const id of data.links) links.add(id);break;
    }
    case 'jpEvents':facts.push(...parseJPCalendar(text,[...labels,...previous.labels||[]]));break;
    }
  })));
  for(const id of [...links].slice(0,10)) {
    // Only official moments explicitly linked from the fixed calendars.
    if(!/^\d{10,20}$/.test(id)) continue;
    const name='post-'+id;
    const age=Date.now()-Date.parse(good[name]);
    if(age>=0 && age<3*3600000) continue;
    await update(name,async()=>add(parseCN(await fetch('https://www.taptap.cn/moment/'+id),id)));
  }
  if (!labels.length&&!previous.labels?.length) throw new Error('No pool table available');
  const data=consolidate(facts,labels,previews,previous);
  for(const k of Object.keys(good)) if(k.startsWith('post-')&&!links.has(k.slice(5))) delete good[k];
  const curve=await modelReview(previous.curve,data.events,fetch,at);
  if(!curve.supported)errors.push('curve');
  return {...data,curve,checkedAt:at,good,errors:errors.sort()};
}

export async function refresh(folder,fetch=download) {
  await mkdir(folder,{recursive:true});
  const dest=join(folder,'calendar.json');
  let before={};
  try {before=JSON.parse(await readFile(dest,'utf8'));}
  catch(e) {if(e.code!=='ENOENT')throw e;}
  const result=await collect(before,fetch);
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
