// Private, immutable owner blocks. The DB owns both the reference and the
// per-block key. Never serve this directory or include handles in logs.
import {createCipheriv,createDecipheriv,randomBytes} from 'node:crypto';
import {constants as fs} from 'node:fs';
import {lstat,mkdir,open,opendir,realpath,rename,statfs,unlink} from 'node:fs/promises';
import {dirname,isAbsolute,join,relative,resolve} from 'node:path';
import {promisify} from 'node:util';
import {constants as z,zstdCompress,zstdDecompress} from 'node:zlib';

const pack=promisify(zstdCompress),unpack=promisify(zstdDecompress);
const MiB=1024**2,maxPlain=4*MiB,maxStore=8192*MiB,reserve=2048*MiB;
const magic=Buffer.from('KDA1'),header=21,tag=16,overhead=header+tag;
const filePattern=/^([0-9a-f]{32})\.(blk|tmp)$/;
const directories=new Map();
const windows=process.platform==='win32';
const flags=fs.O_RDONLY|(fs.O_NOFOLLOW||0)|(fs.O_NONBLOCK||0);
const same=(a,b)=>a.dev===b.dev&&a.ino===b.ino;
const unchanged=(a,b)=>same(a,b)&&a.size===b.size&&a.mtimeNs===b.mtimeNs&&a.ctimeNs===b.ctimeNs;
const privateMode=s=>windows||(!(s.mode&0o077n)&&s.uid===BigInt(process.getuid()));
const safeFile=s=>s?.isFile()&&s.nlink===1n&&privateMode(s);
const failure=(code='EARCHIVE')=>Object.assign(new Error('Private archive unavailable'),{code});
function requireSafe(ok,code){if(!ok)throw failure(code);}
async function inspect(path){
  try{return await lstat(path,{bigint:true});}
  catch(e){if(e.code!=='ENOENT')throw e;return null;}
}
function handleParts(handle){
  const {id,key}=handle||{};
  requireSafe(typeof id==='string'&&/^[0-9a-f]{32}$/.test(id)&&
    typeof key==='string'&&/^[A-Za-z0-9_-]{43}$/.test(key),'EINVAL');
  const raw=Buffer.from(key,'base64url');
  requireSafe(raw.length===32&&raw.toString('base64url')===key,'EINVAL');
  return {id,raw};
}

// Bind the file name as well as the format, compression flag, length and IV.
// Compression always precedes encryption. Only authenticated data reaches zstd.
async function seal(plain,id,key){
  const compressed=await pack(plain,{params:{[z.ZSTD_c_compressionLevel]:1}});
  const smaller=compressed.length<plain.length;
  const prefix=Buffer.alloc(header);
  magic.copy(prefix);prefix[4]=Number(smaller);prefix.writeUInt32BE(plain.length,5);
  const iv=randomBytes(12);iv.copy(prefix,9);
  const cipher=createCipheriv('aes-256-gcm',key,iv,{authTagLength:tag});
  cipher.setAAD(Buffer.concat([Buffer.from(id,'hex'),prefix]));
  return Buffer.concat([prefix,cipher.update(smaller?compressed:plain),cipher.final(),cipher.getAuthTag()]);
}
async function unseal(frame,id,key){
  const prefix=frame.subarray(0,header),size=prefix.readUInt32BE(5);
  requireSafe(prefix.subarray(0,4).equals(magic)&&prefix[4]<=1&&size<=maxPlain);
  const decipher=createDecipheriv('aes-256-gcm',key,prefix.subarray(9),{authTagLength:tag});
  decipher.setAAD(Buffer.concat([Buffer.from(id,'hex'),prefix]));
  decipher.setAuthTag(frame.subarray(-tag));
  const data=Buffer.concat([decipher.update(frame.subarray(header,-tag)),decipher.final()]);
  const plain=prefix[4]?await unpack(data,{maxOutputLength:Math.max(1,size),
    params:{[z.ZSTD_d_windowLogMax]:22}}):data;
  requireSafe(plain.length===size);
  return plain;
}

// Open the dedicated directory once and reuse it across requests. Concurrent
// opens during a reload share their quota counters and queues in this process.
export async function openArchive(root,options={}){
  const {maxBytes=maxStore,reserveBytes=reserve}=options;
  requireSafe(Number.isSafeInteger(maxBytes)&&maxBytes>0&&maxBytes<=maxStore&&
    Number.isSafeInteger(reserveBytes)&&reserveBytes>=reserve,'EINVAL');
  requireSafe(typeof root==='string'&&isAbsolute(root)&&!root.includes('\0')&&
    !root.split(/[\\/]/).includes('..')&&(!windows||/^[A-Za-z]:[\\/]/.test(root)),'EINVAL');
  root=resolve(root);
  const parent=dirname(root);
  requireSafe(parent!==root&&relative(parent,await realpath(parent))==='');
  try{await mkdir(root,{mode:0o700});}
  catch(e){if(e.code!=='EEXIST')throw e;}
  const initial=await inspect(root);
  requireSafe(initial?.isDirectory()&&privateMode(initial)&&relative(root,await realpath(root))==='');
  // Linux uses an anchored directory descriptor even if a mount is replaced
  // between validation and I/O. Windows has no directory fsync in Node.
  const dir=windows?null:await open(root,flags|(fs.O_DIRECTORY||0));
  const base=process.platform==='linux'?'/proc/self/fd/'+dir.fd:root;
  const at=name=>join(base,name);
  const durable=async()=>{if(dir)await dir.sync();};
  async function checkRoot(){
    const current=await inspect(root);
    requireSafe(current?.isDirectory()&&privateMode(current)&&same(current,initial)&&
      (!windows||relative(root,await realpath(root))===''));
  }
  try{
    if(dir){
      requireSafe(same(await dir.stat({bigint:true}),initial));
      const container=await open(parent,flags|(fs.O_DIRECTORY||0));
      try{await container.sync();}finally{await container.close();}
    }
    await checkRoot();
    await statfs(base);
  }catch(e){await dir?.close();throw e;}

  // Charge physical allocation, with at least one 4 KiB block per small
  // file. On a dedicated volume statfs bounds all writers without scanning
  // each file at startup. Larger shared filesystems need a local inventory.
  const identity=initial.ino?initial.dev+':'+initial.ino:root;
  const state=directories.get(identity)||{
    users:0,used:null,unit:4096,pending:0,queuedBytes:0,next:0,
    lanes:Array.from({length:4},()=>Promise.resolve())
  };
  state.users++;
  directories.set(identity,state);
  const rounded=bytes=>Math.ceil(Math.max(1,bytes)/state.unit)*state.unit;
  const charge=s=>Math.max(rounded(Number(s.size)),Number(s.blocks||0n)*512);
  async function capacity(extra){
    const space=await statfs(base);
    const block=space.frsize||space.bsize;
    requireSafe(block>0&&space.blocks>0&&space.bavail>=0&&space.bfree>=space.bavail,'ENOSPC');
    state.unit=Math.max(4096,block);
    const need=extra?rounded(extra):0;
    requireSafe(space.bavail*block>=reserveBytes+need&&
      (!space.files||space.ffree>Math.min(4096,Math.ceil(space.files/20))),'ENOSPC');
    if(maxBytes===maxStore&&space.blocks*block<=2*maxStore){
      requireSafe((space.blocks-space.bfree)*block+need<=maxBytes,'ENOSPC');
      return;
    }
    if(state.used===null){
      let bytes=0;
      for await(const file of await opendir(base)){
        const s=await inspect(at(file.name));
        if(s)bytes+=charge(s);
      }
      state.used=bytes;
    }
    requireSafe(state.used+need<=maxBytes,'ENOSPC');
  }
  async function verified(id,raw){
    await checkRoot();
    const file=at(id+'.blk'),before=await inspect(file);
    requireSafe(before,'ENOENT');
    requireSafe(safeFile(before)&&before.size>=overhead&&before.size<=maxPlain+overhead);
    const fd=await open(file,flags);
    let frame;
    try{
      const s=await fd.stat({bigint:true});
      requireSafe(safeFile(s)&&unchanged(s,before));
      frame=Buffer.allocUnsafe(Number(s.size));
      for(let n=0;n<frame.length;){
        const {bytesRead}=await fd.read(frame,n,frame.length-n,n);
        requireSafe(bytesRead>0);n+=bytesRead;
      }
      const after=await fd.stat({bigint:true});
      requireSafe(safeFile(after)&&unchanged(after,s));
    }finally{await fd.close();}
    return {plain:await unseal(frame,id,raw),meta:before};
  }
  async function discard(name,expected){
    await checkRoot();
    const file=at(name),s=await inspect(file);
    if(!s)return false;
    requireSafe(safeFile(s)&&unchanged(s,expected));
    await unlink(file);
    if(state.used!==null)state.used=Math.max(0,state.used-charge(s));
    await durable();
    return true;
  }
  async function store(plain){
    const id=randomBytes(16).toString('hex'),raw=randomBytes(32);
    const tmp=at(id+'.tmp'),file=at(id+'.blk');
    let own,published=false;
    try{
      const frame=await seal(plain,id,raw);
      await checkRoot();
      await capacity(frame.length);
      const fd=await open(tmp,'wx',0o600);
      try{
        own=await fd.stat({bigint:true});
        requireSafe(safeFile(own));
        await fd.writeFile(frame);await fd.sync();
      }finally{await fd.close();}
      await checkRoot();
      const staged=await inspect(tmp);
      requireSafe(safeFile(staged)&&same(own,staged)&&!(await inspect(file)));
      await rename(tmp,file);published=true;
      await durable();
      const {plain:check,meta}=await verified(id,raw);
      requireSafe(same(meta,own)&&plain.equals(check));
      if(state.used!==null)state.used+=charge(meta);
      await capacity(0);
      return {id,key:raw.toString('base64url')};
    }catch(e){
      if(own){
        state.used=null;
        const path=published?file:tmp;
        await checkRoot();
        const s=await inspect(path);
        if(safeFile(s)&&same(s,own)){await unlink(path);await durable();}
      }
      throw e;
    }finally{raw.fill(0);}
  }

  // A bounded cursor avoids scanning only the same first page of entries.
  // Ask the database about the whole batch BEFORE deleting even temporary
  // files. A failed or malformed response leaves every candidate intact.
  let cursor=null;
  async function collect(referenced){
    requireSafe(typeof referenced==='function','EINVAL');
    await checkRoot();
    const candidates=[],cutoff=Date.now()-86400000;
    if(!cursor)cursor=await opendir(base);
    for(let n=0;n<256&&candidates.length<64;n++){
      const entry=await cursor.read();
      if(!entry){await cursor.close();cursor=null;break;}
      const m=filePattern.exec(entry.name);
      if(!m||!entry.isFile())continue;
      const meta=await inspect(at(entry.name));
      if(safeFile(meta)&&meta.mtimeMs<cutoff)candidates.push({name:entry.name,id:m[1],meta});
    }
    let removed=0;
    if(candidates.length){
      const references=await referenced([...new Set(candidates.map(x=>x.id))]);
      requireSafe(references instanceof Set);
      const kept=new Set(references);
      requireSafe([...kept].every(id=>typeof id==='string'&&/^[0-9a-f]{32}$/.test(id)));
      for(const x of candidates)if(!kept.has(x.id)&&await discard(x.name,x.meta))removed++;
    }
    return {checked:candidates.length,removed};
  }

  // Sweep's reference lookup may require a DB connection held by a writer.
  // Never hold the writer lane while waiting for the pool. Two independent
  // readers bound memory even if a request resolves many days concurrently.
  const workByLane=[];
  let closed=false,closing;
  function run(lane,work,buffer){
    const bytes=buffer?.length||0;
    requireSafe(!closed,'EBADF');
    requireSafe(state.pending<64&&state.queuedBytes+bytes<=16*MiB,'EBUSY');
    const copy=buffer&&Buffer.from(buffer);
    state.pending++;state.queuedBytes+=bytes;
    const p=state.lanes[lane].then(()=>work(copy)).finally(()=>{state.pending--;state.queuedBytes-=bytes;});
    workByLane[lane]=state.lanes[lane]=p.catch(()=>{});
    return p;
  }
  return {
    async put(buffer){
      requireSafe(Buffer.isBuffer(buffer)&&buffer.length<=maxPlain,'EINVAL');
      return run(0,store,buffer);
    },
    async read(handle){
      const {id,raw}=handleParts(handle);
      return run(1+(state.next++%2),async()=>{
        try{return (await verified(id,raw)).plain;}finally{raw.fill(0);}
      });
    },
    async remove(handle){
      const {id,raw}=handleParts(handle);
      return run(0,async()=>{
        try{
          const {meta}=await verified(id,raw);
          return await discard(id+'.blk',meta);
        }catch(e){if(e.code==='ENOENT')return false;throw e;}
        finally{raw.fill(0);}
      });
    },
    async sweep(referenced){return run(3,()=>collect(referenced));},
    async close(){
      closed=true;
      return closing??=(async()=>{
        await Promise.all(workByLane);
        if(--state.users===0)directories.delete(identity);
        try{await cursor?.close();}finally{await dir?.close();}
      })();
    }
  };
}
