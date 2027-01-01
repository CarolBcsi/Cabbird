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

export function validate(book) {
  if(!/^[a-f0-9]{16}$/.test(book?.rules?.revision)||!/^[a-f0-9]{64}$/.test(book.digest)||
     Object.keys(book.rules.pets||{}).length<100||Object.keys(book.rules.eggs||{}).length<20||
     Object.keys(book.rules.factors||{}).length<100)throw new Error('Incomplete catalog');
  for(const lang of locales) {
    const items=Object.entries(book.names?.[lang]||{});
    if(items.length<100||items.some(([k,v])=>!(/^\d+$/.test(k)&&typeof v==='string'&&v&&v.length<300)))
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
  const previous=await json(current).then(validate).then(v=>v.extractor===extractor?v:null).catch(()=>null);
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
          const data=await projection(stage,digest);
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
