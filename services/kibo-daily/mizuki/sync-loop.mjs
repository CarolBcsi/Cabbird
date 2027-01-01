// The service owns a single refresh loop. HTTP requests never trigger a
// remote fetch. Parsing and validating upstream documents runs off the
// gateway thread, and only a complete file is published.
import {livePolicy} from './ranking/controls.mjs';
import {publicEnvironment} from './catalog.mjs';
import {execFile} from 'node:child_process';
import {readFile} from 'node:fs/promises';
import {fileURLToPath} from 'node:url';
import {join} from 'node:path';
import {promisify} from 'node:util';

const exec=promisify(execFile);
const worker=fileURLToPath(new URL('refresh-pools.mjs',import.meta.url));
const minute=60000;
export function delay(state, now=Date.now(), failures=0) {
  const last=Date.parse(state?.checkedAt||'');
  if(!Number.isFinite(last)||last>now+minute) return 0;
  const close=state?.events?.some(e=>[e.start,e.through].some(v=>Math.abs(now-Date.parse(v))<6*3600000));
  const degraded=state?.errors?.length>0;
  // One failed feed uses its own backoff. It must not stretch every
  // healthy region's 20-minute rollover check to six hours.
  const minutes=degraded&&state.retry?Math.min(close?20:120,
    ...Object.values(state.retry).map(x=>Math.max(15,Math.ceil((x.after-last)/minute)))):degraded?Math.min(360,30*2**Math.min(failures,4)):close?20:120;
  return Math.max(0,last+minutes*minute-now);
}
async function run(folder,signal) {
  const paused=(await livePolicy(folder)()).sources.join(',');
  await exec(process.execPath,[worker,folder],{env:{...publicEnvironment(),MIZUKI_PAUSE:paused},windowsHide:true,timeout:360000,signal});
}
export function syncLoop(folder,{refresh=run,clock=Date.now,schedule=setTimeout,log=console.log}={}) {
  let timer,failures=0;
  const abort=new AbortController();
  const state=()=>readFile(join(folder,'calendar.json'),'utf8').then(JSON.parse).catch(()=>null);
  const plan=(ms)=>{
    if(!abort.signal.aborted) timer=schedule(poll,Math.max(ms,1000));
  };
  const poll=async()=>{
    if(abort.signal.aborted) return;
    try {
      await refresh(folder,abort.signal);
      const data=await state();
      if(!data?.checkedAt||!Array.isArray(data.errors)) throw new Error('Invalid publication');
      const partial=data.errors.length>0;
      if(!partial) failures=0;
      const wait=Math.max(10*minute,delay(data,clock(),failures));
      if(partial) failures++;
      log('calendar',data.checkedAt,partial?'incomplete':'ok',data.errors.length);
      plan(wait);
    } catch {
      if(abort.signal.aborted) return;
      const wait=Math.min(360,10*2**Math.min(failures++,6));
      log('calendar retained, retry minutes',wait);
      plan(wait*minute);
    }
  };
  void state().then(before=>plan(delay(before,clock())));
  return ()=>{abort.abort();clearTimeout(timer);};
}
