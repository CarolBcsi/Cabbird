// Single-volume supervisor. Only the gateway can accept public requests.
import {spawn} from 'node:child_process';
import {constants} from 'node:fs';
import {copyFile,mkdir} from 'node:fs/promises';
import {fileURLToPath} from 'node:url';
import {resolve} from 'node:path';
import {setTimeout as wait} from 'node:timers/promises';

export function launchOptions(env) {
  const port=Number(env.PORT||10000);
  if(!Number.isInteger(port)||port<1||port>65535)throw new Error('Invalid listening port');
  const inner=String(port===10001?10002:10001);
  const origin=new URL(env.MIZUKI_ORIGIN);
  if(origin.origin!==env.MIZUKI_ORIGIN||origin.protocol!=='https:')throw new Error('Expect public HTTPS origin');
  if(env.MIZUKI_FIXTURE||env.MIZUKI_LOCAL_DATABASE)throw new Error('Local test options forbidden');
  const folder=env.MIZUKI_SYNC_DIR||'/var/lib/kibo/published';
  const bin=env.MIZUKI_VERIFY_BIN||'/app/kibo-daily';
  return {
    bin,folder,
    engine:{...env, BIND_ADDRESS:'127.0.0.1',PORT:inner,KIBO_GUIDES:'1',TRUST_PROXY_HOPS:'1'},
    gateway:{...env,MIZUKI_BIND:'0.0.0.0',MIZUKI_PORT:String(port),KIBO_PORT:inner,
      MIZUKI_THEME:env.MIZUKI_THEME||'/app/theme/dist',MIZUKI_VERIFY_BIN:bin,MIZUKI_SYNC_DIR:folder}
  };
}

async function main() {
  if(process.env.MIZUKI_MANAGED==='1') {
    const {prepareManaged}=await import('./managed.mjs');
    await prepareManaged(process.env);
  }
  const {bin,folder,engine,gateway}=launchOptions(process.env);
  await mkdir(folder,{recursive:true,mode:0o700});
  if(process.env.KIBO_GUIDE_SEED&&process.env.KIBO_GUIDE_CACHE){
    try{
      await copyFile(process.env.KIBO_GUIDE_SEED,process.env.KIBO_GUIDE_CACHE,constants.COPYFILE_EXCL);
    }catch(e){if(e.code!=='EEXIST')throw e;}
  }
  try {
    await copyFile(new URL('calendar.json',import.meta.url),resolve(folder,'calendar.json'),constants.COPYFILE_EXCL);
  } catch(e) {
    if(e.code!=='EEXIST'&&e.code!=='ENOENT')throw e;
  }
  const live=new Set();
  let quitting=false;
  function stop(code) {
    if(quitting)return;
    quitting=true;
    process.exitCode=code;
    for(const child of live)child.kill('SIGTERM');
    setTimeout(()=>{for(const child of live)child.kill('SIGKILL');},12000).unref();
  }
  for(const signal of ['SIGTERM','SIGINT'])process.once(signal,()=>stop(0));
  function run(kind,program,args,env) {
    const child=spawn(program,args,{env,stdio:['ignore','inherit','inherit'],windowsHide:true});
    live.add(child);
    child.once('error',e=>{console.error(kind,'start failed',e.code);stop(1);});
    child.once('close',(code,signal)=>{
      live.delete(child);
      if(!quitting){console.error(kind,'closed',code,signal);stop(1);}
    });
  }
  run('native',bin,[],engine);
  for(let attempt=0;attempt<180&&!quitting;attempt++) {
    const health=await fetch('http://127.0.0.1:'+engine.PORT+'/healthz',{
      signal:AbortSignal.timeout(1800),redirect:'error'}).catch(()=>null);
    if(health)await health.body?.cancel();
    if(health?.ok&&!quitting) {
      run('gateway',process.execPath,[fileURLToPath(new URL('gateway.mjs',import.meta.url))],gateway);
      return;
    }
    await wait(500);
  }
  if(!quitting){console.error('Native startup timed out');stop(1);}
}
if(process.argv[1]===fileURLToPath(import.meta.url))await main().catch(error=>{
  console.error('Mizuki startup failed',/^(Check managed |Managed provisioning failed)/.test(error.message)?
    error.message:error.code||error.name);
  process.exitCode=1;
});
