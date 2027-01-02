// Use only the theme's locked Iconify packages, including the original
// per-set attribution metadata. Do not load an unpinned runtime from a CDN.
import {readFileSync,readdirSync,writeFileSync,copyFileSync} from 'node:fs';
import {resolve} from 'node:path';
import {getIcons} from '@iconify/utils';
import {optimizeTheme} from './delivery.mjs';
const theme=resolve(process.argv[2]);
import {themeFonts} from './font-delivery.mjs';
optimizeTheme(theme);
await themeFonts(theme);
const sets=resolve(theme,'node_modules/@iconify-json');
const keys=readdirSync(sets).filter(c=>!c.startsWith('.'));
const matcher=new RegExp('(?:^|[^a-z0-9-])('+keys.join('|')+'):([a-z0-9-]+)','g');
const icons={}, notices=[];
for (const file of readdirSync(resolve(theme,'dist'),{recursive:true})) {
  if (!/\.(?:js|html)$/.test(file) || file.startsWith('pagefind')) continue;
  const text=readFileSync(resolve(theme,'dist',file),'utf8');
  for (const [,prefix,name] of text.matchAll(matcher)) (icons[prefix]??=new Set()).add(name);
}
const preload=[];
for(const [key,names] of Object.entries(icons)){
  const icons=JSON.parse(readFileSync(resolve(sets,key,'icons.json'),'utf8'));
  const small=getIcons(icons,[...names].sort(),true);
  if (!small || !Object.keys(small.icons).length) continue;
  preload.push(small);
  notices.push({set:key,source:icons.info||JSON.parse(readFileSync(resolve(sets,key,'info.json'),'utf8'))});
}
if (!preload.length) throw new Error('Icon index not found');
writeFileSync('dist/icon-data.js','window.IconifyPreload='+JSON.stringify(preload)+';');
writeFileSync('dist/icons-LICENSE.txt',JSON.stringify(notices,null,2));
copyFileSync('node_modules/iconify-icon/dist/iconify-icon.min.js','dist/iconify-icon.min.js');
copyFileSync('node_modules/iconify-icon/license.txt','dist/iconify-icon-LICENSE.txt');
console.log('Local theme icons',preload.map(i=>[i.prefix,Object.keys(i.icons).length]));
