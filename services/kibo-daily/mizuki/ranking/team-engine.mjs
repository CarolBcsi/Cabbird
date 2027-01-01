// Expected damage under one target and the player's selected casts.
// Do not add ranks, percentages or role scores to this objective.
function moves(current,next){
  return current.ids.reduce((n,id,j)=>n+Number(id!==next.ids[j]),0);
}
const positive=n=>Number.isSafeInteger(n)&&n>0;
const valid=pick=>Array.isArray(pick?.ids)&&pick.ids.length===5&&pick.ids.every(positive)&&
  new Set(pick.ids).size===5&&Number.isSafeInteger(pick.damage)&&pick.damage>=0&&pick.damage<1e15;
export function rows(text){
  const known=new Set(),options=[];
  for(const entry of text.split(';')){
    const [damage,...ids]=entry.split(',').map(Number);
    const item={damage,ids};
    if(valid(item)&&!known.has(ids.join(','))){
      options.push(item);known.add(ids.join(','));
    }
  }
  return options;
}
export function assign(members,stock,borrow=false) {
  if(!Array.isArray(members)||members.length>3||!members.length||
    members.some(({actor,options,current})=>!positive(actor)||!Array.isArray(options)||!options.every(valid)||!valid(current))||
    new Set(members.map(m=>m.actor)).size!==members.length)throw new Error('Team requires one to three distinct actors');
  const target=members[0].scope;
  if(!target||members.some(m=>m.scope!==target))return {reason:'target',plans:[]};
  const limit=id=>Object.hasOwn(stock,id)?stock[id]:1;
  const blocked=new Set(),chosen=[],used=new Map();
  let truncated=false,tests=0;
  const options=members.map(({current,options,locks=[]})=>{
    const available=options.filter(p=>p.ids.some((id,i)=>id!==current.ids[i])&&
      p.ids.every((id,i)=>!locks[i]||current.ids[i]===id));
    // Current equipment is always evaluated, even if it fell outside
    // the latest quality filter. Explicitly excluded items stay excluded.
    available.sort((a,b)=>b.damage-a.damage||moves(current,a)-moves(current,b));
    if(available.length>59)truncated=true;
    return [current,...available.slice(0,59)].map(p=>({...p,cost:moves(current,p)}));
  });
  const base=members.reduce((n,m)=>n+m.current.damage,0);
  let original,least,best,upgrade;
  function walk(i,sum,cost){
    if(i===options.length){
      tests++;
      const full=!best||sum>best.sum||sum===best.sum&&cost<best.cost;
      const fewer=!least||cost<least.cost||cost===least.cost&&sum>least.sum;
      const rise=sum>base&&(!upgrade||cost<upgrade.cost||cost===upgrade.cost&&sum>upgrade.sum);
      if(full||fewer||rise||!cost){
        const plan={sum,cost,items:[...chosen]};
        if(full)best=plan;
        if(fewer)least=plan;
        if(rise)upgrade=plan;
        if(!cost)original=plan;
      }
      return;
    }
    for(const item of options[i]){
      let conflict=false;
      for(const id of item.ids){
        const count=limit(id);
        if(!Number.isInteger(count)||count<=0||(!borrow&&(used.get(id)||0)>=count)){
          blocked.add(id);conflict=true;
        }
      }
      if(conflict)continue;
      if(!borrow)for(const id of item.ids)used.set(id,(used.get(id)||0)+1);
      chosen[i]=item;
      walk(i+1,sum+item.damage,cost+item.cost);
      if(!borrow)for(const id of item.ids)used.set(id,used.get(id)-1);
    }
  }
  walk(0,0,0);
  const plans=[];
  for(const [kind,p] of [['original',original],['least',original?upgrade:least],['best',best]]){
    if(!p||plans.some(row=>row.items.every((v,i)=>p.items[i]===v)))continue;
    plans.push({kind,...p});
  }
  return {plans,tests,base,blocked:[...blocked].sort((a,b)=>a-b),truncated};
}
