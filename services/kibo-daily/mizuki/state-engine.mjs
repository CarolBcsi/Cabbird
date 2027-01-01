// Reuse only the storage and form logic of the existing tools, never their
// drawing functions. Fail the build if a source boundary changes.
import {readFileSync, writeFileSync} from 'node:fs';
const script=readFileSync('../web/map.js','utf8').replaceAll('\r\n','\n');
function section(start,stop) {
  const a=script.indexOf(start), b=script.indexOf(stop,a+start.length);
  if (a<0 || b<=a || a!==script.lastIndexOf(start)) throw new Error('Check tool boundary '+start);
  return script.slice(a,b);
}
const archive=section('  function ink(root,base,paint)', '  // The native comparison list');
const tier=section("  const form=document.getElementById('tier-maker')", "  const png=$('board-png');");
const tick=section("  const clock=deck.dataset.walk", "  if ('IntersectionObserver' in window)");
const client=`export function bindRecords(root,signal) {
${archive}
  const deck=root.querySelector('.map-deck');
  if (deck) {
    const first=q=>deck.querySelector(q), all=q=>deck.querySelectorAll(q);
    const marks=deck.dataset.walk?'kibo-walk-'+deck.dataset.walk+'.':'kibo-map-ink.';
    ink(deck,marks,field=>field.dispatchEvent(new Event('daily-map-state',{bubbles:true})));
    ${tick.replace('let end=0,timer=0;', "let end=0,timer=0; signal.addEventListener('abort',()=>clearTimeout(timer),{once:true});")
      .replaceAll('readClock();});','readClock();},{signal});')}
  }
${tier}
}
`;
if (/getContext|createElement\(['"]canvas|fillRect|requestAnimationFrame/.test(client)) throw new Error('Unexpected renderer');
writeFileSync('dist/records.mjs',client);
