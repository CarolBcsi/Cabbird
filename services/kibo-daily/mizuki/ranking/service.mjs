import {addCardDetails} from './card-details.mjs';
import {codes} from './catalog.mjs';
import {randomBytes,randomInt} from 'node:crypto';
import {devices,disconnect,identity,ownerLock,principal,retired,secret} from './devices.mjs';
import {check,hash,inspect,verify,shape,integer} from './receipts.mjs';
import {project,derive} from './records.mjs';
import {edition,putClaims,readClaims,writeScores,transaction} from './database.mjs';
import {prepareErasure} from './history.mjs';
import {storeGrades,refreshGrades} from './grade-groups.mjs';
import {tierCodes} from './ordinal.mjs';
import {revision} from './measure.mjs';
import {limited,bestByMode} from './criteria.mjs';
import {coverage,dateRange} from './window.mjs';
import {selectPanels,savePanel,validatePanel} from './panels.mjs';
import {companions,saveCompanion} from './companions.mjs';
import {choices,saveChoice} from './goals.mjs';
import {manage} from './showcase.mjs';
import {lastCivil,projection,affected,recalculate,queueProfileDays} from './rebuild.mjs';
export {lastCivil} from './rebuild.mjs';

// Private equal-budget aggregates use the identical public cohort. A
// matching pool on its own does not prove an identical starting position.
const equalBudget=`
    p.code IN ('A05','A13','B01','B03','B04','B05','B06','B07','C02','C04','D01','D02')
    AND p.summary->>'n'=allr.summary->>'n'
    AND (p.code NOT IN ('A05','A13') OR
         (p.summary->>'carry'=allr.summary->>'carry' AND p.summary->>'version'=allr.summary->>'version'))`;
const budgetCounts=`
    count(*) FILTER (WHERE ${equalBudget})::int AS budget_n,
    count(*) FILTER (WHERE ${equalBudget} AND allr.score>p.score)::int AS budget_ahead,
    count(*) FILTER (WHERE ${equalBudget} AND allr.score=p.score)::int AS budget_tied, `;

// One bounded, discrete sample of the existing same-cohort values. Browser
// only: never add requests or bytes to the compact in-game polling path.
const quantiles=Array.from({length:21},(_,i)=>i/20).join(',');
const distribution='percentile_disc(ARRAY['+quantiles+']::float8[]) '+
    'WITHIN GROUP (ORDER BY allr.score::float8 DESC) AS quantiles, ';

export const proofSeconds=600;
export const sessionSeconds=1800;

const browserDigest=t=>hash('browser/',t);
// A second tab can redeem a different code between reading a form and
// submitting it. This hint is specific to the temporary browser session,
// separated from its secret, DB digest and the player's pseudonym.
const binding=t=>hash('target-form/',t).toString('hex').slice(0,32);

const getMember=async(db,owner,lock=false)=>{
  const {rows}=await db.query('SELECT region FROM kibo_rank.members WHERE owner=$1'+(lock?' FOR UPDATE':''),[owner]);
  check(rows.length===1,401,'credential');
  return rows[0].region;
};
const memberOf=async(db,session)=>{
  check(secret(session),401,'expired');
  const {rows}=await db.query('SELECT owner, choices, publish, floor(extract(epoch FROM expiry-clock_timestamp()))::int AS seconds FROM kibo_rank.sessions JOIN kibo_rank.reviews USING(digest) WHERE digest=$1 AND purpose=1 AND active AND expiry>clock_timestamp()',[browserDigest(session)]);
  check(rows.length===1,401,'expired');
  check(rows[0].seconds>0,401,'expired');
  return rows[0];
};
const clean=async db=>db.query(`DELETE FROM kibo_rank.sessions WHERE ctid IN (
  SELECT ctid FROM kibo_rank.sessions WHERE expiry<=now() ORDER BY expiry LIMIT 32 FOR UPDATE SKIP LOCKED)`);

// A private read may decompress older blocks. Validate again after its
// repeatable-read snapshot has closed: logout, expiry, account erasure or
// unlinking a device must not release an in-flight response to an old grant.
async function readFor(pool,{key,region,session},work) {
  const {owner,result}=await transaction(pool,async db=>{
    await db.query('SET TRANSACTION ISOLATION LEVEL REPEATABLE READ, READ ONLY');
    const grant=key?{owner:await principal(db,key,region)}:await memberOf(db,session);
    return {owner:grant.owner,result:await work(db,grant)};
  });
  if(key){
    const id=identity(key,region);
    const active=await pool.query(`SELECT FROM kibo_rank.members m WHERE m.owner=$1 AND region=$2
      AND ($1=$3 OR EXISTS(SELECT FROM kibo_rank.devices d WHERE d.owner=m.owner AND d.device=$3))`,[owner,region,id]);
    check(active.rowCount,401,'credential');
  }else{
    const current=await memberOf(pool,session);
    check(current.owner.equals(owner),401,'changed');
    if(result?.seconds!==undefined)result.seconds=current.seconds;
  }
  return result;
}

// Do not transmit a stable identity outside the authenticated request or
// export a key, code, expiry secret or public profile URL.
export class Rankings {
  constructor(pool,normalize,calendar,rules={}) {
    this.pool=pool;this.normalize=normalize;this.calendar=calendar;this.rules=rules;
  }
  async compute(db,owner,region,details=false,channels=null,calendar) {
    const data=await readClaims(db,owner,channels);
    const cal=calendar||await this.calendar()||{events:[]};
    const targets=(await db.query('SELECT kind,d::text AS day,source,item,chosen_rule FROM kibo_rank.targets WHERE owner=$1 ORDER BY d DESC,kind',[owner])).rows;
    const goals=new Map(targets.map(t=>[t.kind+'/'+t.day+'/'+t.source,t.item]));
    const state=derive(data,region,cal,lastCivil(region),{...this.rules,target:(kind,day,source)=>goals.get(kind+'/'+day+'/'+source)});
    const locked=new Set(targets.filter(x=>x.chosen_rule===revision).map(x=>[x.kind,x.day,x.source,x.item].join('/')));
    for(const {summary:s,code} of state.scored){
      if(s.target&&locked.has([code[0],s.day,s.egg||s.pool,s.target].join('/')))s.preset=true;
    }
    const panels=channels&&!channels.includes(3)?{scores:[],saved:[]}:await selectPanels(db,owner,this.rules);
    state.scored.push(...panels.scores);
    if(details)state.receiptCoverage=coverage(data);
    state.panels={saved:panels.saved,comparison:panels.comparison};
    state.observations.targets=targets.slice(0,12);
    state.projection=projection(region,cal,this.rules);
    return state;
  }
  async refresh(db,owner,region,preferences='',channels=null,calendar) {
    // An equipment swap never has to read the player's draw or egg history.
    // Keep all days of a changed channel together for cross-day carry, civil
    // dates and best-of-species. Only changed groups are actually rewritten.
    const groups=channels?.flatMap(c=>[['B','C'],['A'],['D'],['E']][c])||null;
    const state=await this.compute(db,owner,region,false,channels,calendar);
    await writeScores(db,owner,region,state.scored.filter(row=>!tierCodes.includes(row.code)),groups);
    if(!channels||channels.includes(0))await storeGrades(db,owner,region,state.gradeSets);
    const next=revision+'/'+(this.rules.versions?.pet||this.rules.revision||'-');
    await db.query("UPDATE kibo_rank.members SET projection=$2,preference_rules=$3,dirty_channels=0 WHERE owner=$1",[owner,state.projection,next]);
    if(preferences!==next&&(!channels||channels.some(ch=>ch===0||ch===2)))await queueProfileDays(db,owner,region);
    return state;
  }
  async maintain(limit=8,recentOnly=false){
    if(this.busy)return 0;
    this.busy=true;
    let changes=0;
    try{
      const cal=await this.calendar();
      for(const region of ['cn','jp','global']){
        const version=projection(region,cal,this.rules);
        const {rows}=await this.pool.query('SELECT owner FROM kibo_rank.members '+
          'WHERE region=$1 AND ((projection<>$2 AND NOT $4::boolean) OR dirty_channels<>0) ORDER BY changed_at LIMIT $3',[region,version,limit,recentOnly]);
        for(const {owner} of rows)await transaction(this.pool,async db=>{
          await ownerLock(db,owner);
          const {rows:[member]}=await db.query('SELECT projection,dirty_channels,preference_rules FROM kibo_rank.members WHERE owner=$1 FOR UPDATE',[owner]);
          if(!member)return;
          const channels=affected(member.projection,version,[],member.dirty_channels);
          if(channels&&!channels.length)return;
          await this.refresh(db,owner,region,member.preference_rules,channels,cal);
          changes++;
        });
        changes+=await recalculate(this.pool,region,this.rules,limit,recentOnly);
        changes+=await refreshGrades(this.pool,region,limit*4);
      }
      return changes;
    } finally {this.busy=false;}
  }
  async upload(key,document,metrics) {
    shape(document,['region','consent','v','receipts']);
    const {region,v,consent,receipts}=document;
    identity(key,region);
    check(v===3&&consent===true,403,'consent');
    const claims=await inspect(receipts,region,this.normalize,project);
    const result=await transaction(this.pool,async db=>{
      // Lock the underlying receipt first, as does the update trigger.
      await verify(db,region,claims);
      const owner=await principal(db,key,region,true);
      const blocked=await db.query('SELECT 1 FROM kibo_rank.retired WHERE digest=$1',[retired(key,region)]);
      check(!blocked.rowCount,410,'retired');
      await db.query('INSERT INTO kibo_rank.members(owner,region) VALUES($1,$2) ON CONFLICT(owner) DO NOTHING',[owner,region]);
      const {rows:[member]}=await db.query('SELECT projection,dirty_channels,preference_rules FROM kibo_rank.members WHERE owner=$1 AND region=$2 FOR UPDATE',[owner,region]);
      check(member,409,'changed');
      const channels=await putClaims(db,owner,region,claims);
      const calendar=await this.calendar()||{events:[]};
      const work=affected(member.projection,projection(region,calendar,this.rules),channels,member.dirty_channels);
      if(channels.length)await db.query('UPDATE kibo_rank.members SET changed_at=now() WHERE owner=$1',[owner]);
      if(!work||work.length)await this.refresh(db,owner,region,member.preference_rules,work,calendar);
      const {rows:[{eligible}]}=await db.query(
        'SELECT ((SELECT count(*)+6*count(*) FILTER(WHERE code=\'B01\' AND summary ? \'counts\') FROM kibo_rank.results WHERE owner=$1)+(SELECT count(*) FROM kibo_rank.grade_sets WHERE owner=$1))::int AS eligible',[owner]);
      return {replayed:work?.length===0,v:3,region,status:eligible?'ranked':'incomplete',received:claims.length,eligible,rule:revision};
    });
    const {replayed,...receipt}=result;
    if(replayed){
      metrics?.record('replay');
      return receipt;
    }
    // The verified claim has already committed. A deferred peer comparison
    // must never cause another report upload or revoke that receipt.
    try {
      await recalculate(this.pool,region,this.rules,3);
      if(claims.some(c=>c.channel===0))await refreshGrades(this.pool,region,12);
    }catch(e){console.warn('ranking comparison deferred',e.code||e.name);}
    return receipt;
  }
  async devices(key,doc){return devices(this.pool,key,doc);}
  async issue(key,region) {
    identity(key,region);
    // 96 random bits. Rotating the code retires old codes and the old browser.
    const code=randomBytes(12).toString('hex');
    return transaction(this.pool,async db=>{
      const owner=await principal(db,key,region,true);
      await getMember(db,owner,true);
      await clean(db);
      await db.query('DELETE FROM kibo_rank.sessions WHERE owner=$1',[owner]);
      await db.query("INSERT INTO kibo_rank.sessions VALUES($1,$2,0,now()+$3::int * interval '1 second')",
        [hash('code/',code),owner,proofSeconds]);
      const withdrawal=randomBytes(32).toString('hex');
      await db.query('INSERT INTO kibo_rank.reviews(digest,issuer,withdrawal) VALUES($1,$2,$3)',
        [hash('code/',code),identity(key,region),hash('withdraw/',withdrawal)]);
      return {code:code.match(/.{6}/g).join('-'),seconds:proofSeconds,region,withdrawal};
    });
  }
  async exchange(raw) {
    check(typeof raw==='string'&&raw.length<=48,401,'expired');
    const code=raw.replace(/[- ]/g,'').toLowerCase();
    check(/^[0-9a-f]{24}$/.test(code),401,'expired');
    const token=randomBytes(32).toString('hex'),digest=hash('code/',code);
    // A browser cannot read the profile by being the first to present a
    // code. The digest of its HttpOnly cookie is bound to a single request.
    const digits=String(randomInt(1000000)).padStart(6,'0');
    return transaction(this.pool,async db=>{
      const match=await db.query('SELECT owner FROM kibo_rank.sessions WHERE purpose=0 AND digest=$1 AND expiry>now()',[digest]);
      check(match.rowCount===1,401,'expired');
      const region=await getMember(db,match.rows[0].owner,true);
      const {rows}=await db.query(`UPDATE kibo_rank.reviews r SET
          browser=$2,requested=clock_timestamp(),challenge=$3 FROM kibo_rank.sessions s
        WHERE r.digest=$1 AND s.digest=r.digest AND s.purpose=0 AND s.expiry>clock_timestamp()
          AND r.browser IS NULL RETURNING r.challenge,r.requested,
          floor(extract(epoch FROM s.expiry-clock_timestamp()))::int AS seconds`,
        [digest,browserDigest(token),digits]);
      check(rows[0]?.seconds>0,401,'expired');
      return {token,region,status:'pending',...rows[0]};
    });
  }
  async review(key,doc){
    shape(doc,['region','operation','request']);
    const {region,operation,request}=doc;
    const inspect=operation==='inspect',choices=operation==='goals';
    const publish=operation==='showcase';
    check(inspect||choices||publish||operation==='approve'||operation==='reject');
    check(inspect?request===undefined:typeof request==='string'&&/^[0-9a-f]{32}$/.test(request));
    return transaction(this.pool,async db=>{
      const owner=await principal(db,key,region,true);
      check(await getMember(db,owner,true)===region,401,'credential');
      const issuer=identity(key,region);
      const {rows:[entry]}=await db.query(`SELECT r.digest,r.browser,r.challenge,r.requested,r.withdrawal,
          floor(extract(epoch FROM s.expiry-clock_timestamp()))::int AS seconds
        FROM kibo_rank.sessions s JOIN kibo_rank.reviews r USING(digest)
        WHERE s.owner=$1 AND s.purpose=0 AND r.issuer=$2 AND s.expiry>clock_timestamp() FOR UPDATE`,[owner,issuer]);
      if(inspect&&!entry)return {region,status:'absent'};
      check(entry?.seconds>0,401,'expired');
      if(inspect&&!entry.browser)return {region,status:'waiting',seconds:entry.seconds};
      check(entry.browser,401,'expired');
      // The six digits are for human comparison only. A stale click must
      // never approve the next browser, even when the digits coincide.
      const tag=hash('review/',entry.browser).toString('hex').slice(0,32);
      if(inspect)return {region,status:'pending',request:tag,challenge:entry.challenge,
        requested:entry.requested,seconds:entry.seconds};
      check(request===tag,401,'expired');
      const used=await db.query('DELETE FROM kibo_rank.sessions WHERE digest=$1 AND purpose=0 AND expiry>clock_timestamp()',[entry.digest]);
      check(used.rowCount===1,401,'expired');
      if(operation==='reject')return {region,status:'rejected'};
      await db.query("INSERT INTO kibo_rank.sessions VALUES($1,$2,1,clock_timestamp()+$3::int * interval '1 second')",
        [entry.browser,owner,sessionSeconds]);
      await db.query('INSERT INTO kibo_rank.reviews(digest,issuer,choices,withdrawal,publish) VALUES($1,$2,$3,$4,$5)',[entry.browser,issuer,choices,entry.withdrawal,publish]);
      return {region,status:'approved',seconds:sessionSeconds,choices,publish};
    });
  }
  async authorization(session,form){
    check(secret(session),401,'expired');
    const digest=browserDigest(session);
    return transaction(this.pool,async db=>{
      const {rows:[entry]}=await db.query(`SELECT s.purpose,r.requested,r.challenge,m.region,r.active,
          floor(extract(epoch FROM s.expiry-clock_timestamp()))::int AS seconds
        FROM kibo_rank.reviews r JOIN kibo_rank.sessions s USING(digest)
        JOIN kibo_rank.members m USING(owner) WHERE s.expiry>clock_timestamp() AND
          ((s.purpose=0 AND r.browser=$1) OR (s.purpose=1 AND s.digest=$1))`,[digest]);
      check(entry?.seconds>0,401,'expired');
      const {region,seconds,challenge,requested,active}=entry;
      if(form!==undefined)check(active&&binding(session)===form,401,'changed');
      if(!entry.purpose)return {region,seconds,status:'pending',challenge,requested};
      if(active)return {region,seconds,status:'approved'};
      // Replace the wait-only cookie at the privilege boundary. The deadline
      // is measured from the plugin's approval, never extended by resuming.
      const token=randomBytes(32).toString('hex'),next=browserDigest(token);
      const changed=await db.query(`UPDATE kibo_rank.sessions SET digest=$2
        WHERE digest=$1 AND purpose=1 AND expiry>clock_timestamp()`,[digest,next]);
      check(changed.rowCount===1,401,'expired');
      check((await db.query('UPDATE kibo_rank.reviews SET active=true WHERE digest=$1 AND NOT active',[next])).rowCount===1,401,'expired');
      return {token,region,seconds,status:'approved'};
    });
  }
  async loadout(key,document){
    const {region}=document;
    return transaction(this.pool,async db=>{
      const owner=await principal(db,key,region,true);
      check(await getMember(db,owner,true)===region,401,'credential');
      const {rows}=await db.query("SELECT projection,dirty_channels,preference_rules FROM kibo_rank.members WHERE owner=$1 AND "+
        "EXISTS (SELECT 1 FROM kibo_rank.claims WHERE owner=$1 AND region=$2 AND fresh)",[owner,region]);
      if(document.snapshot!==null)check(rows.length===1,409,'receipts');
      if(document.subject==='companion'){
        await saveCompanion(db,owner,document,this.rules);
        return {region,subject:'companion',slot:document.slot,status:document.snapshot===null?'removed':'saved',eligible:0};
      }
      // Legacy clients sometimes include just the species. A character
      // upload has no companion data unless a verified partner was selected.
      const snap=document.snapshot;
      if(snap && snap.pet!==null && !Object.hasOwn(snap,'companion')){
        validatePanel(snap,this.rules);
        document={...document,snapshot:{...snap,pet:null}};
      }
      const changed=await savePanel(db,owner,document,this.rules);
      if(!changed){
        const {rows:[count]}=await db.query("SELECT count(*)::int AS eligible FROM kibo_rank.visible WHERE owner=$1 AND region=$2 AND rule=$3 AND code LIKE 'E%'",[owner,region,revision]);
        return {region,slot:document.slot,status:document.snapshot===null?'removed':'saved',
          eligible:count.eligible,unchanged:true};
      }
      const calendar=await this.calendar()||{events:[]};
      const work=affected(rows[0]?.projection,projection(region,calendar,this.rules),[3],rows[0]?.dirty_channels);
      const state=await this.refresh(db,owner,region,rows[0]?.preference_rules,work,calendar);
      return {region,slot:document.slot,status:document.snapshot===null?'removed':'saved',
        eligible:state.scored.filter(row=>row.code.startsWith('E')).length};
    });
  }
  async companions(session,query){
    return readFor(this.pool,{session},async(db,{owner})=>{
      const region=await getMember(db,owner);
      check(query.form===binding(session),401,'changed');
      return companions(db,owner,region,this.rules,query);
    });
  }
  async reference(session,query){
    shape(query,['form','code','cohort','days']);
    const {code,cohort,days,form}=query;
    const period=dateRange(code,cohort,days);
    check(period,422,'range');
    return readFor(this.pool,{session},async(db,{owner})=>{
      const region=await getMember(db,owner);
      check(form===binding(session),401,'changed');
      // Require an observed starting point on this account. A date change
      // cannot substitute a different species, map, recipe, method or rule.
      const {rows}=await db.query(
        'WITH permitted AS (SELECT 1 FROM kibo_rank.visible WHERE owner=$1 AND region=$2 AND code=$3 AND cohort=$4 AND rule=$5), '+
        'daily AS (SELECT owner,cohort,score FROM kibo_rank.visible WHERE region=$2 AND code=$3 AND rule=$5 AND '+
        'cohort=ANY($6::text[]) AND EXISTS(SELECT 1 FROM permitted)), '+
        'best AS (SELECT owner,max(score) AS score FROM daily GROUP BY owner), '+
        'mine AS (SELECT score FROM best WHERE owner=$1) '+
        `SELECT count(*)::int AS n,abs(mine.score)::float8 AS value,
          (SELECT jsonb_build_object('day',left(cohort,10),'value',abs(score)) FROM daily
             WHERE owner=$1 AND cohort<$4 ORDER BY cohort DESC LIMIT 1) AS previous,`+
        ' (1+count(*) FILTER (WHERE best.score>mine.score))::int AS rank,'+
        ' (count(*) FILTER (WHERE best.score=mine.score))::int AS tied FROM best CROSS JOIN mine GROUP BY mine.score',
        [owner,region,code,cohort,revision,Array.from({length:days},(_,i)=>
          new Date(Date.parse(period.start)+i*86400000).toISOString().slice(0,10)+period.suffix)]);
      check(rows.length===1,409,'changed');
      const {previous,...result}=rows[0];
      return {start:period.start,end:period.end,days,rule:revision,...result,...(previous?{previous}:{})};
    });
  }
  async portfolio(session,doc){
    const {form,...info}=doc;
    return transaction(this.pool,async db=>{
      await db.query('SET TRANSACTION ISOLATION LEVEL REPEATABLE READ');
      const {owner}=await memberOf(db,session);
      const region=await getMember(db,owner,true);
      const grant=await memberOf(db,session);
      check(form===binding(session),401,'changed');
      return manage(db,owner,region,session,grant.publish,info);
    });
  }
  async goals(session,info,stamp){
    return transaction(this.pool,async db=>{
      const {owner}=await memberOf(db,session);
      const region=await getMember(db,owner,true);
      const auth=await memberOf(db,session);
      check(stamp===binding(session),401,'changed');
      if(info)check(auth.choices,403,'readonly');
      return info?saveChoice(db,owner,region,this.rules,info):choices(db,owner,region,this.rules);
    });
  }
  // Switching game profiles can close a single browser grant, even when
  // a connection fails and the client retries after issuing a new code.
  // This capability cannot be used for any read, or to revoke a newer grant.
  async dismiss(token){
    check(secret(token),401,'credential');
    const grant=hash('withdraw/',token);
    await transaction(this.pool,async db=>{
      const {rows:[row]}=await db.query('SELECT owner FROM kibo_rank.sessions JOIN kibo_rank.reviews USING(digest) WHERE withdrawal=$1',[grant]);
      if(!row)return;
      await db.query('SELECT owner FROM kibo_rank.members WHERE owner=$1 FOR UPDATE',[row.owner]);
      await db.query('DELETE FROM kibo_rank.sessions WHERE owner=$1 AND digest=(SELECT digest FROM kibo_rank.reviews WHERE withdrawal=$2)',[row.owner,grant]);
    });
    return {status:'closed'};
  }
  async logout(session) {
    if(!secret(session))return;
    const digest=browserDigest(session);
    await transaction(this.pool,async db=>{
      const {rows:[row]}=await db.query('SELECT owner FROM kibo_rank.sessions JOIN kibo_rank.reviews USING(digest) WHERE digest=$1 OR browser=$1',[digest]);
      if(!row)return;
      await db.query('SELECT owner FROM kibo_rank.members WHERE owner=$1 FOR UPDATE',[row.owner]);
      await db.query('DELETE FROM kibo_rank.sessions WHERE owner=$1 AND (digest=$2 OR digest=(SELECT digest FROM kibo_rank.reviews WHERE browser=$2))',[row.owner,digest]);
    });
  }
  async revoke(key,region,forget=false) {
    const erase=await transaction(this.pool,async db=>{
      const owner=await principal(db,key,region,true);
      if(forget)check(owner.equals(identity(key,region)),403,'denied');
      const active=await db.query('SELECT region FROM kibo_rank.members WHERE owner=$1 FOR UPDATE',[owner]);
      const afterCommit=active.rowCount&&forget?await prepareErasure(db,owner):undefined;
      if(active.rowCount&&forget)await disconnect(db,owner);
      if(active.rowCount&&forget)await db.query('INSERT INTO kibo_rank.retired VALUES ($1) ON CONFLICT DO NOTHING',[retired(key,region)]);
      if(active.rowCount)await db.query(forget?'DELETE FROM kibo_rank.members WHERE owner=$1':'DELETE FROM kibo_rank.sessions WHERE owner=$1',[owner]);
      return afterCommit;
    });
    await erase?.();
    return {region,status:forget?'forgotten':'revoked'};
  }
  async insights(session,doc,policy){
    shape(doc,['form']);
    return readFor(this.pool,{session},async(db,{owner})=>{
      check(doc.form===binding(session),401,'changed');
      const region=await getMember(db,owner);
      const {observations,panels,receiptCoverage}=await this.compute(db,owner,region,true);
      for(const k of Object.keys(observations))observations[k]=observations[k].slice(-45);
      return {region,rule:revision,observations,coverage:receiptCoverage,...await edition(db,region,revision),
        ...(panels.saved.length&&!policy?.off('panels')?{panels}:{})};
    });
  }
  async mine({key,region,session,code='',offset=0,compact=false,overview=false,sheets=0},policy) {
    check(typeof overview==='boolean'&&(!overview||!key));
    const hidden=policy?.hidden||[];
    check(typeof compact==='boolean'&&(!compact||!!key));
    const page=compact?24:80;
    check(integer(offset,0,20000)&&typeof code==='string'&&(!code||codes.includes(code)));
    return readFor(this.pool,{key,region,session},async(db,{owner,seconds,choices,publish})=>{
      const {rows:[profile]}=await db.query(
        'SELECT region,transaction_timestamp() AS asof,'+
        (key||compact||offset||code?'NULL AS accepted,NULL AS pending ':
          '(SELECT coalesce(sum(revision-1),0)::float8 FROM kibo_rank.claims WHERE owner=$1) AS edits,'+
          '(SELECT count(*)::int FROM kibo_rank.claims WHERE owner=$1 AND fresh) AS accepted,'+
          '(SELECT count(*)::int FROM kibo_rank.claims WHERE owner=$1 AND NOT fresh) AS pending ')+
        'FROM kibo_rank.members WHERE owner=$1',[owner]);
      check(profile,401,'credential');
      const area=profile.region;
      // Even a compact page must use the identical measurement, rank and
      // comparison as the website. It omits profiles and receipt history.
      const {rows}=await db.query(
        "WITH personal AS (SELECT * FROM kibo_rank.visible WHERE region=$1 AND owner=$2 AND rule=$3 "+
        "AND ($4='' OR code=$4) AND NOT (code=ANY($7::text[])) ORDER BY code,cohort DESC LIMIT $6 OFFSET $5) "+
        "SELECT p.code,p.cohort,p.summary,p.rule,count(*)::int AS n,"+
        "(count(*) FILTER (WHERE allr.score>p.score))::int AS ahead,"+
        "(count(*) FILTER (WHERE allr.score=p.score))::int AS tied,"+
        budgetCounts+(!key&&!compact?distribution:'')+
        "percentile_cont(.5) WITHIN GROUP (ORDER BY allr.score::float8) AS median, "+
        "abs(min(allr.score::float8) FILTER (WHERE allr.score>p.score)) AS above, "+
        "abs(max(allr.score::float8) FILTER (WHERE allr.score<p.score)) AS below, "+
        "max(allr.score::float8) FILTER (WHERE p.code LIKE 'E%') AS high "+
        "FROM personal p JOIN kibo_rank.visible allr USING(region,rule,code,cohort) "+
        "GROUP BY p.code,p.cohort,p.summary,p.rule ORDER BY p.code,p.cohort DESC",
        [area,owner,revision,code,offset,page+1,hidden]);
      const result={v:3,region:area,seconds,asOf:profile.asof.toISOString(),rule:revision,
        items:rows.slice(0,page).map(({median,high,above,below,quantiles,budget_n,budget_ahead,budget_tied,
          summary:{intervals,...summary},...r})=>({...r,summary,rank:r.ahead+1,
          ...(budget_n>0?{budget:{n:budget_n,rank:budget_ahead+1,tied:budget_tied}}:{}),
          ...(high!==null&&r.n>=3&&!limited(r.code,r.n)?{median,high}:{}),
          ...(r.n>=3&&!limited(r.code,r.n)?
             {benchmark:{median:Math.abs(median),above,below},
               ...(quantiles?{distribution:quantiles.map(Math.abs)}:{})}:{})})),more:rows.length>page};
      if(!compact||sheets===1)await addCardDetails(db,owner,area,revision,result.items,hidden);
      Object.assign(result,await edition(db,area,revision));
      if(hidden.length)result.paused=hidden;
      if(!key)Object.assign(result,{form:binding(session),choices,publish});
      if(!compact&&!offset&&!code) {
        const {observations,panels,receiptCoverage}=overview?{}:await this.compute(db,owner,area,!key);
        if(!key){
          if(receiptCoverage)result.coverage=receiptCoverage;
          // Usually all results fit on the current page. For a longer history
          // read group counts once, without fetching other people's details.
          const eligible=result.more?(await db.query(`
            WITH mine AS (
              SELECT code,cohort,score,(row_number() OVER(ORDER BY code,cohort DESC)-1)::int AS idx
              FROM kibo_rank.visible WHERE region=$1 AND owner=$2 AND rule=$3 AND NOT (code=ANY($4::text[]))
              ORDER BY code,cohort DESC LIMIT 20080
            )
            SELECT m.code,m.cohort,m.idx,count(*)::int AS n,
              (1+count(*) FILTER (WHERE v.score>m.score))::int AS rank,
              count(*) FILTER (WHERE v.score=m.score)::int AS tied
            FROM mine m JOIN kibo_rank.visible v USING(code,cohort)
            WHERE v.region=$1 AND v.rule=$3 GROUP BY m.code,m.cohort,m.idx
            ORDER BY m.idx`,[area,owner,revision,hidden])).rows:result.items.map((r,idx)=>({...r,idx}));
          result.highlights=bestByMode(eligible).map(({code,cohort,rank,tied,n,idx})=>({code,cohort,rank,tied,n,idx}));
        }
        if(!key)result.acceptance={accepted:profile.accepted,pending:profile.pending,edits:profile.edits};
        if(overview)return result;
        if(!key&&panels.saved.length&&!policy?.off('panels'))result.panels=panels;
        for(const k of Object.keys(observations))observations[k]=observations[k].slice(-45);
        result.observations=observations;
      }
      return result;
    });
  }
}
