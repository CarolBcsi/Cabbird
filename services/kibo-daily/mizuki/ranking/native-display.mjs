// The optional compact client dictionary is limited to the authenticated
// page. It never contains account keys, credentials, teammate data or links.
import {ticket} from './share-data.mjs';
import {encounterName,formName,languages,scoreText} from './catalog.mjs';

export function nativeDisplay(page,lang,labels,encounters,calendar,sheets=false){
  const names=Object.create(null),values=[];
  const clean=value=>typeof value==='string'&&value.length<=96&&
    !/[\p{Cc}\p{Cf}]|##|https?:|[<>]/iu.test(value)?value:'';
  const add=(key,value)=>{const text=clean(value);if(text)names[key]=text;};
  const item=id=>{if(Number.isSafeInteger(id)&&id>0)add(id,labels[id]);};
  for(const {code,cohort,summary:s} of page.items){
    for(const id of [s.hero,s.skill,s.item,s.species,s.egg,s.pet,s.factor,
      s.weapon?.[0],s.soul?.[0],...s.awards||[],...s.rainbow||[],...s.matched||[],...s.penalty||[],...s.traits||[]])item(id);
    if(sheets){
      for(const [id] of [...s.prizes||[],...s.specimens||[],...s.gear||[],...s.examples||[]])item(id);
      for(const [_,hero] of s.examples||[])item(hero);
    }
    if(code.startsWith('D'))item(s.pool);
    if(code.startsWith('A')&&s.pool){
      const occurrence=cohort.split('/')[2];
      const match=calendar?.events?.find(x=>x.occurrence===occurrence&&x.market===page.region&&
        x.id===s.pool&&x.kind===s.type&&x.version===s.version);
      if(match?.name)add('banner:'+occurrence,match.name+' · '+match.start.slice(0,10));
    }
    if(s.stage)add('stage:'+s.stage,encounterName({lang,encounters},'stage',s.stage));
    if(s.enemy)add('enemy:'+s.enemy,encounterName({lang,encounters},'enemy',s.enemy));
    if(languages.includes(lang)&&Number.isInteger(s.form))add('form:'+s.form,formName(lang,s.form));
    values.push(languages.includes(lang)?clean(scoreText(lang,code,s.value,cohort)):'');
  }
  const display={lang,names,values};
  if(sheets&&languages.includes(lang)){
    const pools=Object.fromEntries(Object.entries(names).filter(([key])=>key.startsWith('banner:'))
      .map(([key,text])=>[key.slice(7),text]));
    const context={lang,region:page.region,labels:names,encounters,pools,
      asOf:page.asOf,rule:page.rule,batchRef:page.batchRef,settling:page.settling};
    // New readers alone request the export labels, on the same signed read.
    // Keep the existing byte ceiling and fall back to native labels if needed.
    const set=page.items.map(r=>({code:r.code,rank:r.rank,n:r.n,tied:r.tied,...ticket(context,r,true)}));
    const candidate={...page,display:{...display,sheets:set}};
    if(Buffer.byteLength(JSON.stringify(candidate))<=60*1024)return candidate;
  }
  // Keep the legacy 64 KiB client ceiling, even for an unusually long page.
  if(Buffer.byteLength(JSON.stringify({...page,display}))<=60*1024)return {...page,display};
  return page;
}
