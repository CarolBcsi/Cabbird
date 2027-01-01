import {check,shape,integer} from './receipts.mjs';
import {revision} from './measure.mjs';
import {targetWindow} from './dates.mjs';

export function validChoice(kind,source,item,rules,boxes){
  if(!['B','C','D'].includes(kind)||!integer(source,0)||!integer(item,0))return false;
  if(!item)return source===0;
  if(kind==='B')return source===0&&!!rules.pets?.[item];
  if(kind==='C') {
    const possible=rules.eggs?.[source]?.species;
    return possible?.length>1&&possible.includes(item);
  }
  return boxes.some(b=>b.pool===source&&b.item===item);
}

async function boxItems(db,region){
  // Use only previously published, nonempty pools, not another player's
  // private selections or a list copied from another server.
  return (await db.query('SELECT DISTINCT pool,item FROM kibo_special.draws WHERE region=$1 '+
    'AND gacha=32765 AND pool BETWEEN 1810001 AND 1810003 AND category=9 AND item>0 '+
    'AND hour=-1 AND metrics[2]>0 ORDER BY pool,item',[region])).rows;
}

async function clock(db) {
  const {rows}=await db.query('SELECT floor(extract(epoch FROM clock_timestamp())*1000)::bigint AS ms');
  return Number(rows[0].ms);
}

export async function choices(db,owner,region,rules){
  const at=await clock(db);
  const windows={};
  for(const kind of ['B','C','D'])windows[kind]=targetWindow(region,kind,at);
  const chosen=(await db.query("SELECT kind,d::text AS day,source,item FROM kibo_rank.targets "+
    "WHERE owner=$1 AND d >= $2::date ORDER BY d,kind",[owner,windows.B.active])).rows;
  return {
    windows,chosen,region,
    wild:Object.keys(rules.pets||{}).map(Number),
    eggs:Object.entries(rules.eggs||{}).filter(([,e])=>e.species.length>1).map(([id,e])=>[Number(id),e.species]),
    boxes:(await boxItems(db,region)).map(({pool,item})=>[pool,item])
  };
}
export async function saveChoice(db,owner,region,rules,info) {
  shape(info,['kind','source','item','day']);
  const {kind,source,item,day}=info;
  const boxes=kind==='D'?await boxItems(db,region):[];
  check(validChoice(kind,source,item,rules,boxes),422,'choice');
  // Compute after locking the account, so a request racing a reset cannot
  // replace an already active preference or silently roll to another date.
  const at=await clock(db);
  check(day===targetWindow(region,kind,at).next,409,'closed');
  if(item)await db.query(
    'INSERT INTO kibo_rank.targets(owner,d,kind,source,item,chosen_rule) VALUES ($1,$2,$3,$4,$5,$6) '+
    'ON CONFLICT(owner,d,kind) DO UPDATE SET source=excluded.source,item=excluded.item,chosen_rule=excluded.chosen_rule,created=clock_timestamp()',
    [owner,day,kind,source,item,revision]);
  else await db.query('DELETE FROM kibo_rank.targets WHERE owner=$1 AND d=$2 AND kind=$3',[owner,day,kind]);
  check(day===targetWindow(region,kind,await clock(db)).next,409,'closed');
  return {region,day,kind,source,item};
}
