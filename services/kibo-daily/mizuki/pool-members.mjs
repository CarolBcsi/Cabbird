// The public pool membership table carries item IDs, never the dates or
// probabilities. A membership list alone cannot prove that a pull was
// random or that an item from a selector was a pull.
const kinds={hero:1,soulessence:2};
export function members(text){
 const doc=JSON.parse(text),ids=new Set(),output=[];
 if(doc.name!=='gacha_pool'||!Array.isArray(doc.rows)||!doc.rows.length||doc.rows.length>2048)
   throw Error('No membership table');
 for(const row of doc.rows){
   const id=row.gachaId;
   if(!Number.isSafeInteger(id)||id<1||id>2147483647||ids.has(id))throw Error('Duplicate pool');
   ids.add(id);
   const read=(text,kind)=>{
     if(text==='')return [];
     if(typeof text!=='string')throw Error('Membership keys missing');
     const list=text.split('|').map(part=>{
       const m=/^([19])#([1-9]\d{3,8})#1$/.exec(part);
       if(!m||Number(m[1])!==(kind===1?1:9))throw Error('Invalid reward');
       return Number(m[2]);
     });
     if(list.length>48||new Set(list).size!==list.length)throw Error('Repeated reward');
     return list.sort((a,b)=>a-b);
   };
   const lines=[];
   for(const [name,kind] of Object.entries(kinds)){
     const high=read(row['UP_'+name+'_SSR'],kind),group=read(row['UP_'+name+'_SR'],kind);
     if(group.some(n=>high.includes(n)))throw Error('Conflicting reward');
     if(high.length===1&&group.length)lines.push({id,kind,high:high[0],group});
   }
   // Do not flatten selectors or mixed pools into exclusive limited pools.
   if(lines.length===1)output.push(lines[0]);
 }
 if(!output.length)throw Error('Empty membership table');
 return output.sort((a,b)=>a.id-b.id);
}

// Both regions publish the same item IDs. Require agreement for each
// membership, and a dated event for the actual local region. A source
// update must never silently rewrite a past draw after a pool ID is reused.
export function attachTargets(data,tables,previous,now){
 const key=(region,kind,id)=>region+'/'+kind+'/'+id;
 const index=new Map();
 for(const region of ['cn','jp'])for(const row of tables[region]||[])index.set(key(region,row.kind,row.id),row);
 const old=new Map((previous.events||[]).filter(e=>e.targets).map(e=>[e.occurrence,e]));
 for(const e of data.events){
   if(!e.id||!['cn','jp'].includes(e.region)||e.conflict)continue;
   const prior=old.get(e.occurrence);
   if(prior?.version===e.version&&Date.parse(e.through)+60000<=now){
     e.targets=prior.targets;continue;
   }
   const cn=index.get(key('cn',e.kind,e.id)),jp=index.get(key('jp',e.kind,e.id));
   if(!cn||!jp||cn.high!==jp.high||cn.group.join()!=jp.group.join())continue;
   if(prior&&prior.targets.high!==cn.high)continue;
   e.targets={high:cn.high,group:cn.group};
 }
}
export function targetSummary(event,rewards,rule){
 if(!event?.targets||event.conflict||rewards.some(r=>!r[2]))return;
 const {high,group}=event.targets,kind=event.kind===1?1:9;
 const count=filter=>rewards.reduce((n,r)=>n+(filter(r)?r[5]:0),0);
 const n5=count(r=>r[2]===4),n4=count(r=>r[2]===3);
 const hits=count(r=>r[2]===4&&r[0]===kind&&r[1]===high);
 if(rewards.some(r=>r[2]===4&&r[3]>=0&&Boolean(r[3])!==(r[0]===kind&&r[1]===high))||
    (rule.guaranteed&&n5!==hits))return;
 const four=group.map(id=>({id,hits:count(r=>r[2]===3&&r[0]===kind&&r[1]===id)}));
 return {high,hits,n5,n4,four,any:four.reduce((n,r)=>n+r.hits,0),guaranteed:rule.guaranteed===true,
   ...(rule.rates?.length?{ceiling:rule.rates.length}:{})};
}
