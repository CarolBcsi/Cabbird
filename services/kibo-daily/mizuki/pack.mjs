import {readFileSync, writeFileSync, copyFileSync, mkdirSync, existsSync} from 'node:fs';
import {execFileSync} from 'node:child_process';
import {fileURLToPath} from 'node:url';

process.chdir(fileURLToPath(new URL('.', import.meta.url)));
mkdirSync('dist', {recursive:true});
execFileSync(process.execPath,['node_modules/@tailwindcss/cli/dist/index.mjs','-i','bindings.css','-o','dist/components.css','--minify'], {stdio:'inherit'});
// Confine component utilities to the report.
const css=readFileSync('dist/components.css','utf8');
writeFileSync('dist/components.css','@scope ([data-daily],[data-journal]:not(:has([data-daily]))) to ([data-theme-post]) {\n'+css+'\n}\n');
for(const [file, dest] of Object.entries({
  'html-to-image/dist/html-to-image.js':'html-to-image.js','chart.js/dist/chart.umd.min.js':'charts.js',
  'leaflet/dist/leaflet.js':'leaflet.js','leaflet/dist/leaflet.css':'leaflet.css',
  'leaflet/dist/images/marker-icon.png':'images/marker-icon.png',
  'leaflet/dist/images/marker-icon-2x.png':'images/marker-icon-2x.png',
  'leaflet/dist/images/marker-shadow.png':'images/marker-shadow.png',
  'leaflet/dist/images/layers.png':'images/layers.png',
  'leaflet/dist/images/layers-2x.png':'images/layers-2x.png',
})){
  mkdirSync('dist/images',{recursive:true});
  copyFileSync('node_modules/'+file,'dist/'+dest);
}
for(const pkg of ['lucide-react','chart.js','daisyui','cheerio','leaflet','tailwindcss','html-to-image']){
  const license=['LICENSE','LICENSE.md','LICENSE.txt','LICENSE-MIT','LICENSE-MIT.txt'].find(name=>existsSync('node_modules/'+pkg+'/'+name));
  if (!license) throw new Error('Missing license '+pkg);
  copyFileSync('node_modules/'+pkg+'/'+license,'dist/'+pkg+'-LICENSE.txt');
}
copyFileSync('client.mjs','dist/client.mjs');
copyFileSync('theme-text.mjs','dist/theme-text.mjs');
copyFileSync('catalog-text.mjs','dist/catalog-text.mjs');
writeFileSync('dist/lucian-shell.css',['shell','navigation'].map(
  section=>readFileSync('vendor/lucian/'+section+'.css','utf8')).join('\n'));


await import('./state-engine.mjs');
const {build}=await import('esbuild');
await build({entryPoints:['vendor/lucian/parts.mjs'],outfile:'dist/lucian.mjs',format:'esm',bundle:true,
    minify:true,platform:'browser',target:'es2022',legalComments:'eof'});
await build({entryPoints:['supply.mjs'],outfile:'dist/supply.mjs',format:'esm',bundle:true,
    minify:true,platform:'browser',target:'es2022',legalComments:'eof'});
await build({entryPoints:['ranking/team.mjs'],outfile:'dist/team.mjs',format:'esm',bundle:true,
    minify:true,platform:'browser',target:'es2022',legalComments:'eof'});
await build({entryPoints:['ranking/fitting.mjs'],outfile:'dist/fitting.mjs',format:'esm',bundle:true,
    minify:true,platform:'browser',target:'es2022',legalComments:'eof'});
await build({entryPoints:['memory-plan.mjs'],outfile:'dist/memory-plan.mjs',format:'esm',bundle:true,
    minify:true,platform:'browser',target:'es2022',legalComments:'eof'});
// Parse only the local, versioned layout constants used by the native writer.
const source=readFileSync('../../../plugins/SpecialKiboDaily/rank_templates.hpp','utf8');
const sheets=JSON.parse(source.match(/R"layout\(([\s\S]+?)\)layout"/)[1]);
await build({entryPoints:['ranking/personal.mjs'],define:{__SCORE_TEMPLATES__:JSON.stringify(sheets)},outfile:'dist/personal.mjs',format:'esm',bundle:true,
    minify:true,platform:'browser',target:'es2022',legalComments:'eof'});
await build({
  entryPoints:['table-entry.tsx'],outfile:'dist/data-table.mjs',format:'esm',bundle:true,
  jsx:'automatic',minify:true,platform:'browser',target:'es2022',legalComments:'eof',
  alias:{'@':fileURLToPath(new URL('vendor/miyuki/',import.meta.url))}
});
for(const lib of ['miyuki','lucian','shadcn','showcase'])copyFileSync('vendor/'+lib+'/LICENSE','dist/'+lib+'-LICENSE.txt');
await build({
  entryPoints:['table-ssr.tsx'],outfile:'.cache/table-ssr.mjs',format:'esm',bundle:true,
  packages:'external',jsx:'automatic',minify:true,platform:'node',target:'node22',
  alias:{'@':fileURLToPath(new URL('vendor/miyuki/',import.meta.url))}
});
