// Only date-scoped measurements with invariant ordering may expand to
// additional days. Rates derived from a day's other participants cannot.
const stable=/^(?:B0[1-8]|B19|B20|C0[2-4]|D0[1-7])$/;

// Only receipt dates are observable. A gap can mean no play, no data,
// local deletion or no permission. It must never contribute zero results.
export function coverage(entries){
  const channels=new Map();
  for(const {channel,day} of entries){
    if(!channels.has(channel))channels.set(channel,new Set());
    channels.get(channel).add(day);
  }
  return [...channels].sort(([a],[b])=>a-b).map(([channel,days])=>{
    const sorted=[...days].sort(),start=sorted[0],end=sorted.at(-1);
    const span=(Date.parse(end)-Date.parse(start))/86400000+1;
    return {channel,start,end,received:days.size,span,gaps:span-days.size};
  });
}

export function dateRange(code,cohort,days) {
  if(!stable.test(code)||typeof cohort!=='string'||cohort.length>179||
     !/^\d{4}-\d\d-\d\d(?:\/[a-z0-9.-]+)*$/.test(cohort)||![7,30].includes(days))return null;
  const end=cohort.slice(0,10),stamp=Date.parse(end+'T00:00Z');
  if(!Number.isFinite(stamp)||new Date(stamp).toISOString().slice(0,10)!==end)return null;
  return {start:new Date(stamp-86400000*(days-1)).toISOString().slice(0,10),end,days,suffix:cohort.slice(10)};
}

export function transition(previous,item,currentReceipts){
  if(!previous||previous.cohort!==item.cohort||previous.code!==item.code)return null;
  if(previous.rule!==item.rule)return {reset:true};
  const changed=previous.summary.value!==item.summary.value;
  const marker=previous.receipts;
  const added=!!(marker&&currentReceipts&&currentReceipts.accepted>marker.accepted);
  const revised=!!(marker&&currentReceipts&&currentReceipts.edits>marker.edits);
  const participants=item.n-previous.n;
  const move=movement(previous,item);
  if(!changed&&!move&&!participants&&!added&&!revised)return null;
  return {changed,participants,added,revised,move};
}

export function movement(previous,item){
  if(!previous||previous.rule!==item.rule||previous.cohort!==item.cohort||previous.code!==item.code||
     !Number.isInteger(previous.rank)||!Number.isInteger(item.rank)||previous.n<2||item.n<2||previous.rank===item.rank)return null;
  const measured=previous.summary.value===item.summary.value&&previous.summary.order===item.summary.order;
  return {from:previous.rank,to:item.rank,change:item.rank-previous.rank,measured};
}
