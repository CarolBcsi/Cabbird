import {load} from 'cheerio';
import {curveVersion,limitedRates,longRun} from './chances.mjs';

export const models={
  calculator:'https://azupuro.com/gacha/',
  review:'https://redfreshet.com/azur-promilia-gacha-pity-beginner/',
  rules:'https://yuanaruru.com/azur-promilia-wiki/systems/gacha/'
};

export function matches(source,html) {
  const $=load(html);
  $('script,style,svg,template').remove();
  const body=$('body').text().normalize('NFKC').replace(/\s+/gu,'');
  if(source==='calculator')return /71回目から1回ごとに2%.*81回目からは8%.*90回目/.test(body)&&
    /61回目から2%.*71回目から8%.*80回目/.test(body)&&body.includes('1.716%')&&body.includes('2.141%');
  if(source==='review')return /71[〜~]80回目:毎回\+2ポイント61[〜~]70回目:毎回\+2ポイント/.test(body)&&
    /81[〜~]89回目:毎回\+8ポイント71[〜~]79回目:毎回\+8ポイント/.test(body)&&
    body.includes('71回2.8%61回3.2%')&&body.includes('80回20.8%70回21.2%')&&body.includes('89回92.8%79回93.2%');
  if(source==='rules')return body.includes('弦定觀測0.8%1.716%')&&body.includes('羈點觀測1.2%2.141%')&&
    body.includes('限定卡池弦定觀測與羈點觀測不會歪');
  return false;
}

export async function modelReview(previous,events,fetch,checkedAt){
  const old=previous?.version===curveVersion?previous:null;
  const now=Date.parse(checkedAt);
  const sources={...old?.sources};
  for(const [id,url] of Object.entries(models)){
    const age=now-Date.parse(sources[id]?.checkedAt);
    if(age>=0&&age<12*3600000)continue;
    try {
      sources[id]={checkedAt,agreed:matches(id,await fetch(url))};
    } catch {
      // Keep known history, but don't extend approval using stale readings.
    }
  }
  const supported=Object.keys(models).every(k=>sources[k]?.agreed&&
    now>=Date.parse(sources[k].checkedAt)&&now-Date.parse(sources[k].checkedAt)<48*3600000)&&
    Math.abs(longRun(limitedRates(1))-.01716)<.00001&&Math.abs(longRun(limitedRates(2))-.02141)<.00001;
  const approved=new Set(old?.approved||[]);
  if(supported)for(const e of events){
    if(!e.conflict&&['jp','cn'].includes(e.region)&&[1,2].includes(e.kind)&&e.id&&e.start>='2026-11-26'&&
      Date.parse(e.start)<=now)approved.add(e.version);
  }
  // Closed, version-locked periods remain reproducible when a later guide
  // changes. Pause ongoing periods when a source reports a disagreement.
  if(Object.values(sources).some(s=>!s.agreed))
    for(const e of events)if(Date.parse(e.through)+60000>now)approved.delete(e.version);
  return {version:curveVersion,sources,supported,approved:[...approved].sort()};
}
