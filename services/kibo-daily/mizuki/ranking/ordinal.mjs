import {outcome} from './measure.mjs';

// Each six-tuple is one observed acquisition. Grades only have an order.
// Weights are uniform over measured dimensions, never over distances
// between letters. All members compete against the same frozen histogram.
export const tierCodes=['B10','C05','B12'];
export function histogram(){
  return Array.from({length:6},()=>Array(10).fill(0));
}
export function addGrades(hist,values){
  for(let i=0;i<6;i++)hist[i][values[i]]++;
}
export function standing(bin,grade){
  let below=0,n=0,median=null;
  for(let g=1;g<=9;g++){
    if(g<grade)below+=bin[g];
    n+=bin[g];
  }
  if(!n)return null;
  let sum=0;
  // Discrete median (lower middle with an even number of observations).
  for(let g=1;g<=9;g++){
    sum+=bin[g];
    if(sum*2>=n){median=g;break;}
  }
  return {below,tied:bin[grade],n,median};
}
export const percentile=({below,tied,n})=>(below+tied/2)/n;
export function measureGrades(hist,axes,preferred){
  const positions=axes.map((grade,i)=>standing(hist[i],grade));
  const values=(preferred?.length?preferred.map(i=>positions[i]):positions).map(percentile);
  return {positions,value:100*values.reduce((n,q)=>n+q,0)/values.length};
}
export function summarizeGrades(code,cohort,candidates,hist){
  let best;
  for(const sample of candidates){
    const {axes,preferred}=sample;
    const {positions,value}=measureGrades(hist,axes,preferred);
    const row=outcome(code,cohort.split('/'),value,{...sample,
      method:'grade-midranks',individuals:positions[0].n,
      axesReference:positions.map(({below,tied,median})=>[below,tied,median])});
    if(!best||+row.score>+best.score)best=row;
  }
  return best;
}

// Keep the complete set of readings until the final group is known. A
// different participant's correction can change which individual is best.
export function candidateSets(){
  const groups=new Map();
  return {
    add(code,scope,detail){
      const cohort=scope.join('/'),key=code+'/'+cohort;
      if(!groups.has(key))groups.set(key,{code,cohort,candidates:[]});
      groups.get(key).candidates.push(detail);
    },
    list(){return [...groups.values()];},
    // Offline breakdown only. Published scores use the whole cohort.
    local(){
      return [...groups.values()].map(({code,cohort,candidates})=>{
        const hist=histogram();
        for(const v of candidates)addGrades(hist,v.axes);
        return summarizeGrades(code,cohort,candidates,hist);
      });
    }
  };
}
