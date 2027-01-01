// Data adapter for Mizuki's existing SearchResult list. The Pagefind
// excerpt renderer expects HTML, so our plain source strings are escaped.
import type { SearchResult } from "@/global";
import shortcuts from "./game-search.json";

const groups: Record<string,string[]> = {
  kibo:["奇波","奇波","キボ"], hero:["角色","角色","キャラ"], anima:["灵子","靈子","アニマ"],
  factor:["因子","因子","因子"], talent:["家园天赋","家園天賦","ホーム特性"], egg:["奇波蛋","奇波蛋","タマゴ"],
  item:["道具","道具","アイテム"], gear:["装备","裝備","装備"],
  achieve:["成就","成就","実績"], reading:["书籍","書籍","書籍"], vehicle:["载具","載具","乗り物"],
  stage:["关卡","關卡","ステージ"],enemy:["敌人","敵人","敵"],food:["料理","料理","料理"]
};
const fold=(s:string)=>s.normalize("NFKC").toLowerCase().replace(/[\s・·.：:／/＃#'’\-]/gu,"");
const plain=(s:string)=>s.replace(/&/g,"&amp;").replace(/</g,"&lt;").replace(/>/g,"&gt;");
const languages=["zh-CN","zh-TW","ja-JP","en-US"];
type Item={book:string,id:number,names:[number,string,string][]};
let index:Promise<Item[]>|undefined;
let expires=0;
function vocabulary(){
  if(index && Date.now()<expires)return index;
  expires=Date.now()+600000;
  index=fetch("/v2/atlas-index",{credentials:"omit",signal:AbortSignal.timeout?.(8000)})
    .then(r=>r.ok?r.json():[]).then(rows=>{
      const entries:Item[]=[];
      if(Array.isArray(rows))for(const row of rows){
        if(!Array.isArray(row)||!Object.hasOwn(groups,row[0])||!Number.isSafeInteger(row[1])||row[1]<1)continue;
        const names:Item["names"]=[];
        for(let i=2;i+1<row.length;i+=2){
          const lang=row[i],value=row[i+1];
          if(!Number.isInteger(lang)||lang<0||lang>4||typeof value!=="string"||!value||value.length>192)continue;
          names.push([lang,value,fold(value)]);
        }
        if(names.length)entries.push({book:row[0],id:row[1],names});
      }
      if(!entries.length)expires=Date.now()+30000;
      return entries;
    }).catch(()=>{expires=Date.now()+30000;return [];});
  return index;
}

export function searchGame(input:string,complete:(rows:SearchResult[])=>void){
  const needle=fold(input.trim().slice(0,100));
  if(!needle){complete([]);return;}
  const page=new URL(location.href);
  const region=["cn","jp","global"].find(r=>r===page.searchParams.get("region"))||"jp";
  const lang=languages.slice(0,3).find(l=>l===page.searchParams.get("lang"))||"zh-CN";
  const edition=languages.find(l=>l===page.searchParams.get("edition"))||lang;
  const ui=languages.indexOf(lang),ed=languages.indexOf(edition);
  const found:{weight:number,entry:SearchResult}[]=[];
  const weight=(term:string)=>term===needle?0:term.startsWith(needle)?2:term.includes(needle)?4:20;
  const add=(rank:number,title:string,summary:string,path:string)=>{
    const link=new URL(path,location.origin);
    if(link.origin!==location.origin)return;
    link.searchParams.set("region",region);
    link.searchParams.set("lang",lang);
    if(link.pathname==="/atlas")link.searchParams.set("edition",edition);
    found.push({weight:rank,entry:{url:link.pathname+link.search+link.hash,meta:{title},excerpt:plain(summary)}});
  };
  const best=()=>found.sort((a,b)=>a.weight-b.weight).slice(0,12).map(x=>x.entry);
  for(const [title,detail,path,tw,dt,ja,dj,...aliases] of shortcuts){
    const names=[title,tw,ja];
    const rank=Math.min(...[...names,...aliases].map(t=>weight(fold(t))));
    if(rank<20)add(rank,names[ui],[detail,dt,dj][ui],path);
  }
  complete(best());
  void vocabulary().then(entries=>{
    for(const {id,book,names} of entries){
      let rank=String(id)===needle?0:20,matched="";
      for(const [,spelling,key] of names){
        const r=weight(key);
        if(r<rank){rank=r;matched=spelling;}
      }
      if(rank===20)continue;
      const title=(names.find(n=>n[0]===ed)||names.find(n=>n[0]===ui)||names[0])[1];
      const other=matched&&title!==matched?matched:names.find(n=>n[0]!==ed&&n[1]!==title)?.[1];
      const detail=[groups[book][ui],"#"+id,other].filter(Boolean).join(" · ");
      const params=new URLSearchParams({book});
      if(book==="reading"){params.set("list","guide");params.set("ref",String(id));}
      else{
        params.set("entry",String(id));
        if(book==="gear")params.set("list","table");
      }
      add(rank+(rank?1:0),title,detail,"/atlas?"+params.toString()+"#entries");
    }
    complete(best());
  });
}


// The existing theme closes the search list after blur. Keep focus inside
// when moving from a text input to a result with a keyboard.
export function searchControls(close:()=>void,restore:(value:string,desktop:boolean)=>void){
  const desktop=document.querySelector<HTMLInputElement>("#search-input-desktop");
  const mobile=document.querySelector<HTMLInputElement>("#search-bar-inside input");
  const panel=document.getElementById("search-panel");
  const toggle=document.getElementById("search-switch");
  const trigger=document.getElementById("search-bar");
  if(!desktop||!mobile||!panel||!toggle||!trigger)return ()=>{};
  const shown=()=>!panel.classList.contains("float-panel-closed");
  const wide=()=>desktop.getClientRects().length>0;
  function expanded(){
    const open=shown();
    panel!.inert=!open;
    for(const el of [desktop!,toggle!]){
      el.setAttribute("aria-expanded",String(open));
      el.setAttribute("aria-controls","search-panel");
    }
  }
  expanded();
  const watch=new MutationObserver(expanded);
  watch.observe(panel,{attributes:true,attributeFilter:["class"]});
  // Mizuki can focus the old input on Back, then move focus into the new
  // article. Focusing a field must not consume its public result label.
  const discard=()=>{
    if(!history.state?.dailySearch)return;
    const {dailySearch:_,...rest}=history.state;
    history.replaceState(rest,"");
  };
  const previous=(isDesktop:boolean)=>{
    const entry=history.state?.dailySearch;
    if(entry?.page!==location.pathname+location.search||typeof entry.name!=="string")return;
    restore(entry.name.slice(0,100),isDesktop);
  };
  // If the player opened search while the previous page was loading,
  // retain that explicit request when Swup finishes its focus handoff.
  let returning=false;
  let requested:HTMLInputElement|null=null;
  const back=()=>{returning=!!history.state?.dailySearch;requested=null;};
  const pointer=(e:PointerEvent)=>{
    requested=returning && e.target instanceof Node ?
      trigger.contains(e.target)?desktop:toggle.contains(e.target)?mobile:null : null;
  };
  const settled=()=>{
    const input=requested;
    returning=false;requested=null;
    if(!input||!input.isConnected || !history.state?.dailySearch)return;
    requestAnimationFrame(()=>{
      if(!history.state?.dailySearch || !input.isConnected)return;
      if(input===mobile && !shown())toggle.click();
      else {previous(input===desktop);input.focus({preventScroll:true});}
    });
  };
  const cancel=()=>{returning=false;requested=null;};
  window.addEventListener("popstate",back);
  document.addEventListener("pointerdown",pointer,true);
  document.addEventListener("swup:visit:end",settled);
  document.addEventListener("swup:visit:abort",cancel);
  for(const el of [desktop,mobile])el.addEventListener("input",discard);
  const focus=()=>previous(true);
  const activate=()=>{
    if(shown()){
      expanded();
      previous(false);
      mobile.focus({preventScroll:true});
    }
  };
  const afterToggle=()=>setTimeout(activate,0);
  desktop.addEventListener("focus",focus);
  toggle.addEventListener("click",afterToggle);
  const keys=(e:KeyboardEvent)=>{
    const target=e.target as HTMLElement;
    if(e.isComposing||e.metaKey||e.altKey||e.ctrlKey||e.shiftKey||
       !panel.contains(target)&&target!==desktop&&target!==toggle)return;
    if(e.key==="Tab")cancel();
    if(e.key==="Escape"){
      cancel();discard();e.preventDefault();
      close();
      (wide()?trigger:toggle).focus({preventScroll:true});
      return;
    }
    const options=Array.from(panel.querySelectorAll<HTMLAnchorElement>("a[href]"));
    if(target===mobile||target===desktop){
      if(!shown()||!options.length)return;
      if(e.key==="Enter"){e.preventDefault();options[0].click();}
      if(e.key==="ArrowDown"){e.preventDefault();options[0].focus();}
    }else if(target.tagName==="A"&&(e.key==="ArrowUp"||e.key==="ArrowDown")){
      e.preventDefault();
      const n=options.indexOf(target as HTMLAnchorElement)+(e.key==="ArrowUp"?-1:1);
      (n<0?(wide()?desktop:mobile):options[Math.min(n,options.length-1)])?.focus();
    }
  };
  const leave=(e:FocusEvent)=>{
    if(shown()&&e.target instanceof Node&&!panel.contains(e.target)&&!trigger.contains(e.target)&&e.target!==toggle)close();
  };
  document.addEventListener("keydown",keys);
  document.addEventListener("focusin",leave);
  return ()=>{
    watch.disconnect();
    cancel();
    window.removeEventListener("popstate",back);
    document.removeEventListener("pointerdown",pointer,true);
    document.removeEventListener("swup:visit:end",settled);
    document.removeEventListener("swup:visit:abort",cancel);
    for(const el of [desktop,mobile])el.removeEventListener("input",discard);
    desktop.removeEventListener("focus",focus);
    toggle.removeEventListener("click",afterToggle);
    document.removeEventListener("keydown",keys);
    document.removeEventListener("focusin",leave);
  };
}

export function rememberSearch(title:string|undefined){
  if(title)history.replaceState({...history.state,dailySearch:{page:location.pathname+location.search,name:title}},"");
}
