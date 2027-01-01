// Keep Mizuki's exact cascade (including Astro's interspersed inline rules).
// Publish colocated, content-addressed CSS runs so relative asset URLs survive.
// A script, media condition, nonce or other node always starts a new run.
import {createHash} from 'node:crypto';
import {readFileSync,writeFileSync,readdirSync,existsSync} from 'node:fs';
import {resolve} from 'node:path';

export function optimizeTheme(theme){
  const dist=resolve(theme,'dist'), assets=resolve(dist,'_astro');
  const output=new Set(),imports=new Map();
  let pages=0,links=0,runs=0;
  function coalesce(run){
    const sources=[];
    let linksInRun=0;
    const tokens=/<link rel="stylesheet" href="\/_astro\/([\w.-]+\.css)">|<style>([\s\S]*?)<\/style>/g;
    for (const [,name,inline] of run.matchAll(tokens)){
      if(name) linksInRun++;
      // Don't relocate relative references or combine sheets with a preamble.
      if(!name && /url\(\s*["']?(?!["'/]|data:|https?:)/i.test(inline)) return run;
      const css=name?readFileSync(resolve(assets,name),'utf8'):inline;
      if(/@(?:charset|namespace|import)\b/i.test(css))return run;
      sources.push(css);
    }
    if(linksInRun<2)return run;
    const bytes=sources.join('\n')+'\n';
    const name='theme.'+createHash('sha256').update(bytes).digest('hex').slice(0,20)+'.css';
    if(!output.has(name))writeFileSync(resolve(assets,name),bytes);
    output.add(name);
    links+=linksInRun;
    runs++;
    return '<link rel="stylesheet" href="/_astro/'+name+'">\n';
  }
  // Request the same static module graph in parallel. Leave on-demand
  // imports (maps, charts, transfer tools) fully lazy.
  function visit(name,seen){
    if(seen.has(name)||seen.size>=32||!existsSync(resolve(assets,name)))return;
    seen.add(name);
    if(!imports.has(name)){
      const code=readFileSync(resolve(assets,name),'utf8');
      imports.set(name,[...code.matchAll(/\bimport\s*(?:[^"'();]*?\bfrom\s*)?["']\.\/([\w.-]+\.js)["']/g)].map(m=>m[1]));
    }
    for(const next of imports.get(name))visit(next,seen);
  }
  for (const file of readdirSync(dist,{recursive:true})){
    if(!file.endsWith('.html')||file.startsWith('pagefind'))continue;
    const path=resolve(dist,file);
    const source=readFileSync(path,'utf8');
    const end=source.indexOf('</head>');
    if(end<=0||source.includes('rel="modulepreload" data-mizuki'))continue;
    const body=source.slice(end),seen=new Set();
    for(const [,name] of source.matchAll(/<script type="module" src="\/_astro\/([\w.-]+\.js)">/g))visit(name,seen);
    const head=source.slice(0,end)
      .replace(/<link rel="preload" href="\/_astro\/fonts\/[\w.-]+\.woff2" as="font" type="font\/woff2" crossorigin>/g,'')
      .replace(/(?:(?:<link rel="stylesheet" href="\/_astro\/[\w.-]+\.css">|<style>[\s\S]*?<\/style>)\s*)+/g,coalesce);
    const hints=[...seen].filter(name=>!head.includes('href="/_astro/'+name+'"'))
      .map(name=>'<link rel="modulepreload" data-mizuki href="/_astro/'+name+'">').join('');
    writeFileSync(path,head+hints+body);
    pages++;
  }
  console.log('Mizuki static delivery',{pages,links,runs,files:output.size});
}
