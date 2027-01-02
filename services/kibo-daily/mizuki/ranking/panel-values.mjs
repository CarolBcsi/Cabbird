// Private, owner-selected readings. Keep a single list of allowed units for
// both a hero and a companion. Slot counts, inventory IDs and user text are
// deliberately not part of this schema.
import {check,integer} from './receipts.mjs';
import {panelAttributes} from './catalog.mjs';

// Same fixed-point scale as the main panel. Base and bonus are distinct
// observations, never a reconstructed final stat.
export function validateSix(values){
  check(Array.isArray(values)&&values.length===6);
  values.forEach((pair,i)=>{
    const limit=i===3?1000000:100000000000;
    check(Array.isArray(pair)&&pair.length===2&&integer(pair[0],i===0?1:0,limit)&&integer(pair[1],-limit,limit));
  });
}

export function validateReadings(rows){
  check(Array.isArray(rows)&&rows.length<=panelAttributes.length);
  let last=0;
  for(const pair of rows){
    check(Array.isArray(pair)&&pair.length===2);
    const [key,raw]=pair;
    check(integer(key)&&key>last&&panelAttributes.includes(key));
    if([1,3,5,229,230].includes(key))check(integer(raw,0,100000000000));
    else check(integer(raw,key>=51&&key<=70?-10000:0,1000000));
    last=key;
  }
}
