import {randomBytes} from 'node:crypto';
import {devices,disconnect,identity,ownerLock,principal,retired,secret} from './devices.mjs';
import {check,hash,inspect,verify,shape,integer} from './receipts.mjs';
import {project,derive} from './records.mjs';
import {putClaims,readClaims,writeScores,transaction} from './database.mjs';
import {revision} from './measure.mjs';
import {limited,bestByMode} from './criteria.mjs';
import {coverage,dateRange} from './window.mjs';
import {selectPanels,savePanel} from './panels.mjs';
import {companions} from './companions.mjs';
import {choices,saveChoice} from './goals.mjs';
import {lastCivil,projection,recalculate,queueProfileDays} from './rebuild.mjs';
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
  const {rows}=await db.query('SELECT owner, floor(extract(epoch FROM expiry-clock_timestamp()))::int AS seconds FROM kibo_rank.sessions WHERE digest=$1 AND purpose=1 AND expiry>clock_timestamp()',[browserDigest(session)]);
  check(rows.length===1,401,'expired');
  check(rows[0].seconds>0,401,'expired');
  return rows[0];
};
const clean=async db=>db.query('DELETE FROM kibo_rank.sessions WHERE expiry<=now()');

// Do not transmit a stable identity outside the authenticated request or
// export a key, code, expiry secret or public profile URL.
export class Rankings {
  constructor(pool,normalize,calendar,rules={}) {
    this.pool=pool;this.normalize=normalize;this.calendar=calendar;this.rules=rules;
  }
  async compute(db,owner,region,details=false) {
    const data=await readClaims(db,owner);
    const cal=await this.calendar()||{events:[]};
    const targets=(await db.query('SELECT kind,d::text AS day,source,item,chosen_rule FROM kibo_rank.targets WHERE owner=$1 ORDER BY d DESC,kind',[owner])).rows;
    const goals=new Map(targets.map(t=>[t.kind+'/'+t.day+'/'+t.source,t.item]));
    const state=derive(data,region,cal,lastCivil(region),{...this.rules,target:(kind,day,source)=>goals.get(kind+'/'+day+'/'+source)});
    const locked=new Set(targets.filter(x=>x.chosen_rule===revision).map(x=>[x.kind,x.day,x.source,x.item].join('/')));
    for(const {summary:s,code} of state.scored){
      if(s.target&&locked.has([code[0],s.day,s.egg||s.pool,s.target].join('/')))s.preset=true;
    }
    const panels=await selectPanels(db,owner,this.rules);
    state.scored.push(...panels.scores);
    if(details)state.receiptCoverage=coverage(data);
    state.panels={saved:panels.saved,comparison:panels.comparison};
    state.observations.targets=targets.slice(0,12);
    state.projection=projection(region,cal,this.rules);
    return state;
  }
  async refresh(db,owner,region,preferences='') {
    const state=await this.compute(db,owner,region);
    await writeScores(db,owner,region,state.scored);
    const next=revision+'/'+(this.rules.revision||'-');
    await db.query("UPDATE kibo_rank.members SET projection=$2,preference_rules=$3 WHERE owner=$1",[owner,state.projection,next]);
    if(preferences!==next)await queueProfileDays(db,owner,region);
    return state;
  }
  async maintain(limit=8){
    if(this.busy)return 0;
    this.busy=true;
    let changes=0;
    try{
      const cal=await this.calendar();
      for(const region of ['cn','jp','global']){
        const {rows}=await this.pool.query('SELECT owner,preference_rules FROM kibo_rank.members '+
          'WHERE region=$1 AND projection<>$2 ORDER BY changed_at LIMIT $3',[region,projection(region,cal,this.rules),limit]);
        for(const {owner,preference_rules} of rows)await transaction(this.pool,async db=>{
          await ownerLock(db,owner);
          if(!(await db.query('SELECT 1 FROM kibo_rank.members WHERE owner=$1 FOR UPDATE',[owner])).rowCount)return;
          await this.refresh(db,owner,region,preference_rules);
          changes++;
        });
        changes+=await recalculate(this.pool,region,this.rules,limit);
      }
      return changes;
    } finally {this.busy=false;}
  }
  async upload(key,document) {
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
      const member=await db.query('INSERT INTO kibo_rank.members AS m(owner,region) VALUES($1,$2) '+
        'ON CONFLICT(owner) DO UPDATE SET changed_at=now() WHERE m.region=$2 RETURNING preference_rules',[owner,region]);
      await putClaims(db,owner,region,claims);
      const {scored}=await this.refresh(db,owner,region,member.rows[0].preference_rules);
      return {v:3,region,status:scored.length?'ranked':'incomplete',received:claims.length,eligible:scored.length,rule:revision};
    });
    // The verified claim has already committed. A deferred peer comparison
    // must never cause another report upload or revoke that receipt.
    try {await recalculate(this.pool,region,this.rules,3);}catch(e){console.warn('ranking comparison deferred',e.code||e.name);}
    return result;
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
      return {code:code.match(/.{6}/g).join('-'),seconds:proofSeconds,region};
    });
  }
  async exchange(raw) {
    check(typeof raw==='string'&&raw.length<=48,401,'expired');
    const code=raw.replace(/[- ]/g,'').toLowerCase();
    check(/^[0-9a-f]{24}$/.test(code),401,'expired');
    const token=randomBytes(32).toString('hex'),digest=hash('code/',code);
    return transaction(this.pool,async db=>{
      const match=await db.query('SELECT owner FROM kibo_rank.sessions WHERE purpose=0 AND digest=$1 AND expiry>now()',[digest]);
      check(match.rowCount===1,401,'expired');
      const owner=match.rows[0].owner;
      const region=await getMember(db,owner,true);
      const consume=await db.query('DELETE FROM kibo_rank.sessions WHERE purpose=0 AND digest=$1 AND expiry>clock_timestamp() RETURNING owner',[digest]);
      check(consume.rowCount===1,401,'expired');
      await db.query("INSERT INTO kibo_rank.sessions VALUES($1,$2,1,now()+$3::int * interval '1 second')",
        [browserDigest(token),owner,sessionSeconds]);
      return {token,region,seconds:sessionSeconds};
    });
  }
  async loadout(key,document){
    const {region}=document;
    return transaction(this.pool,async db=>{
      const owner=await principal(db,key,region,true);
      check(await getMember(db,owner,true)===region,401,'credential');
      const {rows}=await db.query("SELECT preference_rules FROM kibo_rank.members WHERE owner=$1 AND "+
        "EXISTS (SELECT 1 FROM kibo_rank.claims WHERE owner=$1 AND region=$2 AND fresh)",[owner,region]);
      if(document.snapshot!==null)check(rows.length===1,409,'receipts');
      await savePanel(db,owner,document,this.rules);
      const state=await this.refresh(db,owner,region,rows[0]?.preference_rules);
      return {region,slot:document.slot,status:document.snapshot===null?'removed':'saved',
        eligible:state.scored.filter(row=>row.code.startsWith('E')).length};
    });
  }
  async companions(session,query){
    return transaction(this.pool,async db=>{
      await db.query('SET TRANSACTION ISOLATION LEVEL REPEATABLE READ, READ ONLY');
      const {owner}=await memberOf(db,session);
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
    return transaction(this.pool,async db=>{
      await db.query('SET TRANSACTION ISOLATION LEVEL REPEATABLE READ, READ ONLY');
      const {owner}=await memberOf(db,session);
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
  async goals(session,info,stamp){
    return transaction(this.pool,async db=>{
      const {owner}=await memberOf(db,session);
      const region=await getMember(db,owner,true);
      await memberOf(db,session);
      check(stamp===binding(session),401,'changed');
      return info?saveChoice(db,owner,region,this.rules,info):choices(db,owner,region,this.rules);
    });
  }
  async logout(session) {
    if(secret(session))await this.pool.query('DELETE FROM kibo_rank.sessions WHERE purpose=1 AND digest=$1',[browserDigest(session)]);
  }
  async revoke(key,region,forget=false) {
    return transaction(this.pool,async db=>{
      const owner=await principal(db,key,region,true);
      if(forget)check(owner.equals(identity(key,region)),403,'denied');
      const active=await db.query('SELECT region FROM kibo_rank.members WHERE owner=$1 FOR UPDATE',[owner]);
      if(active.rowCount&&forget)await disconnect(db,owner);
      if(active.rowCount&&forget)await db.query('INSERT INTO kibo_rank.retired VALUES ($1) ON CONFLICT DO NOTHING',[retired(key,region)]);
      if(active.rowCount)await db.query(forget?'DELETE FROM kibo_rank.members WHERE owner=$1':'DELETE FROM kibo_rank.sessions WHERE owner=$1',[owner]);
      return {region,status:forget?'forgotten':'revoked'};
    });
  }
  async mine({key,region,session,code='',offset=0,compact=false}) {
    check(typeof compact==='boolean'&&(!compact||!!key));
    const page=compact?24:80;
    check(integer(offset,0,20000)&&typeof code==='string'&&(!code||/^[A-E]\d\d$/.test(code)));
    return transaction(this.pool,async db=>{
      // Counts, receipt history and panel evidence use the same committed
      // snapshot, even while the daily reconciliation worker runs.
      await db.query('SET TRANSACTION ISOLATION LEVEL REPEATABLE READ, READ ONLY');
      const {owner,seconds}=key?{owner:await principal(db,key,region)}:await memberOf(db,session);
      const {rows:[profile]}=await db.query(
        'SELECT region,transaction_timestamp() AS asof,'+
        (key||compact||offset||code?'NULL AS accepted,NULL AS pending ':
          '(SELECT count(*)::int FROM kibo_rank.claims WHERE owner=$1 AND fresh) AS accepted,'+
          '(SELECT count(*)::int FROM kibo_rank.claims WHERE owner=$1 AND NOT fresh) AS pending ')+
        'FROM kibo_rank.members WHERE owner=$1',[owner]);
      check(profile,401,'credential');
      const area=profile.region;
      // Even a compact page must use the identical measurement, rank and
      // comparison as the website. It omits profiles and receipt history.
      const {rows}=await db.query(
        "WITH personal AS (SELECT * FROM kibo_rank.visible WHERE region=$1 AND owner=$2 AND rule=$3 "+
        "AND ($4='' OR code=$4) ORDER BY code,cohort DESC LIMIT $6 OFFSET $5) "+
        "SELECT p.code,p.cohort,p.summary,p.rule,count(*)::int AS n,"+
        "(count(*) FILTER (WHERE allr.score>p.score))::int AS ahead,"+
        "(count(*) FILTER (WHERE allr.score=p.score))::int AS tied,"+
        budgetCounts+
        "percentile_cont(.5) WITHIN GROUP (ORDER BY allr.score::float8) AS median, "+
        "abs(min(allr.score::float8) FILTER (WHERE allr.score>p.score)) AS above, "+
        "abs(max(allr.score::float8) FILTER (WHERE allr.score<p.score)) AS below, "+
        "max(allr.score::float8) FILTER (WHERE p.code LIKE 'E%') AS high "+
        "FROM personal p JOIN kibo_rank.visible allr USING(region,rule,code,cohort) "+
        "GROUP BY p.code,p.cohort,p.summary,p.rule ORDER BY p.code,p.cohort DESC",
        [area,owner,revision,code,offset,page+1]);
      const result={v:3,region:area,seconds,asOf:profile.asof.toISOString(),rule:revision,
        items:rows.slice(0,page).map(({median,high,above,below,budget_n,budget_ahead,budget_tied,
          summary:{intervals,...summary},...r})=>({...r,summary,rank:r.ahead+1,
          ...(budget_n>0?{budget:{n:budget_n,rank:budget_ahead+1,tied:budget_tied}}:{}),
          ...(high!==null&&r.n>=3&&!limited(r.code,r.n)?{median,high}:{}),
          ...(r.n>=3&&!limited(r.code,r.n)?
             {benchmark:{median:Math.abs(median),above,below}}:{})})),more:rows.length>page};
      if(!key)result.form=binding(session);
      if(!compact&&!offset&&!code) {
        const {observations,panels,receiptCoverage}=await this.compute(db,owner,area,!key);
        if(!key){
          result.coverage=receiptCoverage;
          // Usually all results fit on the current page. For a longer history
          // read group counts once, without fetching other people's details.
          const eligible=result.more?(await db.query(`
            WITH mine AS (
              SELECT code,cohort,score,(row_number() OVER(ORDER BY code,cohort DESC)-1)::int AS idx
              FROM kibo_rank.visible WHERE region=$1 AND owner=$2 AND rule=$3
              ORDER BY code,cohort DESC LIMIT 20080
            )
            SELECT m.code,m.cohort,m.idx,count(*)::int AS n,
              (1+count(*) FILTER (WHERE v.score>m.score))::int AS rank,
              count(*) FILTER (WHERE v.score=m.score)::int AS tied
            FROM mine m JOIN kibo_rank.visible v USING(code,cohort)
            WHERE v.region=$1 AND v.rule=$3 GROUP BY m.code,m.cohort,m.idx
            ORDER BY m.idx`,[area,owner,revision])).rows:result.items.map((r,idx)=>({...r,idx}));
          result.highlights=bestByMode(eligible).map(({code,cohort,rank,tied,n,idx})=>({code,cohort,rank,tied,n,idx}));
        }
        if(!key)result.acceptance={accepted:profile.accepted,pending:profile.pending};
        if(!key&&panels.saved.length)result.panels=panels;
        for(const k of Object.keys(observations))observations[k]=observations[k].slice(-45);
        result.observations=observations;
      }
      return result;
    });
  }
}
