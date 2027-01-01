import {check,validRegion,integer} from './receipts.mjs';
import {nextDay} from './measure.mjs';

// Exactly the native store configuration. A publication in JST is not
// evidence that the game clock of every JP character runs on JST.
export function serverOffset(region,env=process.env) {
  check(validRegion(region));
  const raw=env[region.toUpperCase()+'_UTC_MINUTES']||'480',value=Number(raw);
  if(!/^-?\d+$/.test(raw)||!integer(value,-720,840))throw new RangeError('Invalid game clock');
  return value;
}
export function currentDay(region,game,now=Date.now(),env=process.env) {
  return new Date(now+(serverOffset(region,env)-(game?240:0))*60000).toISOString().slice(0,10);
}
export const lastCivil=(region,now=Date.now(),env=process.env)=>currentDay(region,false,now-86400000,env);
export function targetWindow(region,kind,now=Date.now(),env=process.env) {
  const active=currentDay(region,kind!=='D',now,env);
  return {active,next:nextDay(active),hour:kind==='D'?0:4};
}
