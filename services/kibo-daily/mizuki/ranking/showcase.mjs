import {createHmac,randomBytes} from 'node:crypto';
import {check,integer,shape,validRegion} from './receipts.mjs';
import {edition} from './database.mjs';
import {publicScope,codes} from './catalog.mjs';
import {revision} from './measure.mjs';

// Allow-list numbers, never opaque keys, free text, raw snapshots, or the
// original result object. Never mutate a published work when a player syncs.
const fields={
  A:'n pool carry first gap gold item remaining tens cycles',
  B:'species form n rare full renewed minutes deaths job amount factor individuals',
  C:'species form egg n full job factor individuals kinds samples',
  D:'pool boxes hitBoxes products rareCount count n duplicates tail samples',
  E:'hero level stat star enemy skill lv cap'
};
const fingerprint=`sha256(convert_to(jsonb_build_array(v.score,v.summary)::text,'UTF8'))`;
const idPattern=/^[a-f0-9]{32}$/;
const asId=id=>{
  check(typeof id==='string'&&idPattern.test(id));
  return Buffer.from(id,'hex');
};
const codeOK=value=>typeof value==='string'&&codes.includes(value);

function summarize(code,source,details){
  const summary={};
  if(!details)return summary;
  check(Number.isFinite(source.value));
  summary.value=source.value;
  if(source.method==='wilson'){
    const {hits,trials,rate,low,high}=source;
    check(integer(trials)&&integer(hits,0,trials)&&[low,rate,high].every(x=>Number.isFinite(x)&&x>=0&&x<=1));
    Object.assign(summary,{method:'wilson',hits,trials,rate,low,high});
  }
  for(const key of fields[code[0]].split(' '))
    if(integer(source[key],0))summary[key]=source[key];
  const list=(key,limit,n)=>{
    const a=source[key];
    if(Array.isArray(a)&&a.length<=n&&a.every(x=>integer(x,0,limit)))summary[key]=a;
  };
  if(code==='A09')list('awards',2147483647,10);
  if('BC'.includes(code[0])){
    if(source.axes?.length===6)list('axes',9,6);
    if(Number.isFinite(source.share))summary.share=source.share;
    if(code==='C12'&&Number.isFinite(source.raw))summary.raw=source.raw;
    if(source.method==='published-weights')summary.method=source.method;
    list('traits',2147483647,6);
    list('rainbow',2147483647,8);
  }
  if(code[0]==='D'&&Number.isFinite(source.productRate))summary.productRate=source.productRate;
  return summary;
}

async function current(db,owner,region,doc) {
  const {code,cohort,details,download}=doc;
  check(codeOK(code)&&typeof cohort==='string'&&cohort.length>0&&cohort.length<=512);
  check(typeof details==='boolean'&&typeof download==='boolean');
  const compare=doc.compare??false;
  check(typeof compare==='boolean'&&(!compare||(details&&['E01','E02','E03','E11'].includes(code))));
  const {rows:[row]}=await db.query(`
    SELECT v.summary,${fingerprint} AS fingerprint,
      (now() AT TIME ZONE 'UTC')::date::text AS day,
      count(*)::int AS n,
      (1+count(*) FILTER(WHERE p.score>v.score))::int AS rank,
      count(*) FILTER(WHERE p.score=v.score)::int AS tied
    FROM kibo_rank.visible v JOIN kibo_rank.visible p USING(region,code,cohort,rule)
    WHERE v.owner=$1 AND v.region=$2 AND v.code=$3 AND v.cohort=$4 AND v.rule=$5
    GROUP BY v.summary,v.score`,[owner,region,code,cohort,revision]);
  check(row,409,'changed');
  const {n,rank,tied,day}=row;
  const snapshot={region,details,download,...(compare?{compare}:{}),rule:revision,asOf:day,
    item:{code,cohort:details?publicScope(code,cohort):'',n,rank,tied,rule:revision,
      summary:summarize(code,row.summary,details)}};
  if(details){
    const record=await edition(db,region,revision);
    if(record.batchRef)Object.assign(snapshot,{batchRef:record.batchRef,batchTime:record.asOf,settling:record.settling});
  }
  return {snapshot,fingerprint:row.fingerprint};
}

export const matched=`EXISTS (SELECT 1 FROM kibo_rank.visible v
  WHERE v.owner=s.owner AND v.region=s.region AND v.rule=s.rule AND v.code=s.code
    AND v.cohort=s.cohort AND s.fingerprint=${fingerprint})`;
const toCard=row=>({card:row.card.toString('hex'),...row.snapshot,until:row.until});
const readCard=`s.card,s.snapshot,(s.expiry AT TIME ZONE 'UTC')::date::text AS until`;

// Called with the member locked and a second check of the session and
// form token. Listing is read-only. Changes require a separate grant.
export async function manage(db,owner,region,session,allowed,doc) {
  const {operation}=doc;
  if(operation==='list'){
    shape(doc,['operation']);
    const {rows}=await db.query(`SELECT ${readCard},(s.rule=$2 AND ${matched}) AS visible
      FROM kibo_rank.showcase s WHERE owner=$1 AND expiry>now()
      AND s.code<>'E10' AND (s.code<>'E07' OR s.rule=$2) ORDER BY issued DESC`,[owner,revision]);
    return {items:rows.map(r=>({...toCard(r),visible:r.visible}))};
  }
  if(operation==='compare'){
    shape(doc,['operation','code','cohort','card']);
    const {code,cohort,card}=doc;
    check(['E01','E02','E03','E11'].includes(code)&&typeof cohort==='string'&&cohort.length<=512);
    // The server matches exact private conditions. Neither side receives
    // a private key, the other player's loadout, or their member id.
    const {rows}=await db.query(`
      SELECT s.card,s.snapshot->'asOf' AS day,
        s.snapshot->'item'->'summary'->'value' AS value, mine.summary->'value' AS mine
      FROM kibo_rank.visible mine
      JOIN kibo_rank.showcase s USING(region,code,cohort,rule)
      JOIN kibo_rank.visible v ON v.owner=s.owner AND v.region=s.region
        AND v.rule=s.rule AND v.cohort=s.cohort AND v.code=s.code
      WHERE mine.owner=$1 AND mine.region=$2 AND mine.code=$3 AND mine.cohort=$4 AND mine.rule=$5
        AND s.owner<>mine.owner AND s.expiry>clock_timestamp() AND s.fingerprint=${fingerprint}
        AND s.snapshot @> '{"details":true,"compare":true}'::jsonb
        AND ($6::bytea IS NULL OR s.card=$6)
      ORDER BY v.score DESC,s.issued DESC,s.card LIMIT 12`,
      [owner,region,code,cohort,revision,card===undefined?null:asId(card)]);
    if(card!==undefined)check(rows.length===1,404,'missing');
    return {items:rows.map(r=>({card:r.card.toString('hex'),day:r.day,value:r.value,mine:r.mine}))};
  }
  check(allowed,403,'readonly');
  if(operation==='remove'){
    shape(doc,['operation','card']);
    const removed=await db.query('DELETE FROM kibo_rank.showcase WHERE owner=$1 AND card=$2',[owner,asId(doc.card)]);
    check(removed.rowCount===1,404,'missing');
    return {status:'removed'};
  }
  check(operation==='preview'||operation==='publish');
  shape(doc,['operation','code','cohort','details','download','compare','proof']);
  const {snapshot,fingerprint:source}=await current(db,owner,region,doc);
  const proof=createHmac('sha256',session).update('daily-showcase-v1/')
    .update(JSON.stringify([doc.cohort,snapshot])).update(source).digest('hex');
  if(operation==='preview')return {snapshot,proof};
  check(typeof doc.proof==='string'&&doc.proof===proof,409,'changed');
  await db.query('DELETE FROM kibo_rank.showcase WHERE expiry<=now()');
  const {rows:[existing]}=await db.query(`SELECT count(*)::int AS n FROM kibo_rank.showcase
    WHERE owner=$1 AND (code,cohort)<>($2,$3)`,[owner,doc.code,doc.cohort]);
  check(existing.n<16,409,'capacity');
  // Publishing a replacement invalidates the earlier card reference. A
  // retry after a lost response returns the same card, with the same expiry.
  const same=await db.query(`SELECT ${readCard} FROM kibo_rank.showcase s
    WHERE owner=$1 AND code=$2 AND cohort=$3 AND snapshot=$4::jsonb AND fingerprint=$5`,
    [owner,doc.code,doc.cohort,snapshot,source]);
  if(same.rowCount)return toCard(same.rows[0]);
  const {rows:[saved]}=await db.query(`INSERT INTO kibo_rank.showcase AS s
    (card,owner,region,code,cohort,rule,snapshot,fingerprint,downloadable)
    VALUES($1,$2,$3,$4,$5,$6,$7,$8,$9)
    ON CONFLICT(owner,code,cohort) DO UPDATE SET
      card=excluded.card,rule=excluded.rule,snapshot=excluded.snapshot,
      fingerprint=excluded.fingerprint,downloadable=excluded.downloadable,
      issued=excluded.issued,expiry=excluded.expiry RETURNING ${readCard}`,
    [randomBytes(16),owner,region,doc.code,doc.cohort,revision,snapshot,source,doc.download]);
  return toCard(saved);
}

// No user directory. The identifier belongs only to one publication.
// No caching of a revocable response. Recheck before a browser download.
export async function showcase(pool,doc,hidden=[]){
  shape(doc,['region','code','group','offset','download','hero']);
  const {region,code='',group='',offset=0,download}=doc;
  check(validRegion(region)&&(code===''||codeOK(code))&&integer(offset,0,20000));
  check(typeof group==='string'&&(!group||(/^[A-E]$/.test(group)&&(!code||code.startsWith(group)))));
  const hero=doc.hero??0;
  check(!Object.hasOwn(doc,'hero')||integer(hero,100000,199999)&&group==='E'&&download===undefined);
  const columns=`SELECT ${readCard} FROM kibo_rank.showcase s
    WHERE region=$1 AND rule=$2 AND expiry>clock_timestamp() AND ${matched}`;
  if(download!==undefined){
    const {rows:[row]}=await pool.query(columns+' AND card=$3 AND downloadable AND NOT (code=ANY($4::text[]))',[region,revision,asId(download),hidden]);
    check(row,404,'missing');
    return toCard(row);
  }
  const {rows}=await pool.query(columns+`
    AND ($3='' OR code=$3) AND ($4='' OR left(code,1)=$4)
    AND ($6::text='' OR snapshot#>>'{item,summary,hero}'=$6)
    AND NOT (code=ANY($7::text[])) ORDER BY issued DESC,card LIMIT 13 OFFSET $5`,[region,revision,code,group,offset,hero?String(hero):'',hidden]);
  return {items:rows.slice(0,12).map(toCard),more:rows.length>12};
}
