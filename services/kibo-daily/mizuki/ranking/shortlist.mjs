import {t,groups,codes,label} from './catalog.mjs';
import {facet,facets,indexed,matches} from './criteria.mjs';
import {node,action} from './private-tools.mjs';

const focus={A:'A01',B:'B01',C:'C05',D:'D01',E:'E01'};
const button='du-btn du-btn-sm du-btn-soft h-auto min-h-9 whitespace-normal';

// Store only public board ids and the selected category, never a query,
// session key, profile, score, individual filter or code entered by hand.
// A new account uses its own signed-in session in the current tab.
const prefix='daily.boards.v1.';
function settings(name,until){
 const key=prefix+name;
 const prefs={saved:new Set(),filter:''};
 try{
   const s=window.sessionStorage;
   for(let i=s.length-1;i>=0;i--){
     const k=s.key(i);
     if(!k?.startsWith(prefix))continue;
     try{if(!(JSON.parse(s.getItem(k))?.until>Date.now()))s.removeItem(k);}
     catch{s.removeItem(k);}
   }
   const val=JSON.parse(s.getItem(key));
   if(Array.isArray(val?.saved))prefs.saved=new Set(val.saved.filter(id=>codes.includes(id)));
   if(val?.filter==='saved'||facets[Number(val?.filter)])prefs.filter=String(val.filter);
 }catch{}
 prefs.write=()=>{
   try{window.sessionStorage.setItem(key,JSON.stringify({saved:[...prefs.saved],filter:prefs.filter,until}));}catch{}
 };
 return prefs;
}
export function picker(root,{lang,region},signal){
 const nav=root.querySelector('[data-program]');
 if(!nav)return ()=>{};
 const tr=s=>t(lang,s);
 const old=nav.querySelector('[data-selector]');
 old?.remove();
 const box=node('div','space-y-2');box.dataset.selector='';
 const form=node('div','flex flex-wrap items-end gap-2');
 const keywords=node('input','du-input w-full');keywords.type='search';keywords.maxLength=64;
 keywords.placeholder=tr('十连、彩词条、多少只再刷…|十連、彩詞條、多少隻再刷…|10連・虹特性・再出現…');
 keywords.autocomplete='off';
 const categories=node('select','du-select w-full');
 for(const [key,name] of [['','全部|全部|すべて'],['saved','收藏|收藏|お気に入り'],...facets.map((v,i)=>[String(i),v])]){
   const option=node('option','',tr(name));option.value=key;categories.append(option);
 }
 for(const [item,caption] of [[keywords,'搜索榜单|搜尋榜單|項目を検索'],[categories,'按用途筛选|依用途篩選|目的で絞り込む']]){
   const text=node('label','du-fieldset min-w-0 grow basis-44');
   text.append(node('span','du-fieldset-legend',tr(caption)),item);form.append(text);
 }
 const status=node('p','text-sm');status.setAttribute('role','status');
 const top=node('div','flex flex-wrap gap-2');
 const sections=[...nav.querySelectorAll('details')].map(el=>{
   const title=el.querySelector('summary [data-family-name]')||el.querySelector('summary'),caption=title.textContent;
   return {el,open:el.open,title,caption};
 });
 const entries=[...nav.querySelectorAll('a[data-comparison],a[data-explanation]')].map(a=>{
   const id=a.dataset.comparison||a.dataset.explanation;
   return {a,id,tags:indexed(id),group:a.closest('details')};
 });
 for(const id of Object.values(focus)){
   const item=entries.find(v=>v.id===id);
   if(!item)continue;
   const a=node('a',button+' no-styling',label(lang,id));a.href=item.a.href;top.append(a);
 }
 const guest=()=>settings('guest.'+region,Date.now()+1800000);
 let prefs=guest(),seq=0;
 const active=()=>keywords.value.trim()||categories.value;
 function filter(){
   const tab=categories.value;
   const visible=new Set();let total=0,first;
   for(const {a,id,tags,group} of entries){
     const yes=(!tab||(tab==='saved'?prefs.saved.has(id):String(facet(id))===tab))&&matches(tags,keywords.value);
     a.hidden=!yes;a.classList.toggle('hidden',!yes);
     if(yes){visible.add(group);first??=a;total++;}
   }
   for(const {el,open,title,caption} of sections){
     el.hidden=!visible.has(el);el.classList.toggle('hidden',el.hidden);
     el.open=active()?visible.has(el):open;
     const count=el.querySelectorAll('a[data-comparison]:not([hidden]),a[data-explanation]:not([hidden])').length;
     const [name,description]=caption.split(' · ');
     title.replaceChildren(name,node('small','',active()?count+tr(' 项匹配| 項符合| 件該当'):description));
     for(const row of el.querySelectorAll('[data-kind]'))row.hidden=!row.querySelector('a[data-explanation]:not([hidden])');
   }
   status.textContent=!active()?'':total?total+tr(' 项| 項| 件'):tab==='saved'?
     tr('没有匹配的收藏。进入具体榜单可收藏。|沒有符合的收藏。進入個別榜單可收藏。|お気に入りがありません。各項目から追加できます。'):
     tr('未找到匹配项，请换个词或重置。|找不到符合項目，請換個詞或重設。|一致する項目がありません。別の語を試してください。');
   top.hidden=!!active();top.classList.toggle('hidden',!!active());
   return first;
 }
 keywords.oninput=filter;
 keywords.onkeydown=e=>{
   if(e.isComposing||e.key!=='Enter')return;
   e.preventDefault();filter()?.focus();
 };
 categories.onchange=()=>{prefs.filter=categories.value;prefs.write();filter();};
 form.append(action(tr('重置|重設|リセット'),()=>{
   keywords.value=categories.value='';categories.onchange();keywords.focus();
 },button));
 box.append(form,status,top);nav.prepend(box);
 const sync=()=>{
   // A bookmarked link can open a single family. A saved filter from a
   // different family must not make every board in the target disappear.
   const hits=entries.some(({id})=>prefs.filter==='saved'?prefs.saved.has(id):String(facet(id))===prefs.filter);
   categories.value=hits?prefs.filter:'';
   filter();
 };sync();
 return async(binding='',until)=>{
   const epoch=++seq;
   if(!binding){prefs=guest();keywords.value='';sync();return;}
   const name=await sessionAlias(binding);
   if(signal.aborted||seq!==epoch)return;
   prefs=settings(name+'.'+region,until);sync();
 };
}
async function sessionAlias(binding){
 if(!window.crypto?.subtle)return 'ephemeral.'+Math.random();
 const d=await crypto.subtle.digest('SHA-256',new TextEncoder().encode('board preferences/'+binding));
 return Array.from(new Uint8Array(d,0,12),v=>v.toString(16).padStart(2,'0')).join('');
}
export function favorite(root,{lang,region},signal){
 const more=root.querySelector('[data-comparison]:not(a)');
 const id=new URL(location.href).searchParams.get('code');
 if(!more||!codes.includes(id))return ()=>{};
 const tr=s=>t(lang,s);
 const guest=()=>settings('guest.'+region,Date.now()+1800000);
 let prefs=guest(),seq=0;
 const btn=action('',()=>{
   if(prefs.saved.has(id))prefs.saved.delete(id);else prefs.saved.add(id);
   if(!prefs.saved.size&&prefs.filter==='saved')prefs.filter='';
   prefs.write();sync();
 },button+' me-2');
 btn.dataset.bookmark=id;
 function sync(){
   const saved=prefs.saved.has(id);
   btn.setAttribute('aria-pressed',String(saved));
   btn.textContent=tr(saved?'取消收藏|取消收藏|お気に入り解除':'收藏本榜|收藏此榜|お気に入りに追加');
 }
 more.querySelector('[data-bookmark]')?.remove();(more.querySelector('.board-context')||more).append(btn);sync();
 return async(binding='',until)=>{
   const epoch=++seq;
   if(!binding){prefs=guest();sync();return;}
   const name=await sessionAlias(binding);
   if(signal.aborted||seq!==epoch)return;
   prefs=settings(name+'.'+region,until);sync();
 };
}

export function highlights(mount,lang,list,move){
 const tr=s=>t(lang,s);
 if(!list.length)return;
 const bar=node('div','flex flex-wrap gap-2');
 for(const r of list){
   const text=tr(groups[r.code[0]])+' · '+label(lang,r.code)+' · '+(r.tied>1?tr('并列 |並列 |同率 '):'')+r.rank+' / '+r.n;
   const link=action(text,()=>move(r),button);link.dataset.peak=r.code;bar.append(link);
 }
 mount.append(node('p','text-sm',tr('各类最高组内分位 · 选择查看成绩|各類最高組內百分位 · 選擇查看成績|カテゴリ別の最高百分位・選択して記録を確認')),bar);
}
