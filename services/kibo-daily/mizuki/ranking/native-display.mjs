// The optional compact client dictionary is limited to the authenticated
// page. It never contains account keys, credentials, teammate data or links.
import {encounterName,formName,languages,scoreText} from './catalog.mjs';

export function nativeDisplay(page,lang,labels,encounters,calendar){
  const names=Object.create(null),values=[];
  const clean=value=>typeof value==='string'&&value.length<=96&&
    !/[\p{Cc}\p{Cf}]|##|https?:|[<>]/iu.test(value)?value:'';
  const add=(key,value)=>{const text=clean(value);if(text)names[key]=text;};
  const item=id=>{if(Number.isSafeInteger(id)&&id>0)add(id,labels[id]);};
  for(const {code,cohort,summary:s} of page.items){
    for(const id of [s.hero,s.skill,s.item,s.species,s.egg,s.pet,s.factor,
      s.weapon?.[0],s.soul?.[0],...s.awards||[],...s.rainbow||[],...s.matched||[],...s.penalty||[],...s.traits||[]])item(id);
    if(code.startsWith('D'))item(s.pool);
    if(code.startsWith('A')&&s.pool){
      const occurrence=cohort.split('/')[2];
      const match=calendar?.events?.find(x=>x.occurrence===occurrence&&x.market===page.region&&
        x.id===s.pool&&x.kind===s.type&&x.version===s.version);
      if(match?.name)add('banner:'+occurrence,match.name+' · '+match.start.slice(0,10));
    }
    if(s.dungeon)add('stage:'+s.dungeon,encounterName({lang,encounters},'stage',s.dungeon));
    if(s.enemy)add('enemy:'+s.enemy,encounterName({lang,encounters},'enemy',s.enemy));
    if(languages.includes(lang)&&Number.isInteger(s.form))add('form:'+s.form,formName(lang,s.form));
    values.push(languages.includes(lang)?clean(scoreText(lang,code,s.value,cohort)):'');
  }
  const display={lang,names,values};
  // Keep the legacy 64 KiB client ceiling, even for an unusually long page.
  if(Buffer.byteLength(JSON.stringify({...page,display}))<=60*1024)return {...page,display};
  return page;
}
