import {check} from './receipts.mjs';
import {t,worlds} from './catalog.mjs';
import {revision} from './measure.mjs';

// Only dimensions already present in the public cohort name. Never filter
// by a snapshot id, player, exact loadout, submission time or raw payload.
const parts={
 kind:{value:/^[12]$/,expr:"case when code<>'A14' then split_part(cohort,'/',1) end"},
 day:{title:'日期|日期|日付',value:/^\d{4}-\d\d-\d\d$/,expr:"case when split_part(cohort,'/',1) ~ '^[0-9]{4}-' then split_part(cohort,'/',1) end"},
 world:{title:'地图|地圖|マップ',value:/^[1-9]\d{0,8}$/,expr:"case when code in ('B02','B19','B20') then split_part(cohort,'/',2) end"},
 species:{title:'奇波|奇波|キボ',value:/^[1-9]\d{4,8}$/,expr:
    "case when code between 'B10' and 'B15' or code between 'C05' and 'C09' then split_part(cohort,'/',1) "+
    "when code in ('C02','C03') then split_part(cohort,'/',4) "+
    "when code between 'B03' and 'B07' or code in ('B09','B16') then split_part(cohort,'/',2) end"},
 egg:{title:'原蛋|原蛋|卵',value:/^[1-9]\d{4,8}$/,expr:"case when code between 'C01' and 'C10' then split_part(cohort,'/',2) end"},
 box:{title:'箱型|箱型|箱の種類',value:/^181000[123]$/,expr:"split_part(cohort,'/',2)"},
 hero:{title:'角色|角色|キャラ',value:/^[1-9]\d{5}$/,expr:"split_part(cohort,'/',1)"},
 pool:{title:'池期|池期|開催期間',value:/^[a-z0-9.-]{1,55}$/,expr:"case when code<>'A14' then split_part(cohort,'/',3) end"}
};
const fields={A:['pool','kind'],B:['day','world','species'],C:['day','egg','species'],D:['day','box'],E:['hero']};
export const filterKeys=Object.keys(parts);
export function fieldsOf(group,code){
 return (fields[group]||[]).filter(k=>{
   if(k==='kind')return ['A01','A11','A09'].includes(code);
   if(!code)return true;
   if(k==='day')return !/^B1[0-5]$|^C0[5-9]$/.test(code);
   if(k==='world')return ['B02','B19','B20'].includes(code);
   if(k==='species')return /^(B0[3-79]|B1[0-6]|C0[235-9])$/.test(code);
   if(k==='egg')return code<'C11';
   return code!=='A14';
 });
}
export function carry(scope,group,code=''){
 return Object.fromEntries(fieldsOf(group,code).filter(k=>scope[k]).map(k=>[k,scope[k]]));
}
export function filtersOf(query,group,code){
 const out={};
 for(const k of filterKeys)if(query[k]){
   check(fieldsOf(group,code).includes(k)&&parts[k].value.test(query[k]),400);
   out[k]=query[k];
 }
 return out;
}
export function narrowing(params,group,code,args){
 let sql='';
 for(const [k,v] of Object.entries(filtersOf(params,group,code))){
   args.push(v);sql+=' AND ('+parts[k].expr+')=$'+args.length;
 }
 return sql;
}
export async function optionsFor(db,scope){
 const {group,code,region}=scope;
 const keys=fieldsOf(group,code).filter(k=>k!=='kind');
 if(!keys.length)return {};
 // One lookup for all selectors, using public cohort keys without scores.
 const fields=keys.map(key=>'array_agg(distinct ('+parts[key].expr+')) AS '+key).join(',');
 const {rows:[row]}=await db.query('SELECT '+fields+' FROM (SELECT DISTINCT code,cohort FROM kibo_rank.visible '+
   "WHERE region=$1 AND rule=$2 AND left(code,1)=$3 AND ($4='' OR code=$4) "+
   "AND ($5='' OR split_part(cohort,'/',1)=$5)) d",[region,revision,group,code,scope.kind||'']);
 return Object.fromEntries(keys.map(key=>[key,(row[key]||[]).filter(v=>v&&parts[key].value.test(v))]));
}
export function controls($,scope,context,options,route){
 const {lang,region,group,code}=scope,tr=v=>t(lang,v);
 const form=$('<form action="/rank#boards" method="get" class="not-prose flex flex-wrap gap-2 items-end my-3" data-cohort-filter></form>');
 for(const [name,value] of Object.entries({region,lang,group,code,kind:scope.kind}))if(value)
   form.append($('<input type="hidden">').attr({name,value}));
 let count=0;
 for(const [key,values] of Object.entries(options)){
   const selected=scope[key]||'';
   if(!values.length&&!selected)continue;
   const title=tr(parts[key].title);
   const name=v=>key==='world'?tr(worlds[v]||title+' '+v):key==='pool'?context.pools[v]||v:
     key==='day'?v:context.labels[v]||title+' '+v;
   const choices=[...new Set([...values,...(selected?[selected]:[])])];
   choices.sort((a,b)=>key==='day'?b.localeCompare(a):name(a).localeCompare(name(b),lang));
   const field=$('<label class="du-fieldset min-w-0 grow basis-40"></label>');
   const select=$('<select class="du-select w-full max-w-full pe-8 truncate"></select>').attr('name',key);
   select.append($('<option value=""></option>').text(tr('全部|全部|すべて')));
   for(const v of choices){
     const option=$('<option></option>').attr('value',v).text(name(v));
     if(v===selected)option.attr('selected','');
     select.append(option);
   }
   form.append(field.append($('<span class="du-fieldset-legend"></span>').text(title),select));
   ++count;
 }
 if(!count)return null;
 form.append($('<button type="submit" class="du-btn du-btn-soft"></button>').text(tr('筛选|篩選|絞り込む')),
   $('<a class="du-btn du-btn-ghost no-styling"></a>').attr('href',route({region,lang,group,code},{},'boards')).text(tr('重置|重設|リセット')));
 return form;
}
