// Altare injects the database owner's variables on Connect. Only the short
// provisioning step receives those. Both runtime processes use a separate
// login with access to this installation's two schemas.
import {X509Certificate,randomBytes} from 'node:crypto';
import {execFile} from 'node:child_process';
import {lstat,mkdir,readFile,writeFile,rename,open} from 'node:fs/promises';
import {join} from 'node:path';

function requireSetting(ok,what) {
  if(!ok)throw new Error('Check managed '+what);
}
export function providerSettings(env) {
  const {PGHOST:host,PGDATABASE:name,PGPORT:port,PGUSER:user,PGPASSWORD:password}=env;
  requireSetting(/^[a-z0-9-]+\.db\.altare\.global$/.test(host)&&
    /^[1-9]\d{0,4}$/.test(port)&&Number(port)<65536,'database address');
  requireSetting([name,user].every(x=>typeof x==='string'&&/^[A-Za-z0-9_-]{1,63}$/.test(x))&&
    user!=='kibo_service'&&typeof password==='string'&&password.length>0,'database owner');
  if(env.DATABASE_URL){
    let url;
    try{url=new URL(env.DATABASE_URL);}catch{throw new Error('Check managed URL');}
    requireSetting(['postgres:','postgresql:'].includes(url.protocol)&&url.hostname===host&&
      (url.port||'5432')===String(port)&&url.pathname==='/'+name&&
      decodeURIComponent(url.username)===user,'database binding');
  }
  let cert;
  try {cert=new X509Certificate(Buffer.from(env.MIZUKI_DB_CERT,'base64'));}catch{
    throw new Error('Check managed certificate encoding');
  }
  requireSetting(cert.checkHost(host,{wildcards:false})===host&&cert.verify(cert.publicKey)&&
    cert.validFromDate<=new Date()&&new Date()<cert.validToDate,'certificate for the linked database');
  return {host,port,name,user,password,ca:cert.toString()};
}

async function credential(file) {
  try {
    const handle=await open(file,'wx',0o600);
    try{await handle.writeFile(randomBytes(32).toString('hex')+'\n');await handle.sync();}
    finally{await handle.close();}
  }catch(error){if(error.code!=='EEXIST')throw error;}
  const meta=await lstat(file);
  requireSetting(meta.isFile()&&!(meta.mode&0o077)&&meta.size===65,'service key permissions');
  const key=(await readFile(file,'ascii')).trim();
  requireSetting(/^[0-9a-f]{64}$/.test(key),'service key');
  return key;
}

async function provision(env,key) {
  await new Promise((done,fail)=>{
    const child=execFile('/app/kibo-provision',[],{env,timeout:75000,windowsHide:true,maxBuffer:8192},
      (error,out,err)=>{
        // Only fixed step names and SQLSTATE are emitted by the provisioner.
        if(out)process.stdout.write(out);
        if(err)process.stderr.write(err);
        if(error)fail(new Error('Managed provisioning failed'));
        else done();
      });
    child.stdin.on('error',()=>{});
    child.stdin.end(key+'\n');
  });
}

export async function prepareManaged(env) {
  const {host,port,name,user,password,ca}=providerSettings(env);
  const volume='/var/lib/kibo';
  const proof=env.KIBO_VERIFIED_FOLDER||'';
  const [marker,stamp]=proof.split(':');
  requireSetting(/^[.]mz-probe-[0-9a-z-]{1,50}$/.test(marker)&&/^[0-9a-f-]{36}$/.test(stamp)&&
    (await readFile(join(volume,marker),'utf8')).trim()===stamp,'persistent storage');
  const dir=join(volume,'daily-service');
  await mkdir(dir,{recursive:true,mode:0o700});
  const meta=await lstat(dir);
  requireSetting(meta.isDirectory()&&!(meta.mode&0o077),'service directory');
  const root=join(dir,'database.crt'),file=join(dir,'service-key');
  await writeFile(root+'.tmp',ca,{mode:0o600});
  await rename(root+'.tmp',root);
  const key=await credential(file);
  const catalog=join(volume,'labels');
  await mkdir(catalog,{recursive:true,mode:0o700});
  for(const k of Object.keys(env))if(/^(?:PG|DATABASE_|MIZUKI_DB_CERT)/i.test(k))delete env[k];
  await provision({PGHOST:host,PGPORT:port,PGUSER:user,PGPASSWORD:password,PGDATABASE:name,PGSSLROOTCERT:root},key);
  Object.assign(env,{
    DATABASE_URL:'postgresql://kibo_service@'+host+':'+port+'/'+name,
    DATABASE_PASSWORD_FILE:file,PGSSLROOTCERT:root,KIBO_VOLUME_PATH:volume,
    KIBO_GUIDE_CACHE:join(catalog,'catalog.json'),MIZUKI_SYNC_DIR:join(volume,'published')
  });
}
