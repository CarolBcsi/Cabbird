// Enrich the selected private results from the same transaction as the
// standings. No extra writes, inventory, player token or off-page requests.
export async function addCardDetails(db,owner,region,revision,items,hidden) {
  const days=items.filter(r=>/^B0[1345678]$/.test(r.code)&&!r.summary.species);
  const codes=['B03','B05','B06','B04','B07'];
  if(days.length&&!codes.some(code=>hidden.includes(code))){
    const dates=[...new Set(days.map(r=>r.summary.day))];
    // Independent species counters are already present. Do not join them
    // into the ranking calculation, where they would multiply each score.
    const {rows}=await db.query(`
      SELECT left(cohort,10) AS day,code,(summary->>'species')::int AS species,
             (summary->>'amount')::int AS amount
        FROM kibo_rank.results
       WHERE owner=$1 AND region=$2 AND rule=$3 AND code=ANY($4::text[])
         AND left(cohort,10)=ANY($5::text[]) AND summary ? 'species' AND score>0
       ORDER BY 1,2,3`,[owner,region,revision,codes,dates]);
    const daily=new Map();
    for(const row of rows){
      const group=daily.get(row.day)||[];
      group.push(row);daily.set(row.day,group);
    }
    for(const {code,summary:s} of days){
      const featured=new Map(),counts=[0,0,0,0,0];
      for(const r of daily.get(s.day)||[]){
        if(!r.species||!r.amount)continue;
        counts[codes.indexOf(r.code)]+=r.amount;
        if(!s.form||r.code===code)featured.set(r.species,(featured.get(r.species)||0)+r.amount);
      }
      const total=[...featured.values()].reduce((a,b)=>a+b,0);
      if(!total||total!==(s.rare??s.amount??total)||total>s.n)continue;
      if(code==='B08'&&featured.size!==s.types)continue;
      s.specimens=[...featured].sort((a,b)=>b[1]-a[1]||a[0]-b[0]).slice(0,5);
      s.kinds=featured.size;
      if(code==='B01')s.forms=counts;
    }
  }
  const panels=items.filter(r=>['E01','E02','E07','E11'].includes(r.code));
  if(panels.length){
    // The same character may have two saved builds. Only one can
    // participate, and the builds are never combined.
    const {rows:[source]}=await db.query(`
      SELECT snapshot->'hero' AS hero,snapshot->'patch' AS patch,
             snapshot->'level' AS level,snapshot->'grade' AS grade,
             snapshot->'rank' AS rank,snapshot->'star' AS star,
             snapshot->'gear' AS gear,snapshot->'soul' AS soul
      FROM kibo_rank.loadouts WHERE owner=$1 AND participate`,[owner]);
    if(!source||!Array.isArray(source.gear))return;
    for(const {summary:s} of panels){
      if(!['hero','patch','level','grade','rank','star'].every(key=>source[key]===s[key]))continue;
      const [weapon,...gear]=source.gear;
      if(weapon)s.weapon=weapon;
      if(gear.some(Boolean))s.gear=gear.filter(Boolean);
      if(source.soul)s.soul=source.soul;
    }
    // Pull only the current build's public attribute cohorts. One indexed
    // join covers every E01/E07 sheet, including entries on another page.
    const stats=panels.filter(row=>['E01','E07'].includes(row.code));
    if(!stats.length||hidden.includes('E01'))return;
    const keys=[5,1,3,7,8,230,229,23,24,6,105,21,22,29,231];
    const prefix=[source.hero,source.patch,source.level,source.rank,source.star,source.grade].join('/');
    const {rows:values}=await db.query(`
      SELECT (me.summary->>'stat')::int AS id,(me.summary->>'value')::float8 AS value,
             CASE WHEN count(*)>=3 THEN
              (count(*) FILTER (WHERE v.score<me.score)+count(*) FILTER (WHERE v.score=me.score)*0.5)::float8/count(*)
             END AS mid
        FROM kibo_rank.visible me JOIN kibo_rank.visible v USING(region,rule,code,cohort)
       WHERE me.owner=$1 AND me.region=$2 AND me.rule=$3 AND me.code='E01'
         AND me.cohort=ANY($4::text[])
       GROUP BY me.cohort,me.summary`,[owner,region,revision,keys.map(id=>prefix+'/'+id)]);
    const byKey=new Map(values.map(r=>[r.id,r]));
    for(const {summary:s,cohort} of stats){
      if(cohort!==prefix+'/'+s.stat||byKey.get(s.stat)?.value!==s.value)continue;
      const active=keys.filter(k=>byKey.has(k));
      // Fixed order, with the chosen attribute always visible. Never pick
      // whichever stats happened to score highest. No made-up zero axes.
      const visible=active.includes(s.stat)&&active.indexOf(s.stat)<6?active.slice(0,6):
        [...active.slice(0,5),s.stat];
      s.cardStats=visible.map(id=>{
        const {value,mid}=byKey.get(id);
        return [id,value,mid===null?null:Math.round(10000*mid)];
      });
    }
  }
}
