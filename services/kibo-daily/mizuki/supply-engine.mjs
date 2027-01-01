// Reserve private inventory in priority order. Recipes are the public,
// versioned subset attached to the selected tool, never a backpack export.
const max=1e15;
const amount=(q,cap=max)=>Number.isSafeInteger(q)&&q>0&&q<=cap;
const id=k=>amount(k,999999999);
export function check(entry){
  const rule=(r,part=false)=>r&&amount(r.output,10000000)&&
    (id(r.product)||!part&&r.product===0)&&Array.isArray(r.costs)&&r.costs.length>0&&r.costs.length<=256&&
    r.costs.every(pair=>Array.isArray(pair)&&pair.length===2&&id(pair[0])&&amount(pair[1],10000000));
  return Boolean(entry&&amount(entry.quantity,1000000)&&amount(entry.id,999999999)&&
    [1,4,6,10,14,15].includes(entry.method)&&typeof entry.title==='string'&&entry.title.length<=512&&
    typeof entry.deep==='boolean'&&typeof entry.directed==='boolean'&&
    Array.isArray(entry.choices)&&entry.choices.length===8&&entry.choices.every(x=>x===0||amount(x,1000000))&&
    Array.isArray(entry.names)&&entry.names.length<=256&&entry.names.every(pair=>
      Array.isArray(pair)&&id(pair[0])&&typeof pair[1]==='string'&&pair[1].length<=512)&&
    rule(entry.recipe)&&Array.isArray(entry.parts)&&entry.parts.length<=256&&entry.parts.every(r=>rule(r,true)));
}

export function reserve(queue,inventory){
  if(!Array.isArray(queue)||queue.length>24||!queue.every(check))throw new Error('Invalid recipe');
  const store=new Map(),spares=new Map();
  for(const [k,qty] of Object.entries(inventory)){
    if(!id(Number(k))||!(qty===0||amount(qty,100000000)))throw new Error('Invalid stock');
    store.set(Number(k),qty);
  }
  function consume(map,item,qty){
    const available=map.get(item)||0;
    const used=Math.min(available,qty);
    if(used)map.set(item,available-used);
    return used;
  }
  function job(task) {
    const parts=new Map(task.parts.map(r=>[r.product,r]));
    const lines=new Map(),active=new Set(),outputs=new Map();
    let visits=0,ready=true;
    const request=(item,qty)=>{
      if(++visits>2048||active.size>=32||active.has(item)||!amount(qty))throw new Error('Circular or excessive bill');
      const line=lines.get(item)||{id:item,requested:0,used:0,reused:0,crafts:0,short:0};
      line.requested+=qty;
      if(line.requested>max)throw new Error('Excessive quantity');
      lines.set(item,line);
      const take=consume(store,item,qty);
      line.used+=take;
      qty-=take;
      const spare=consume(spares,item,qty);
      line.reused+=spare;
      qty-=spare;
      if(!qty)return;
      const part=task.deep&&parts.get(item);
      if(!part){
        line.short+=qty;
        ready=false;
        return;
      }
      line.crafts+=batch(part,qty);
    };
    const batch=(rule,qty)=>{
      const rounds=Math.ceil(qty/rule.output);
      if(rule.product)active.add(rule.product);
      for(const [item,n] of rule.costs)request(item,n*rounds);
      if(rule.product){
        active.delete(rule.product);
        // Do not credit surplus from an unfinished goal to a lower priority.
        const extra=rounds*rule.output-qty;
        if(extra){
          spares.set(rule.product,(spares.get(rule.product)||0)+extra);
          outputs.set(rule.product,(outputs.get(rule.product)||0)+extra);
        }
      }
      return rounds;
    };
    const before=new Map(spares);
    const batches=batch(task.recipe,task.quantity);
    if(!ready){
      // Discard predicted leftovers, including any used inside this job,
      // without refunding surplus actually reserved from earlier jobs.
      for(const [k] of outputs){
        const prior=before.get(k)||0;
        spares.set(k,Math.max(0,prior-(lines.get(k)?.reused||0)));
      }
    }
    return {batches,ready,lines:[...lines.values()]};
  }
  return {jobs:queue.map(job),remaining:store,spares};
}

export function reorder(queue,from,to){
  if([from,to].some(x=>!Number.isInteger(x)||x<0||x>=queue.length))return;
  queue.splice(to,0,queue.splice(from,1)[0]);
}
