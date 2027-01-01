// Public gacha facts only. A gachaName or a timelimit is a reference into a
// table. Neither is a date. An observation can never open or close a banner.
import {checkedRule} from './ranking/chances.mjs';
import {load} from 'cheerio';
import {createHash} from 'node:crypto';

export const regions=['cn','jp','global'];
export const sourceNames={
  tap:'蓝色星原：旅谣 · 官方公告',jp:'アズールプロミリア · 公式お知らせ',
  archive:'星原档案室',guide:'Promilia Guide',tools:'Promilia Tools',labels:'AzurPromiliaData'
};
const rating={tap:3,jp:3,archive:2,guide:2,tools:2,labels:1};
const stamp=(y,m,d)=>[String(y),String(m).padStart(2,'0'),String(d).padStart(2,'0')].join('-');
const validText=s=>typeof s==='string' && /^[\p{L}\p{M}\p{N} ·・！!：，、〜ー:《》「」’'~-]{1,64}$/u.test(s.trim());
const checkedName=s=>{
  if (!validText(s)) throw new Error('Invalid title');
  return s.trim();
};
const limited=(n,max=2147483647)=>Number.isSafeInteger(n)&&n>0&&n<=max;
const idFor=obj=>createHash('sha256').update(JSON.stringify(obj)).digest('hex').slice(0,20);
export const dateOK=s=>typeof s==='string'&&/^20\d\d-\d\d-\d\d$/.test(s)&&
  Number.isFinite(Date.parse(s))&&new Date(s).toISOString().slice(0,10)===s;
const fullTime=s=>typeof s==='string'&&dateOK(s.slice(0,10))&&
  /^20\d\d-\d\d-\d\dT([01]\d|2[0-3]):[0-5]\d:[0-5]\d\+0[89]:00$/.test(s);
const parseDateTime=(s,zone)=>{
  const found=/^(20\d{2})年(\d{1,2})月(\d{1,2})日(?:（.）)?\s*(?:(\d{1,2}):(\d{2}))?/.exec(s);
  if (!found) throw new Error('Unknown time');
  const [,y,m,d,h,min]=found;
  const date=stamp(y,m,d);
  if (!dateOK(date)) throw new Error('Invalid date');
  return h===undefined?date:date+'T'+h.padStart(2,'0')+':'+min+':00+'+zone+':00';
};
const period=(region,source,key,kind,name,start,through,target='',revision='')=>{
  const zone=['cn','tw'].includes(region)?'+08:00':'+09:00';
  if (!['cn','jp','tw','kr'].includes(region) || !rating[source] || !(kind===1||kind===2) ||
    !(dateOK(start)||(fullTime(start)&&start.endsWith(zone))) ||
    !fullTime(through) || !through.endsWith(zone) ||
    Date.parse(through)<=Date.parse(start) || Date.parse(through)-Date.parse(start)>150*86400000)
    throw new Error('Inconsistent period');
  return {region,source,key:String(key),kind,name:checkedName(name),start,through,
    target:target&&validText(target)?target:'',revision};
};

export function parseLabels(region,text) {
  if(!['cn','jp'].includes(region)) throw new Error('No shared international schedule');
  const data=JSON.parse(text);
  const names=data.texts?.[region==='jp'?'ja-JP':'zh-CN'];
  if(data.name!=='gacha'||!names||!Array.isArray(data.rows)||data.rows.length<1||data.rows.length>2048)
    throw new Error('Unknown gacha format');
  const ids=new Set();
  return data.rows.map(row=>{
    const {gachaId:id,gachaType:kind,gachaName,timelimit:ref}=row;
    if (!limited(id)||!limited(kind,32765)||ids.has(id)||!/^\d{1,20}$/.test(gachaName)) throw new Error('Unexpected pool ID');
    ids.add(id);
    return {region,id,kind,name:checkedName(names[gachaName]),ref:limited(ref)?ref:0};
  });
}

export function cnLinks(html) {
  const $=load(html);
  const links=new Set();
  for(const a of $('a.moment-article__link').toArray()) {
    const id=/^\/moment\/(\d{10,20})(?:\?|$)/.exec(a.attribs.href||'')?.[1];
    if(id && /观测|版本更新|更新维护|延期|延长/.test($(a).text().slice(0,140))) links.add(id);
  }
  return [...links].slice(0,6);
}

export function parseCN(html,id) {
  const $=load(html);
  const record=$('script[type="application/ld+json"]').toArray().map(s=>{
    try{return JSON.parse($(s).text());}catch{return null;}
  }).find(v=>v?.['@type']==='DiscussionForumPosting');
  if(record?.author?.url!=='https://www.taptap.cn/app/593829'||record.url!=='https://www.taptap.cn/moment/'+id||
    record.author['@type']!=='Organization'||typeof record.text!=='string') throw new Error('Not an official post');
  const body=record.text.normalize('NFC').replaceAll('\r','');
  const revision=record.dateModified||record.datePublished;
  if (!Number.isFinite(Date.parse(revision))) throw new Error('No revision');
  const list=[];
  const title=/(弦定|羁点)观测「([^」]{1,64})」/.exec(body.slice(0,240));
  const dates=/(?:^|\n)[▶✦\s]*观测时间[：: \n]*([^\n]{1,54}?)\s*[-–~至]\s*([^\n]{1,54}?)\s*[（(]UTC\+8[）)]/.exec(body);
  if(title&&dates) {
    const name=title[2];
    const target=body.match(/(?:当期)?限定五星(?:角色|灵子)「([^」（]{1,50})/)?.[1];
    list.push(period('cn','tap',id,title[1]==='弦定'?1:2,name,
      parseDateTime(dates[1],'08'),parseDateTime(dates[2],'08'),target,revision));
  }
  const block=body.split(/●\s*(?:全新|新增)观测/)[1]?.split(/●|▶/)[0]||'';
  const previews=[];
  for(const m of block.matchAll(/「([^」\n]{1,64})」(弦定|羁点)观测/g)) {
    const target=block.slice(m.index).split('\n').slice(1,3).join('').match(/限定五星(?:角色|灵子)「([^」（]{1,50})/)?.[1];
    previews.push({source:'tap',region:'cn',kind:m[2]==='弦定'?1:2,name:checkedName(m[1]),key:id,
       target:validText(target)?target:'',revision});
  }
  return {list,previews};
}

export function parseJP(text) {
  const body=JSON.parse(text), now=Date.now();
  if (body.code!==0||!body.data?.rows?.length) throw new Error('Unknown JP news');
  const previews=[],list=[];
  for(const row of body.data.rows) {
    if (!limited(row.id)||!Number(row.publishTime)||Number(row.publishTime)>now||
        (Number(row.offlineTime)>0&&Number(row.offlineTime)<now)||typeof row.content!=='string') continue;
    const $=load(row.content);
    const lines=$('p').toArray().map(p=>$(p).text().trim()).filter(Boolean);
    const revision=new Date(Number(row.publishTime)).toISOString();
    for (const [i,line] of lines.entries()) {
      const m=/^(星弦|絆心)の観測「([^」]{1,64})」$/.exec(line);
      if(!m) continue;
      const name=checkedName(m[2]), kind=m[1]==='星弦'?1:2;
      const pick=lines[i+1]?.match(/★5(?:キャラクター|アニマ)「([^」（]{1,40})/);
      const target=validText(pick?.[1])?pick[1]:'';
      const specific=lines.slice(i+1,i+5).join('\n').split(/(?:●|(?:絆心|星弦)の観測)/)[0];
      const times=/(?:観測期間|開催期間)[：:\s]*([^\n]{1,58})[～〜]\s*(20\d{2}年[^\n]{1,36}?\d{1,2}:\d{2})/.exec(specific);
      if(times) list.push(period('jp','jp',row.id,kind,name,parseDateTime(times[1],'09'),parseDateTime(times[2],'09'),target,revision));
      else previews.push({source:'jp',region:'jp',kind,name,target,key:String(row.id),revision});
    }
  }
  return {list,previews};
}

export function parseCNCalendar(html) {
  const $=load(html),list=[],links=[];
  for(const entry of $('article').toArray()){
    const h=$(entry),m=/^(弦定|羁点)\s*·\s*(.+)$/.exec(h.find('h3').text().trim());
    if(!m) continue;
    const dates=h.find('time').toArray().map(n=>n.attribs.datetime);
    if(dates.length!==2) continue;
    const [start,through]=dates;
    const item=period('cn','archive',entry.attribs.id,m[1]==='弦定'?1:2,m[2],start,through);
    list.push(item);
    for (const a of h.find('a[href]').toArray()){
      const id=/^https:\/\/www\.taptap\.cn\/moment\/(\d{10,20})$/.exec(a.attribs.href)?.[1];
      if(id&&$(a).text().includes(m[2])) links.push(id);
    }
  }
  if(!list.length) throw new Error('No CN banner windows');
  return {list,links:[...new Set(links)].slice(0,6)};
}
export function parseJPCalendar(html,labels=[]) {
  const $=load(html),list=[];
  for(const entry of $('article.schedule-card').toArray()) {
    const h=$(entry);
    const title=h.find('h2,h3,h4').first().text().trim();
    const name=title.split('（')[0].trim();
    if(!validText(name)||/予想|未発表|未確認|仮称/.test(title)) continue;
    const label=labels.find(l=>l.name===name&&l.region==='jp');
    const kind=title.includes('星弦の観測')?1:title.includes('絆心の観測')?2:label?.kind;
    if(kind!==1&&kind!==2) continue;
    const times=h.find('.window-line time').first().text().trim().match(/^(.{1,42}?)\s*[～〜]\s*(.{1,42}?)\s*[(（]JST[）)]/);
    if(!times) continue;
    const start=parseDateTime(times[1],'09'), through=parseDateTime(times[2],'09');
    list.push(period('jp','guide',kind+'-'+name+'-'+start.slice(0,10),kind,name,start,through));
  }
  if(!list.length) throw new Error('No JP banner windows');
  return list;
}

const nameKey=x=>[x.region,x.kind,x.name].join('/');
const dateKey=x=>nameKey(x)+'/'+x.start.slice(0,10);
const sourceKey=x=>[x.region,x.source,x.key,x.kind,x.name].join('/');
const documentKey=x=>[x.region,x.source,x.key,x.kind].join('/');
const sameWindow=(a,b)=>a.start===b.start&&a.through===b.through;
const sameTarget=(a,b)=>!a.target||!b.target||a.target===b.target;
const group=(values,key)=>{
  const map=new Map();
  for(const v of values){
    const k=key(v);
    if(!map.has(k)) map.set(k,[]);
    map.get(k).push(v);
  }
  return map;
};

// Preserve previous inputs for reproducible historical results. Never merge
// banners only because their titles match; a changed period must be supported
// by the same publication, or by a newer correction to the same occurrence.
export function consolidate(records,labels,previews,previous={}) {
  const ledger=new Map((previous.records||[]).map(row=>[sourceKey(row),row]));
  const revisions=new Map((previous.revisions||[]).map(row=>[idFor(row),row]));
  const input=group(records,documentKey),history=group(ledger.values(),documentKey);
  // A publisher can correct a translated title on the same dated item.
  // A news post with two parallel banners cannot establish this identity.
  const aliases=new Map();
  for (const row of records) {
    const verified=period(row.region,row.source,row.key,row.kind,row.name,row.start,row.through,row.target,row.revision);
    const key=sourceKey(verified),doc=documentKey(verified),prior=history.get(doc)||[];
    let old=ledger.get(key);
    if(!old&&rating[verified.source]===3&&input.get(doc)?.length===1&&prior.length===1&&
       sameWindow(prior[0],verified)&&sameTarget(prior[0],verified)&&
       Date.parse(verified.revision)>Date.parse(prior[0].revision)){
      old=prior[0];
      aliases.set(key,old);
      ledger.delete(sourceKey(old));
    }
    if(!old&&prior.some(p=>sameWindow(p,verified)&&sameTarget(p,verified)&&
        Date.parse(p.revision)>Date.parse(verified.revision)))continue;
    if(old && (old.revision && verified.revision && Date.parse(verified.revision)<Date.parse(old.revision))) continue;
    if(old && idFor(old)!==idFor(verified)) {
      revisions.set(idFor(old),old);
      if(dateKey(old)!==dateKey(verified))
        for(const [k,v] of ledger) if(dateKey(v)===dateKey(old)&&rating[v.source]<rating[old.source]) {
          revisions.set(idFor(v),v);ledger.delete(k);
        }
    }
    ledger.set(key,verified);
  }
  const known=new Map((previous.labels||[]).map(l=>[l.region+'/'+l.kind+'/'+l.id,l]));
  for(const l of labels) known.set(l.region+'/'+l.kind+'/'+l.id,l);
  const allLabels=[...known.values()];
  const events=[],pending=[];
  const notices=new Map((previous.previews||[]).map(row=>[sourceKey(row),row]));
  for(const row of previews) notices.set(sourceKey(row),row);
  // A stale mirror may keep listing an earlier date after the publisher
  // postpones the observed event. Don't let it create a second occurrence.
  const obsolete=new Map(),documents=group(ledger.values(),documentKey);
  for(const old of revisions.values()){
    const published=documents.get(documentKey(old))||[];
    const current=ledger.get(sourceKey(old))||(published.length===1&&sameTarget(published[0],old)&&
      Date.parse(published[0].revision)>Date.parse(old.revision)?published[0]:null);
    if(current&&dateKey(current)!==dateKey(old)){
      const stamp=dateKey(old);
      obsolete.set(stamp,Math.max(obsolete.get(stamp)||0,rating[old.source]));
    }
  }
  for(const [k,v] of ledger)if((obsolete.get(dateKey(v))||0)>rating[v.source])ledger.delete(k);
  for (const rows of group(ledger.values(),dateKey).values()) {
    rows.sort((a,b)=>rating[b.source]-rating[a.source]||String(b.revision).localeCompare(String(a.revision)));
    const current=rows[0];
    const peers=rows.filter(x=>rating[x.source]===rating[current.source]&&x.revision===current.revision);
    const conflict=peers.some(x=>!sameWindow(x,current)||!sameTarget(x,current));
    const announced=[...notices.values()].filter(p=>nameKey(p)===nameKey(current)&&
      Math.abs(Date.parse(p.revision)-Date.parse(current.start))<22*86400000);
    const preview=new Set(announced.map(p=>p.target).filter(Boolean)).size===1?
      announced.find(p=>p.target):null;
    const e={...current,conflict,target:current.target||preview?.target||'',
      sources:[...new Set(rows.filter(r=>sameWindow(r,current)&&sameTarget(r,current)).map(x=>x.source))].sort()};
    events.push(e);
  }
  for(const row of notices.values()) if(!events.some(e=>nameKey(e)===nameKey(row)&&
    Math.abs(Date.parse(row.revision)-Date.parse(e.start))<22*86400000)) pending.push(row);
  for(const same of group(events,nameKey).values()){
    const candidates=allLabels.filter(l=>nameKey(l)===nameKey(same[0]));
    for(const e of same) {
      const alias=aliases.get(sourceKey(e));
      const prior=previous.events?.find(p=>p.id&&(sourceKey(p)===sourceKey(e)||
        alias&&sourceKey(p)===sourceKey(alias)||dateKey(p)===dateKey(e)&&sameTarget(p,e)));
      // Labels and the official bulletin may be refreshed in separate runs.
      // Keep the binding for an existing dated event through a text-only edit.
      const anchored=prior&&sameWindow(prior,e)&&sameTarget(prior,e)&&allLabels.some(l=>
        l.id===prior.id&&l.region===e.region&&l.kind===e.kind);
      // Ambiguous repeats stay separate until a dated ID is established.
      // Do not assign a new ID by numeric order.
      if (prior && (candidates.some(c=>c.id===prior.id)||anchored))e.id=prior.id;
      else if(candidates.length===1&&same.length===1) e.id=candidates[0].id;
      if(e.conflict) delete e.id;
      e.occurrence=prior&&prior.id===e.id&&prior.occurrence ? prior.occurrence :
        idFor([e.region,e.kind,e.name,e.start.slice(0,10),e.id||null]);
      e.version=idFor([e.occurrence,e.start,e.through,e.target,e.conflict]);
    }
  }
  events.sort((a,b)=>b.start.localeCompare(a.start)||a.kind-b.kind||a.name.localeCompare(b.name));
  return {labels:allLabels,records:[...ledger.values()],previews:[...notices.values()],revisions:[...revisions.values()],events,pending};
}

export function phase(e,now=Date.now()){
  if (e.conflict) return 'conflict';
  if(!e.start||!e.through) return 'announced';
  if(now>=Date.parse(e.through)+60000) return 'closed';
  if(dateOK(e.start)){
    const local=new Date(now+(['jp','kr'].includes(e.region)?9:8)*3600000).toISOString().slice(0,10);
    return local<e.start?'next':local===e.start?'update':'active';
  }
  return now<Date.parse(e.start)?'next':'active';
}

export function poolWindow(data,region,kind,id,day) {
  if (!dateOK(day)||!limited(id)||!limited(kind,32765)) return null;
  const list=data.events.filter(e=>!e.conflict&&e.region===region&&e.kind===kind&&e.id===id&&
    e.start.slice(0,10)<=day&&e.through.slice(0,10)>=day);
  return list.length===1?list[0]:null;
}

// International uploads historically group multiple territories. A localized
// calendar is useful for reading but is not proof of an account's territory.
export function parseTerritory(html,region) {
  if(!['tw','kr'].includes(region)) throw new Error('Unsupported territory');
  const $=load(html), list=[], prefix=region==='tw'?'/zh-tw/':'/ko/';
  const zone=region==='tw'?'+08:00':'+09:00';
  for(const entry of $('article.v-event').toArray()) {
    const anchor=$(entry).find('a[href*="/gacha-planner/?banner="]').first();
    if (!anchor.length) continue;
    const href=anchor.attr('href');
    if(!href.startsWith(prefix)) continue;
    const key=/\?banner=([a-z0-9-]+-(char|lingzi))(?:#|$)/.exec(href);
    const times=/^(20\d\d-\d\d-\d\d \d\d:\d\d) → (20\d\d-\d\d-\d\d \d\d:\d\d) \((UTC\+8|KST|UTC\+9)\)/.exec($(entry).find('[data-when]').text().trim());
    const match=/「([^」]+)」\s*·\s*([^↗]+)\s*/.exec(anchor.text());
    if(!match||!key||!times||(region==='tw')!==(times[3]==='UTC+8')) continue;
    const dt=s=>s.replace(' ','T')+':00'+zone;
    list.push(period(region,'tools',key[1],key[2]==='char'?1:2,match[1],dt(times[1]),dt(times[2]),match[2].trim()));
  }
  if(!list.length) throw new Error('Calendar schema changed');
  return list;
}

export function publicCalendar(data,region,now=Date.now()) {
  if(!regions.includes(region)) throw new RangeError('Invalid region');
  const events=[...data.events,...data.pending].filter(x=>x.region===region||
    (region==='global'&&['tw','kr'].includes(x.region))).map(x=>({
    market:x.region,...(x.targets?{targets:x.targets,...(checkedRule(x,data).guaranteed?{guaranteed:true}:{})}:{}),
    id:x.id||null,kind:x.kind,name:x.name,target:x.target||null,
    start:x.conflict?null:x.start||null,through:x.conflict?null:x.through||null,
    phase:phase(x,now),occurrence:x.occurrence||null,version:x.version||null,
    sources:(x.sources||[x.source]).map(s=>sourceNames[s])
  }));
  const labels=data.labels.filter(x=>x.region===region).map(({kind,id,name})=>({kind,id,name}));
  return {region,events,labels,version:idFor([region,events,labels])};
}
