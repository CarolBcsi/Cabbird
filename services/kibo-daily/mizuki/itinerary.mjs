// Use the existing Mizuki supply disclosure and daisyUI List, Join,
// Checkbox and Button. The source checkboxes remain the single owner of
// completion, including folio selection, reset and the player's save choice.
import {node,action} from './ranking/private-tools.mjs';
import {t} from './ranking/catalog.mjs';
import {reorder,reserve} from './supply-engine.mjs';

const label={
 today:'今天可做|今天可做|今日できること',wait:'等开放|等開放|開催待ち',
 check:'缺来源或开放时间|缺來源或開放時間|入手先・開催日未確認',
 need:'还需备料|還需備料|素材が不足',done:'已勾选|已勾選|チェック済み'
};
export function calendarItems(data,region){
 if(!data||data.region!==region||!Array.isArray(data.events))return [];
 return data.events.filter(e=>e.market===region&&e.phase!=='closed').map(e=>({
   key:'pool-'+(e.occurrence||e.kind+'-'+e.name),
   title:e.name,when:e.start?.replace('T',' ').slice(0,16),
   bucket:data.stale?'check':e.phase==='active'?'today':e.phase==='next'&&e.start?'wait':'check'
 }));
}
export function itinerary(root,signal){
 const area=root.querySelector('#routine[data-agenda]');
 const tasks=area?.querySelector('#tasks');
 if(!tasks||area.querySelector('#priorities'))return;
 const lang=root.lang,region=area.dataset.agenda,tr=s=>t(lang,s);
 const title=tr('今天先做什么|今天先做什麼|今日の予定');
 const shell=node('details','not-prose du-collapse du-collapse-arrow bg-brand-soft my-3 scroll-mt-28 min-w-0');
 shell.id='priorities';
 const head=node('summary','du-collapse-title font-semibold cursor-pointer',title);
 const body=node('div','du-collapse-content min-w-0 space-y-3');
 const live=node('p','text-sm');live.setAttribute('role','status');
 const tabs=node('div','flex flex-wrap gap-2 items-center');
 const list=node('ol','du-list bg-base-100 rounded-box min-w-0');
 const note=node('p','text-sm',tr('勾选和原清单同步。拖动或用 Alt + ↑ ↓ 在组内调序，本页签按服区与记录页保存。|勾選和原清單同步。拖曳或用 Alt + ↑ ↓ 在組內調序，此分頁依伺服器與紀錄頁保存。|元のチェック表と連動します。ドラッグか Alt + ↑ ↓ で順番を変更。サーバーとシートごとにこのタブで保存します。'));
 const folio=area.querySelector('[data-folio]');
 const books=()=>['kibo','agenda',region,folio?.value||'1'].join(':');
 const sheet=[...area.querySelectorAll('[data-sheet] [data-ink]')].filter(field=>/^g(3|5|8|9|10)-/.test(field.dataset.ink));
 const readTasks=()=>sheet.map(field=>{
   const group=field.closest('[data-sheet]');
   return {field,key:field.dataset.ink,title:field.closest('label').textContent.trim(),
     detail:group.querySelector('h4')?.textContent,href:field.closest('.agenda-row')?.querySelector('a')?.href,
     bucket:field.checked?'done':/^g(9|10)-/.test(field.dataset.ink)?'check':'today'};
 });
 const href=calc=>'/atlas?'+new URLSearchParams({region,lang,book:'tools',calc,edition:new URLSearchParams(location.search).get('edition')||lang});
 const supplies=node('a','du-link du-link-hover',tr('制作备料|製作備料|製作材料'));
 supplies.href=href('make')+'#supplies';
 const allocations=[];
 try{
   const code=sessionStorage.getItem('kibo:craft-active:'+region);
   if(code&&code.startsWith('kibo:craft:'+region+':')){
     const {queue,inventory}=JSON.parse(sessionStorage.getItem(code));
     const {jobs}=reserve(queue,inventory);
     queue.forEach((q,i)=>{
       const job=jobs[i],names=new Map(q.names);
       const absent=job.lines.filter(r=>r.short);
       const url=new URL(href('make'),location.href);
       url.searchParams.set('recipe',q.id);url.searchParams.set('method',q.method);
       url.searchParams.set('edition',q.edition==='jp'?'ja-JP':'zh-CN');
       allocations.push({key:'supply-'+q.method+'-'+q.id+'-'+i,title:q.title+' × '+q.quantity,
         detail:job.ready?tr('材料齐全，制作前确认工位和解锁条件|材料齊全，製作前確認工位和解鎖條件|素材は準備済みです。設備・解放条件をご確認ください'):
           absent.map(r=>(names.get(r.id)||'#'+r.id)+' × '+r.short).join(' · '),
         href:url.pathname+url.search+'#supplies',bucket:job.ready?'today':absent.some(r=>!names.has(r.id))?'check':'need'});
     });
   }
 }catch{}
 let selection='today',drag=null,pools=[],saved=true;
 const move=(items,from,to,focus)=>{
   if(to<0||to>=items.length||from===to)return;
   reorder(items,from,to);
   const ids=items.map(x=>x.key);
   try{
     const keys=[...new Set([...ids,...order().filter(k=>!ids.includes(k))])].slice(0,128);
     sessionStorage.setItem(books(),JSON.stringify(keys));saved=true;
   }catch{saved=false}
   local=ids;
   paint();
   list.children[to]?.querySelector(focus||'button:not(:disabled)')?.focus();
 };
 let local=[];
 function order(){
   try{
     const x=JSON.parse(sessionStorage.getItem(books()));
     if(Array.isArray(x)&&x.length<=128&&x.every(k=>typeof k==='string'))return x;
   }catch{}
   return local;
 }
 const draw=()=>{
   const items=[...readTasks(),...allocations,...pools];
   const ids=order();
   const index=x=>ids.includes(x.key)?ids.indexOf(x.key):999;
   return items.sort((a,b)=>index(a)-index(b));
 };
 function paint(){
   const all=draw(),items=all.filter(x=>x.bucket===selection);
   for(const [kind,button] of buttons){
     const n=all.filter(x=>x.bucket===kind).length;
     button.textContent=tr(label[kind])+' '+n;
     button.setAttribute('aria-pressed',String(selection===kind));
     button.classList.toggle('du-btn-primary',selection===kind);
   }
   head.textContent=title+' · '+tr(label.today)+' '+all.filter(x=>x.bucket==='today').length;
   live.textContent=!saved?tr('顺序未保存|順序未儲存|順番は保存されていません'):items.length?'':tr('这一组暂无项目|這一組暫無項目|この項目はありません');
   list.replaceChildren();
   items.forEach((entry,i)=>{
     const row=node('li','du-list-row min-w-0');
     row.draggable=true;row.dataset.priority=entry.key;
     row.ondragstart=e=>{drag=i;e.dataTransfer.setData('text/plain',String(i+1))};
     row.ondragend=()=>{drag=null};
     row.ondragover=e=>{if(drag!==null)e.preventDefault()};
     row.ondrop=e=>{if(drag!==null){e.preventDefault();move(items,drag,i);drag=null}};
     row.onkeydown=e=>{
       if(e.altKey&&['ArrowUp','ArrowDown'].includes(e.key)){
         e.preventDefault();move(items,i,i+(e.key==='ArrowUp'?-1:1));
       }
     };
     const col=node('div','du-list-col-grow col-span-full min-w-0 break-words space-y-1');
     const top=node(entry.field?'label':'span','flex flex-wrap gap-2 items-center min-w-0 max-w-full');
     if(entry.field){
       const mark=node('input','du-checkbox max-w-full min-w-0');mark.type='checkbox';
       mark.checked=entry.field.checked;
       mark.onchange=()=>{
         entry.field.click();
         queueMicrotask(()=>{(list.children[Math.min(i,list.children.length-1)]?.querySelector('input,button:not(:disabled),a')||buttons.get(selection)).focus({preventScroll:true})});
       };
       top.append(mark);
     }
     top.append(node('span','font-medium',entry.title));col.append(top);
     if(entry.detail||entry.when)col.append(node('p','text-sm',entry.detail||entry.when));
     const tools=node('div','flex flex-wrap gap-1');
     for(const [caption,d] of [['上移|上移|上へ',-1],['下移|下移|下へ',1]]){
       const b=action(tr(caption),()=>move(items,i,i+d),'du-btn du-btn-soft du-btn-sm');
       b.disabled=i+d<0||i+d>=items.length;b.setAttribute('aria-label',tr(caption)+' · '+entry.title);
       tools.append(b);
     }
     if(entry.href){
       const a=node('a','du-btn du-btn-ghost du-btn-sm no-styling',tr('查看详情|查看詳情|詳細を見る'));
       a.href=entry.href;tools.append(a);
     }
     col.append(tools);row.append(col);list.append(row);
   });
 }
 const buttons=new Map(Object.keys(label).map(k=>{
    const button=action('',()=>{selection=k;paint()},'du-btn du-btn-soft du-btn-sm h-auto py-2 whitespace-normal');
    tabs.append(button);return [k,button];
 }));
 body.append(note,tabs,live,list,supplies);shell.append(head,body);tasks.before(shell);
 area.addEventListener('change',e=>{
   if(shell.contains(e.target))return;
   if(e.target===folio)local=[];
   queueMicrotask(paint);
 },{signal});
 area.addEventListener('reset',()=>queueMicrotask(paint),{signal});
 paint();
 let next=0;
 async function refresh(){
   if(!shell.open||Date.now()<next||signal.aborted)return;
   next=Date.now()+60000;
   try{
     const r=await fetch('/v3/pools?region='+region,{signal});
     if(!r.ok)return;
     const data=await r.json();
     if(signal.aborted)return;
     pools=calendarItems(data,region).map(p=>({...p,href:'/draws?'+new URLSearchParams({region,lang})}));
     if(shell.open&&!list.contains(document.activeElement)&&drag===null)paint();
   }catch{}
 }
 shell.addEventListener('toggle',refresh,{signal});
 addEventListener('pageshow',refresh,{signal});
 document.addEventListener('visibilitychange',()=>{if(!document.hidden)refresh()},{signal});
 if(location.hash==='#priorities')shell.open=true;
}
