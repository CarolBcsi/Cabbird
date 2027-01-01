import {candidateSets} from './ordinal.mjs';
import {check} from './receipts.mjs';
import {rewardFacts,drawBoards} from './draws.mjs';
import {attachOpenings,memoryScores} from './memory.mjs';
import {bestEach} from './measure.mjs';
import {petScores,collectPets} from './pets.mjs';

export function project(day,data,doc) {
  if(data.draws?.length) {
    check(!data.rows.length&&!doc.individuals&&!doc.runs);
    const result=rewardFacts(day,data.draws,doc.draws);
    if(result.channel===2)attachOpenings(result.facts,day,doc.memory);
    else check(!doc.memory);
    return result;
  }
  check(!doc.draws&&!doc.memory&&data.rows.length>0);
  return {channel:0,facts:collectPets(data,doc.individuals,doc.runs)};
}

export function derive(claims,region,calendar,lastClosed,rules={}) {
  const rewards=claims.flatMap(c=>c.facts.rewards||[]);
  const {scored,overview}=drawBoards(rewards,region,calendar,lastClosed,rules);
  const memory=[],pets=[],groups=candidateSets();
  memoryScores(rewards.filter(e=>e.type===32765),scored,memory,lastClosed,rules);
  for(const entry of claims)if(entry.channel===0)petScores(entry.day,entry.facts,scored,pets,rules,groups);
  return {scored:[...bestEach(scored),...groups.local()],gradeSets:groups.list(),observations:{draws:overview,memory,pets}};
}
