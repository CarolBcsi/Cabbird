// Partition Mizuki's OFL Zen Maru Gothic Medium at build time. Retain the
// original family, every mapped character and the system CJK fallback. Only
// public checked-in messages and public theme pages influence the split.
import {readFileSync,readdirSync,writeFileSync} from 'node:fs';
import {createHash} from 'node:crypto';
import {resolve} from 'node:path';
import {Face,Blob} from 'harfbuzzjs';
import subsetFont from 'subset-font';

function ranges(points){
  const runs=[];
  for(const value of points){
    const last=runs.at(-1);
    if(last&&last[1]+1===value)last[1]=value;
    else runs.push([value,value]);
  }
  return runs.map(([a,b])=>'U+'+a.toString(16)+(b===a?'':'-'+b.toString(16))).join(',');
}
function digest(bytes){
  return createHash('sha256').update(bytes).digest('hex').slice(0,20);
}

export async function themeFonts(theme){
  const dist=resolve(theme,'dist'),out=resolve(dist,'_astro/fonts');
  const original=readFileSync(resolve(theme,'src/assets/fonts/ZenMaruGothic-Medium.ttf'));
  const face=new Face(new Blob(original.buffer.slice(original.byteOffset,original.byteOffset+original.byteLength)));
  const names=[0,1,13,14].map(id=>face.getName(id,'en'));
  if(!names[1]?.includes('Zen Maru Gothic')||!names[2]?.includes('Open Font License'))throw Error('Review Mizuki font licence');
  const points=Array.from(face.collectUnicodes()).sort((a,b)=>a-b);
  const ui=new Set(),more=new Set(),sheets=[];
  const pages=readdirSync(dist,{recursive:true}).filter(k=>k.endsWith('.html')&&!k.startsWith('pagefind'));
  for(const k of pages){
    const file=resolve(dist,k),source=readFileSync(file,'utf8');
    const text=source.replace(/<(script|style)\b[^>]*>[\s\S]*?<\/\1>|<[^>]*>/gi,'');
    for(const c of text)(k==='index.html'?ui:more).add(c.codePointAt(0));
    sheets.push({file,source});
  }
  for(const file of ['theme-text.mjs','render.mjs','ranking/catalog.mjs','../web/page.cpp','../web/acquisitions.inc','../web/news_desk.inc']){
    for(const c of readFileSync(new URL(file,import.meta.url),'utf8'))more.add(c.codePointAt(0));
  }
  const groups=[[],[],[],[]];
  for(const cp of points)groups[cp<0x3100||cp>=0xff00?0:ui.has(cp)?1:more.has(cp)?2:3].push(cp);
  const declarations=[];
  const family='ZenMaruGothic-Medium-'+digest(original);
  for(const [index,group] of groups.entries()){
    if(!group.length)continue;
    const bytes=await subsetFont(original,String.fromCodePoint(...group),{targetFormat:'woff2',preserveNameIds:[0,1,2,3,4,5,6,13,14]});
    const name=digest(bytes)+'.woff2';
    writeFileSync(resolve(out,name),bytes);
    // An uncommon ideograph must not pull the entire 1.2 MB tail into
    // the initial frame. Use the theme's system CJK face before the tail.
    const label=index===3?family+'-fallback':family;
    declarations.push('@font-face{font-family:'+label+';src:url("./'+name+'") format("woff2");font-display:swap;font-weight:500;font-style:normal;'+('unicode-range:'+ranges(group))+'}');
  }
  const css=declarations.join('\n')+'\n:root{--font-body:'+family+',var(--font-cjk,system-ui),'+family+'-fallback}';
  const basename='zen-'+digest(css)+'.css';
  writeFileSync(resolve(out,basename),css);
  writeFileSync(resolve(out,'ZenMaruGothic-LICENSE.txt'),names[0]+'\n'+readFileSync(new URL('./vendor/zen-maru/OFL.txt',import.meta.url),'utf8'));
  let replaced=0;
  for(const {file,source} of sheets){
    const replacedSource=source.replace(/<style>@font-face\{font-family:ZenMaruGothic-Medium-[^<]+--font-body:[^<]+<\/style>/g,
      '<link rel="stylesheet" href="/_astro/fonts/'+basename+'">');
    if(source!==replacedSource){writeFileSync(file,replacedSource);replaced++;}
  }
  if(!replaced&&!sheets.some(p=>p.source.includes('/_astro/fonts/'+basename)))throw Error('Check Mizuki font declaration');
  console.log('Mizuki font coverage',points.length,groups.map(g=>g.length),replaced);
}

