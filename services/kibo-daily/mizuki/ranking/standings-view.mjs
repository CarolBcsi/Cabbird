// A1 Celestia Hall of Fame · A2 WuWa Flex Matrix · A4 draw tabs.
// Public rows represent distinct results. Pictures identify the game content,
// never players. Reuse the shadcn Table, Lucian #039/#228 and Lucide icons.
import {glyphs} from '../.cache/table-ssr.mjs';
import {matrix} from '../matrix.mjs';
import {label,t,regionText,scoreText,scopeText,pct,adjusted,formName} from './catalog.mjs';

export const artwork={A:104001,B:500020,C:500573,D:10014,E:101010};
const image=($,id)=>$('<img width="64" height="64" alt="" class="no-lightbox" loading="lazy">')
  .attr('src','/game/portraits/'+id+'.webp');
function articleIDs(context,code,scope,row){
  const fragments=scope.split('/'),key=code[0],gift=row.evidence;
  const id=key==='E'?fragments[0]:key==='A'?context.targets?.[fragments[2]]:
    key==='D'?fragments[1]:fragments.find(x=>/^5\d{5}$/.test(x));
  const refs=gift?.awards||[gift?.item||id];
  const real=refs.filter(v=>context.portraits.has(String(v)));
  return real.slice(0,10);
}

export function drawSwitches($,scope,route) {
  const {region,lang,code,cohort}=scope,tr=v=>t(lang,v);
  const pool=scope.pool||cohort.split('/')[2];
  const kind=scope.kind||'';
  const wrap=$('<div class="not-prose podium-switch" data-draw-switch></div>');
  function tabs(name,values,current,path) {
    const nav=$('<nav class="du-tabs"></nav>').attr('aria-label',tr(name));
    for(const [k,title] of values) {
      const link=$('<a class="no-styling du-btn du-btn-ghost"></a>').text(tr(title)).attr('href',path(k));
      if(k===current)link.attr('aria-current','page');
      nav.append(link);
    }
    wrap.append(nav);
  }
  const link=(id,type,pool='')=>route({region,lang,group:'A',code:id,kind:type,pool},{},'boards');
  tabs('抽卡排行|抽卡排行|ガチャランキング',[
    ['A01','欧皇榜|歐皇榜|最速'],['A11','非酋榜|非酋榜|最長'],['A09','极致榜|極致榜|10連記録']
  ],code,id=>link(id,kind,pool));
  if(!['A01','A11','A09'].includes(code))return wrap;
  tabs('卡池类型|卡池類型|ガチャ種類',[
    ['','综合|綜合|すべて'],['1','限定角色|限定角色|限定キャラ'],['2','限定灵子|限定靈子|限定霊子']
  ],kind==='1'||kind==='2'?kind:'',k=>link(code,k));
  return wrap;
}
export function performance($,context,key,cohort,row) {
  const {lang,labels}=context,tr=v=>t(lang,v);
  if(row.limited)return $('<span></span>').text(tr('仅计人数|僅計人數|人数のみ'));
  const value=row.value??row.best,e=row.evidence;
  const score=scoreText(lang,key,value,cohort);
  const rate=adjusted.has(key)&&e?.trials>0;
  const out=$('<div class="podium-score tabular-nums"></div>').append($('<strong></strong>').text(rate?pct(lang,e.hits/e.trials):score));
  const detail=text=>out.append($('<small></small>').text(text));
  if(rate){
    detail((row.tied>1?tr('合计 |合計 |合計 '):'')+e.hits+' / '+e.trials);
    detail(tr('下限 |下限 |下限 ')+score);
  }
  if(e?.item&&key!=='A02')detail(labels[e.item]||tr('获得 |獲得 |獲得 ')+e.item);
  if(key==='A09'&&e?.awards?.length)detail(e.awards.map(id=>labels[id]||String(id)).join('、'));
  return out;
}
export function standingsView($,scope,context,info,selected,title){
  const {cohort,code,lang,region,offset}=scope,tr=v=>t(lang,v);
  const rows=info.items,one=cohort&&rows[0].n===1;
  const area=$('<section class="not-prose ux hall" data-standings></section>').attr('data-family',code?.[0]||scope.group||'A');
  const person=n=>n+tr(' 人| 人| 人');
  const cell=(row)=>performance($,context,row.code||code,row.cohort||cohort,row);
  const tie=row=>row.tied>1?person(row.tied)+tr('并列|並列|同順位'):'';
  const rank=row=>one?tr('仅记录|僅紀錄|記録のみ'):'#'+row.rank;
  const content=row=>articleIDs(context,row.code||code,row.cohort||cohort,row);
  const top=cohort&&!one&&!offset?rows.filter(row=>row.rank<=3):[];
  const lead=$('<div class="hall-context"></div>').append($(glyphs.Trophy),
    $('<span></span>').text(regionText(lang,region)+' · '+(cohort?title:tr('分组记录|分組紀錄|条件別記録'))));
  if(cohort)lead.append($('<small></small>').text(person(rows[0].n)+tr('参与|參與|参加')));
  area.append(lead);
  if(top.length){
    const podium=$('<ol class="hall-podium" data-podium></ol>').attr('aria-label',tr('前三名|前三名|上位3位'));
    for(const row of top) {
      const entry=$('<li class="u228-c"></li>').attr({'data-place':row.rank,value:row.rank});
      const card=$('<div class="u228-in"></div>');
      const [reward]=content(row);
      const art=$('<div class="du-avatar podium-avatar"></div>');
      if(reward)art.append(image($,reward));
      else {
        // Visual medals use one game portrait per place. They do not encode
        // a player's profile, character, actual pet or an unverified reward.
        const family='AE'.includes(code[0])?[500020,500573,500360]:[104001,108001,101010];
        const portrait=family[row.rank-1];
        if(context.portraits.has(String(portrait)))art.append(image($,portrait).attr('title',
          tr('名次装饰 · 非玩家头像|名次裝飾 · 非玩家頭像|順位の装飾・プレイヤーの画像ではありません')));
        art.append($(glyphs[['','Trophy','Gem','Award'][row.rank]]).addClass('hall-emblem').attr('aria-hidden','true'));
      }
      if(row.rank===1)art.append($(glyphs.Crown).addClass('hall-crown').attr('aria-hidden','true'));
      card.append(art,$('<b></b>').text(rank(row)),cell(row));
      const facts=row.totals;
      if(facts?.pulls)card.append($('<small></small>').text(
        (row.tied>1?tr('合计 |合計 |合計 '):'')+facts.pulls+tr(' 抽 · | 抽 · | 回 · ')+facts.gold+tr(' 金| 金| 最高レア')));
      else if(facts?.forms?.some(Boolean)){
        const peak=facts.forms.indexOf(Math.max(...facts.forms));
        card.append($('<small></small>').text((row.tied>1?tr('合计 |合計 |合計 '):'')+formName(lang,peak+1)+' × '+facts.forms[peak]));
      }
      if(tie(row))card.append($('<small></small>').text(tie(row)));
      podium.append(entry.append(card));
    }
    area.append(podium);
  }
  // Never connect unrelated cohorts, or present a partial page as a population.
  if(cohort&&rows.length>=3&&!info.more&&!offset&&rows.at(-1).rank+rows.at(-1).tied-1===rows[0].n){
    const points=rows.map(r=>[r.rank,r.tied,r.value]);
    area.append($('<div data-curve></div>').attr('data-curve',JSON.stringify({code,cohort,n:rows[0].n,points})));
  }
  const explain=tr(rows.some(x=>x.totals?.forms)?'特殊形态构成|特殊形態構成|特殊個体の内訳':
    rows.some(x=>x.totals?.pulls)?'卡池记录|卡池紀錄|ガチャ記録':'同组位置|同組位置|順位の内訳');
  const cols=(cohort?['名次|名次|順位',explain,'同分人数|同分人數|同点人数','成绩|成績|記録']:
    ['项目|項目|項目','比较条件|比較條件|比較条件','人数|人數|人数','组内最佳|組內最佳|最高記録']).map(tr);
  const jump=(name,url)=>$('<a class="no-styling"></a>').text(name).attr('href',url);
  const values=rows.map(row=>{
    const k=row.code||code;
    const stack=$('<div class="du-avatar-group hall-items"></div>');
    const ids=content(row);
    if(!ids.length&&!cohort)ids.push(artwork[k[0]]);
    for(const id of ids)stack.append($('<div class="du-avatar"></div>').append(image($,id)));
    if(cohort){
      const place=$('<strong></strong>').text(rank(row));
      const details=$('<div class="hall-target"></div>');
      if(ids.length)details.append(stack);
      const facts=row.totals;
      const words=$('<div class="hall-readout"></div>');
      const summary=$('<div class="flex flex-wrap items-center gap-1"></div>');
      const token=text=>summary.append($('<span class="du-badge du-badge-sm du-badge-soft"></span>').text(text));
      if(facts?.pulls){
        token(facts.pulls+tr(' 抽| 抽| 回'));
        token(facts.gold+tr(' 金| 金| 最高レア'));
        if(facts.up!==undefined)token('UP × '+facts.up);
      }
      if(facts?.forms)facts.forms.forEach((count,i)=>{
        if(count>0)token(formName(lang,i+1)+' × '+count);
      });
      if(summary.children().length){
        if(row.tied>1)words.append($('<small></small>').text(tr('同分合计|同分合計|同点の合計')));
        words.append(summary);
      }else if(one)words.text(tr('只有一人|只有一人|1人のみ'));
      else {
        const behind=row.n-row.rank-row.tied+1;
        words.text(row.tied===row.n?tr('全员同分|全員同分|全員同点'):
          tr('超过 |超過 |上回った人数 ')+behind+tr(' 人| 人| 人'));
      }
      details.append(words);
      return [place,details,person(row.tied),cell(row)];
    }
    const link=jump(label(lang,k),selected(k)).prepend(stack);
    return [link,jump(scopeText(context,k,row.cohort),selected(k,row.cohort)),person(row.n),cell(row)];
  });
  const table=matrix($,title,cols,values).addClass('hall-table');
  table.find('tbody tr').each((i,node)=>{
    const row=rows[i];
    if(cohort&&!one)$(node).attr('data-place',row.rank);
    $(node).children().each((j,cell)=>$(cell).attr('data-label',cols[j]));
  });
  area.append(table);
  return area;
}
