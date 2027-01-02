import {check,integer} from './receipts.mjs';
import {nextDay,grouped,total,outcome,rateResult,earlyChance} from './measure.mjs';
import {checkedRule,achieved,campaign} from './chances.mjs';
import {targetSummary} from '../pool-members.mjs';
import {poolWindow} from '../pools.mjs';

// The anonymous protocol already groups equal outcomes by server hour.
// Discard the hour, retain only which side of the civil boundary it belongs
// to. No record IDs or ordered event stream enter the personal database.
export function rewardFacts(day,draws,markers=[]) {
  const source=draws[0][0]===32765?2:1;
  check(draws.every(r=>(r[0]===32765)===(source===2)));
  check(Array.isArray(markers)&&markers.length<=draws.length);
  const details=new Map();
  for(const a of markers) {
    check(source===1&&Array.isArray(a)&&a.length>=10&&a.length<=20&&a.every(Number.isSafeInteger));
    const [type,pool,early,before,carry,first,item,previous,best,tens]=a;
    const k=[type,pool,early].join('/');
    check(!details.has(k)&&integer(early,0,1)&&integer(before,0,1e7)&&integer(carry,-1,9999)&&
      integer(first,0,1e5)&&integer(item,0)&&integer(previous,0)&&
      integer(best,0,10)&&integer(tens,0,1e4));
    const awards=a.slice(10);
    check(!awards.length||awards.length===best&&awards.every((id,i)=>integer(id)&&(!i||id>=awards[i-1])));
    details.set(k,{before,carry,first,item,previous,best,tens,...(awards.length?{awards}:{})});
  }
  const results=[];
  for(const [key,rows] of grouped(draws,r=>[r[0],r[1],Number(r[7]<4)].join('/'))) {
    const [type,pool,early]=key.split('/').map(Number);
    const n=total(rows.map(r=>r[8]));
    const rewards=[];
    for(const [id,set] of grouped(rows,r=>[r[2],r[3],r[4],r[5],r[6]].join('/')))
      rewards.push([...id.split('/').map(Number),total(set.map(r=>r[8]))]);
    const record={type,pool,day:early?nextDay(day):day,n,rewards};
    const input=details.get(key);
    if(input) {
      const {before,carry,first,item,previous,best,tens}=input;
      const high=rewards.filter(r=>r[2]===4);
      const gold=total(high.map(r=>r[5]));
      check(first<=n && (first===0)===(gold===0)&&(!first?!item:high.some(r=>r[1]===item)));
      check((!gold||first<=n-gold+1)&&tens*10<=n&&best<=gold&&best<=(tens?10:0)&&gold<=(n-10*tens)+best*tens);
      if(input.awards)for(const [id,won] of grouped(input.awards,v=>v))
        check(total(high.filter(r=>r[1]===id).map(r=>r[5]))>=won.length);
      if(carry>=0) {
        check(previous>0&&previous!==pool);
        if(first) check(high.some(r=>r[1]===item&&r[4]===before+carry+first));
      }else check(!previous);
      record.anchor=input;
      details.delete(key);
    }
    results.push(record);
  }
  check(!details.size);
  return {channel:source,facts:{rewards:results}};
}

function priorEvidence(records,entry,anchor) {
  // A marker is supplemental evidence, not authority to label an
  // arbitrary player's first visible pull as the start of a cycle.
  if(!anchor||anchor.carry<0||!anchor.previous)return false;
  const at=records.indexOf(entry);
  if(at<0)return false;
  let trailing=0;
  for(let i=at-1;i>=0;i--){
    const r=records[i];
    if(r.type!==entry.type)continue;
    if(r.pool===entry.pool) {
      if(r.rewards.some(v=>v[2]===4))return false;
      continue;
    }
    if(r.pool!==anchor.previous||r.rewards.some(v=>v[2]===0))return false;
    const hits=total(r.rewards.filter(v=>v[2]===4).map(v=>v[5]));
    // Hour buckets lose ordering within the final group. Require enough
    // ordinary pulls after the last possible SSR; never create a carry
    // using another pool or anything before a second, later SSR.
    if(hits)return trailing<=anchor.carry&&anchor.carry<=trailing+r.n-hits;
    trailing+=r.n;
    if(trailing>anchor.carry)return false;
  }
  return false;
}
function verifiedFirst(entries,all) {
  const first=entries.findIndex(e=>e.rewards.some(r=>r[2]===4));
  if(first<0)return null;
  const row=entries[first],a=row.anchor;
  if(!priorEvidence(all,row,a)||!a.first)return null;
  const spent=total(entries.slice(0,first).map(r=>r.n));
  if(spent!==a.before)return null;
  const hit=row.rewards.find(r=>r[2]===4&&r[1]===a.item&&r[4]===spent+a.carry+a.first);
  if(!hit)return null;
  return {carry:a.carry,first:spent+a.first,gap:hit[4],item:hit[1],kind:hit[0],featured:hit[3]};
}

// Verify continuity across fragments before attributing the full cost.
// The first recorded ticket is not by itself evidence of a zero start.
function fullPath(entries,all,first,n,spent,cycles,gold,cap) {
  const anchor=entries[0].anchor;
  if(!anchor||anchor.carry>=cap||!priorEvidence(all,entries[0],anchor)||cycles!==gold||
    (!!first)!==(gold>0))return null;
  let before=0;
  for(const e of entries){
    if(!e.anchor||e.anchor.before!==before)return null;
    before+=e.n;
  }
  const remaining=n+anchor.carry-spent;
  return remaining>=0&&remaining<cap?{carry:anchor.carry,remaining}:null;
}

export function drawBoards(records,region,calendar,lastClosed,rules={}) {
  const valid=[],scored=[],overview=[],campaigns=new Map();
  for(const r of records) {
    if(r.type===32765||r.day>lastClosed)continue;
    const event=poolWindow(calendar,region,r.type,r.pool,r.day);
    valid.push({...r,event});
  }
  valid.sort((a,b)=>a.day.localeCompare(b.day));
  for(const group of grouped(valid,r=>[r.type,r.pool,r.event?.occurrence||'unscheduled'].join('/')).values()){
    const {type,pool,event}=group[0],n=total(group.map(r=>r.n));
    const rewards=group.flatMap(r=>r.rewards);
    const pulls=total(rewards.filter(r=>r[2]!==0).map(r=>r[5]));
    const five=rewards.filter(r=>r[2]===4),gold=total(five.map(r=>r[5]));
    const up=total(five.filter(r=>r[3]===1).map(r=>r[5]));
    const known=total(five.filter(r=>r[3]>=0).map(r=>r[5]));
    const gaps=five.filter(r=>r[4]>0);
    const cycles=total(gaps.map(r=>r[5])),spent=total(gaps.map(r=>r[4]*r[5]));
    const first=verifiedFirst(group,valid);
    const top={type,pool,n,gold,up,known,cycles,spent,occurrence:event?.occurrence,from:group[0].day,to:group.at(-1).day,
      status:!event?'schedule':pulls!==n?'rarity':!gold?'waiting':first?'verified':'partial'};
    if(first&&event)Object.assign(top,first);
    // Summaries can prove item totals without proving the first draw,
    // ownership before this pool or the positions of individual results.
    if(five.length)top.received=[...grouped(five,r=>r[1])].map(([id,set])=>({
      id,n:total(set.map(r=>r[5])),book:rules.heroes?.[id]?'hero':
        rules.gear?.[id]||rules.weapons?.[id]?'gear':rules.souls?.[id]?'anima':undefined
    }));
    overview.push(top);
    if(!event||pulls!==n)continue;
    const scope=[type,pool,event.occurrence];
    const rule=rules[event.version]||checkedRule(event,calendar);
    const targets=targetSummary(event,rewards,rule);
    if(targets)Object.assign(top,{targets,starts:event.start,ends:event.through});
    const campaignStart=Date.UTC(2026,10,26);
    const season=campaignStart+Math.floor((Date.parse(event.start.slice(0,10))-campaignStart)/(90*86400000))*(90*86400000);
    const line=campaigns.get(season)||[];
    campaigns.set(season,line);
    if(rule.guaranteed&&rule.rates){
      const cap=rule.rates.length;
      const path=fullPath(group,valid,first,n,spent,cycles,gold,cap);
      if(path&&up===gold&&gaps.every(r=>r[4]<=cap)){
        const model=achieved(rule.rates,path.carry,n,gold);
        if(model){
          const row={type,pool,n,gold,up,version:event.version,cap,...path,...model,model:rule.model};
          scored.push(outcome('A13',scope,100*model.percentile,row));
          Object.assign(top,{remaining:path.remaining,model:rule.model});
          line.push(row);
        }else line.push(null);
      }else line.push(null);
    }else line.push(null);
    const summary={type,pool,n,gold,up,known,version:event.version,
      ...(top.remaining!==undefined?{remaining:top.remaining}:{})};
    // A confirmed prefix is useful for an empirical equal-cost comparison
    // even when the probability table is missing. No model is inferred.
    const prefix=fullPath(group,valid,first,n,spent,cycles,gold,rule.rates?.length||Number.MAX_SAFE_INTEGER);
    if(prefix)Object.assign(summary,prefix);
    if(first) {
      const base=[...scope,first.carry];
      const data={...summary,...first};
      scored.push(outcome('A01',base,first.first,data,'low'));
      if(first.featured===1) scored.push(outcome('A02',[...base,first.item],first.first,data,'low'));
      if(rule.rates&&first.gap<=rule.rates.length)scored.push(outcome('A10',base,
        earlyChance(rule.rates,first.carry,first.first),{...data,model:rule.model},'low'));
    }
    if(cycles) {
      // Weighted median over completed cycles needs the frequency of each
      // length, never a list of players or a reconstruction of pull order.
      const intervals=[...grouped(gaps,r=>r[4])].map(([gap,v])=>[gap,total(v.map(r=>r[5]))]);
      scored.push(outcome('A03',scope,spent/cycles,{...summary,spent,cycles,intervals},'low'));
      scored.push(outcome('A11',scope,Math.max(...gaps.map(r=>r[4]))-1,{...summary,cycles}));
      // A guaranteed, identified target can use a full interval. Mixed
      // guarantee rules require a complete path through any prior losses.
      if(rule.guaranteed&&up===gold&&cycles===gold)
        scored.push(outcome('A04',scope,spent/cycles,{...summary,spent,cycles},'low'));
    }
    // Keep the reward paired with its actual interval. Multiple identical
    // results have multiplicity, not an invented order on a pull timeline.
    // Private A05 only. The public evidence projection is independent.
    const prizes=[...grouped(five,r=>r[1]+'/'+r[4]).values()]
      .map(rows=>[rows[0][1],rows[0][4],total(rows.map(row=>row[5]))])
      .sort((a,b)=>a[0]-b[0]||a[1]-b[1]);
    scored.push(rateResult('A05',scope,gold,n,{...summary,cycles,spent,
      ...(prizes.length?{prizes:prizes.slice(0,7),combinations:prizes.length}:{})}));
    if(known&&rule.randomTarget)scored.push(rateResult('A06',scope,up,known,summary));
    const tens=total(group.map(r=>r.anchor?.tens||0));
    if(tens){
      const best=Math.max(...group.map(r=>r.anchor?.best||0));
      const awards=group.find(r=>r.anchor?.best===best&&r.anchor?.awards?.length)?.anchor.awards;
      scored.push(outcome('A09',[...scope,tens],best,{...summary,tens,...(awards?{awards}:{})}));
    }
  }
  for(const [start,rows] of campaigns)if(rows.every(Boolean))campaign(scored,rows,start,lastClosed);
  return {scored,overview};
}
