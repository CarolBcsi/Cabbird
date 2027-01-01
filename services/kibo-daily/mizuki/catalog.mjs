import {execFile} from 'node:child_process';
import {promisify} from 'node:util';
import {readFile,stat,mkdir,rename,writeFile,cp} from 'node:fs/promises';
import {join,resolve} from 'node:path';
import {fileURLToPath} from 'node:url';
import {createHash} from 'node:crypto';

const run=promisify(execFile);
const locales=['zh-CN','zh-TW','ja-JP','en-US'];
const script=name=>fileURLToPath(new URL(name,import.meta.url));

// External downloads and projections have no need for database or deployment settings.
export function publicEnvironment(env=process.env) {
  return Object.fromEntries(['PATH','Path','SystemRoot','WINDIR','TEMP','TMP','LANG','LC_ALL','SSL_CERT_FILE']
    .filter(key=>env[key]).map(key=>[key,env[key]]));
}

// Baseline from the reviewed publication. Never allow a failed source to
// remove an entire feature (including the smallest one, the three recipes).
const minimum = {pets:200,eggs:80,factors:200,talents:90,weapons:16,souls:70,gear:120,
  heroes:20,actorInfo:20,animaInfo:70,petInfo:180,weaponValues:20,recipes:3};
export function validate(book,prior) {
  if(!/^[a-f0-9]{16}$/.test(book?.rules?.revision)||!/^[a-f0-9]{64}$/.test(book.digest))
    throw new Error('Incomplete catalog');
  const rules=book.rules;
  function coverage(current,previous,floor,name) {
    if(!current||typeof current!=='object'||Array.isArray(current)||
       Object.keys(current).length<floor||Object.keys(current).some(k=>!/^\d+$/.test(k)||current[k]==null))
      throw new Error('Incomplete catalog: '+name);
    // Check overlap in addition to size. A replaced key column can have
    // the right length but refer to a different set of entities.
    if(previous){
      const ids=Object.keys(previous);
      if(ids.filter(k=>Object.hasOwn(current,k)).length<ids.length*0.9)
        throw new Error('Reference coverage lost: '+name);
    }
  }
  for(const [name,floor] of Object.entries(minimum))coverage(rules[name],prior?.rules?.[name],floor,name);
  for(const [id,actor] of Object.entries(rules.heroes)) {
    if(!Array.isArray(rules.actorInfo[id]?.elements)||!actor.equipment||
       !Array.isArray(actor.primary)||!Array.isArray(actor.alternate)||!Array.isArray(actor.partners))
      throw new Error('Missing fitting fields');
  }
  for(const recipe of Object.values(rules.recipes)) {
    if(!Number.isSafeInteger(recipe.output)||recipe.output<=0||!recipe.costs?.length||
       !recipe.costs.every(row=>Array.isArray(row)&&row.length===2&&row.every(n=>Number.isSafeInteger(n)&&n>0)))
      throw new Error('Invalid material reference');
  }
  for(const lang of locales) {
    const names=book.names?.[lang];
    coverage(names,prior?.names?.[lang],1000,lang);
    if(Object.values(names).some(v=>typeof v!=='string'||!v.trim()||v.length>=300))
      throw new Error('Incomplete names');
  }
  return book;
}

async function json(path) {
  return JSON.parse(await readFile(path,'utf8'));
}
export async function projection(dir,digest) {
  const names={};
  for(const lang of locales)names[lang]=await json(join(dir,'names-'+lang+'.json'));
  return validate({digest,names,rules:await json(join(dir,'rulebook.json'))});
}

export async function watchCatalog({source,dir,theme,publish,env=publicEnvironment(),period=5*60000}) {
  const stage=resolve(dir,'reference-stage'), current=resolve(dir,'reference.json');
  const pictures=resolve(dir,'portraits');
  // An unchanged upstream snapshot can yield new data after a deployment.
  // Never revive an earlier projection under a newer reader.
  const revision=createHash('sha256');
  for(const file of ['labels.py','rulebook.py'])revision.update(await readFile(script(file)));
  const extractor=revision.digest('hex');
  const released=await projection(join(theme,'game'),'0'.repeat(64));
  const previous=await json(current).then(v=>validate(v,released)).then(v=>v.extractor===extractor?v:null).catch(()=>null);
  let active=previous;
  if(active)publish(active);
  let stamp='',timer;
  const stop=new AbortController();
  const execute=(name,args,ms)=>run(process.platform==='win32'?'python':'python3',
    ['-B',script(name),...args],{env,windowsHide:true,timeout:ms,signal:stop.signal});
  let artChecked=0;
  const tick=async()=>{
    try{
      const m=await stat(source);
      const id=m.mtimeMs+'-'+m.size;
      if(m.size>128*1024*1024)throw new Error('Catalog exceeds limit');
      if(stamp!==id) {
        const digest=createHash('sha256').update(await readFile(source)).digest('hex');
        if(digest!==active?.digest){
          await mkdir(stage,{recursive:true});
          await execute('labels.py',[source,stage],90000);
          const data=validate(await projection(stage,digest),active||released);
          if(active)validate(data,released);
          data.extractor=extractor;
          // An update may have completed while the worker was reading.
          if(createHash('sha256').update(await readFile(source)).digest('hex')!==digest)return;
          await writeFile(current+'.tmp',JSON.stringify(data),{mode:0o600});
          await rename(current+'.tmp',current);
          publish(data);
          active=data;
          console.log('Catalog reference updated',data.rules.revision);
        }
        stamp=id;
      }
      if(Date.now()-artChecked>=6*3600000){
        artChecked=Date.now();
        if(!await stat(join(pictures,'sources.json')).catch(()=>null))
          await cp(join(theme,'game/portraits'),pictures,{recursive:true,force:false});
        await execute('portraits.py',[source,pictures],900000);
      }
    }catch(e){
      if(e.code!=='ENOENT'&&!stop.signal.aborted)console.warn('Catalog retained',e.code||e.name);
    }finally{
      if(!stop.signal.aborted)timer=setTimeout(tick,period).unref();
    }
  };
  timer=setTimeout(tick,10000).unref();
  return ()=>{stop.abort();clearTimeout(timer);};
}
