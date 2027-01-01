import {publicCards,publish,portfolio,benchmarks} from './gallery-view.mjs';
import {petReview} from './pet-view.mjs';
import {compareBox,receiveTemplate} from './challenge.mjs';
import {buildView,portrait} from './build-view.mjs';
import {dateRange,transition} from './window.mjs';
import {editionText,position,publicScope,adjusted,label,statLabel,changeText,t,regionText,scopeText,scoreText,pct,media,groups,axes,grades,formName,affixName,jobName} from './catalog.mjs';

import {explanation} from './criteria.mjs';
import {picker,favorite,highlights} from './shortlist.mjs';
import {node,action,goals,history,section} from './private-tools.mjs';

function facts(data,row,structured=false) {
  const {lang,labels}=data,{summary:s,code}=row,tr=v=>t(lang,v),parts=[];
  const note=(name,value)=>{
    if(value===undefined||value===null)return;
    const title=tr(name);
    parts.push(structured?{key:name.split('|')[0],title,value}:title+' '+value);
  };
  const name=id=>labels?.[id]||String(id);
  const list=(key,ids)=>{if(ids?.length)note(key,ids.map(name).join('、'));};
  if(s.n&&code[0]==='A'){
    note('总抽数|總抽數|合計回数',s.n);
    note('最高稀有度|最高稀有度|最高レア',s.gold);
    if(s.known||code==='A13')note('目标 UP|目標 UP|ピックアップ',s.up);
    if(s.item)note('获得|獲得|獲得',name(s.item));
    if(s.tens)note('十连次数|十連次數|10連回数',s.tens);
    list('最佳十连所得|最佳十連所得|ベスト10連',s.awards);
    note('继承抽数|繼承抽數|引継ぎ',s.carry);
    note('本池首次出金|本池首次出金|初回までの回数',s.first);
    note('完整间隔|完整間隔|全区間',s.gap);
    note('完整周期|完整週期|完了した周期',s.cycles);
    note('未完成周期已抽|未完成週期已抽|進行中の回数',s.remaining);
    note('卡池数|卡池數|ガチャ数',s.pools);
    if(s.model)note('社区模型|社群模型|推定モデル',s.model);
    if(code==='A14')for(const r of s.components||[])note('池|池|ガチャ',name(r.pool)+' · '+r.n+
      tr(' 抽 · 分位 | 抽 · 分位 | 回 · 分位 ')+pct(lang,r.percentile)+tr(' · 权重 | · 權重 | · 重み ')+pct(lang,r.weight));
  }
  if(s.method==='wilson'&&[s.hits,s.trials,s.rate,s.low,s.high].every(Number.isFinite)){
    note('实际命中|實際命中|実測',s.hits+' / '+s.trials+'  '+pct(lang,s.rate));
    note('95% 区间|95% 區間|95% 区間',pct(lang,s.low)+' – '+pct(lang,s.high));
  }
  if(s.n&&code[0]==='B'){
    note(code==='B09'?'同种样本|同種樣本|同種サンプル':'本组捕捉|本組捕捉|捕獲数',s.n);
    if(s.share!==undefined)note('其中占比|其中占比|割合',pct(lang,s.share));
    if(s.ballots)note('人气投票总数|人氣投票總數|投票総数',s.ballots);
  }
  if(s.spread){
    note('当天单只分位 · 最低 / 中位 / 最高|當天單隻百分位 · 最低 / 中位 / 最高|当日の個体百分位・最低 / 中央 / 最高',
      [s.spread.base,s.spread.middle,s.spread.peak].map(v=>pct(lang,v)).join(' / '));
  }
  if(s.species)note(code==='B17'&&s.spread?'当天分位最高的一只|當天百分位最高的一隻|当日の最高百分位の個体':'奇波|奇波|キボ',name(s.species)+(s.form!==undefined?' · '+formName(lang,s.form):''));
  if(code==='B09')note('该形态数量|該形態數量|この形態の数',s.amount);
  if(s.axes) {
    note('获取时六维|獲得時六維|獲得時の6能力',s.axes.map((g,i)=>tr(axes[i])+' '+grades[g]).join(' · '));
    if(s.individuals>1&&s.axesReference?.length===6){
      for(const [i,[below,same,median]] of s.axesReference.entries()){
        const n=s.individuals;
        if(!grades[median]||!grades[s.axes[i]]||!(same>0&&below>=0&&same+below<=n))continue;
        note(axes[i],grades[s.axes[i]]+tr(' · 中位 | · 中位 | ・中央値 ')+grades[median]+
          tr(' · 同档 | · 同級 | ・同ランク ')+same+' / '+n+
          tr(' · 分位 | · 百分位 | ・百分位 ')+pct(lang,(below+same/2)/n));
      }
    }
    if(s.full!==undefined)note('满资质|滿資質|最大資質',s.full+' / 6');
    if(s.preferred?.length)note('核心属性|核心屬性|主要能力',s.preferred.map(i=>tr(axes[i])).join('、'));
    if(s.rainbow?.length||s.factor>0)note('彩色词条|彩色詞條|虹特性',(s.rainbow?.length?s.rainbow:[s.factor]).map(name).join('、'));
    list('推荐词条|推薦詞條|おすすめ特性',s.matched);
    list('同系列未重复加分|同系列不重複加分|同系列のため加点なし',s.overlap);
    list('负向词条|負向詞條|マイナス特性',s.penalty);
    list('其他词条|其他詞條|ほかの特性',s.other);
    if(s.components?.length===3)note('六维、适配、稀有|六維、適配、稀有|資質・相性・希少性',s.components.map(v=>pct(lang,v)).join(' / '));
    note('同组个体|同組個體|同条件の個体',s.individuals);
  }
  if(s.job&&s.grade!==undefined)note('家园岗位资质|家園崗位資質|ホームの適性',jobName(lang,s.job)+' · '+s.grade);
  list('匹配工种的天赋|符合工種的天賦|作業に合う才能',s.traits);
  if(s.renewed!==undefined){
    note('有效分钟|有效分鐘|観測時間（分）',s.minutes);note('击败|擊敗|討伐',s.deaths);note('再刷|再刷|再出現',s.renewed);
  }
  if(code[0]==='C'){
    note(code==='C01'?'同组孵化|同組孵化|同条件の孵化':'孵化数|孵化數|孵化数',s.n);
    note('原蛋组合|原蛋組合|卵の組み合わせ',s.kinds);
    if(s.share!==undefined)note(s.method==='published-weights'?'公开权重占比|公開權重占比|公開比率':'样本占比|樣本占比|実測割合',pct(lang,s.share));
    if(code==='C12'&&Number.isFinite(s.raw)){
      note('本人构成得分|本人構成得分|自分の構成での評価',scoreText(lang,code,s.raw,row.cohort));
      note('共同权重得分|共同權重得分|共通の重みでの評価',scoreText(lang,code,s.value,row.cohort));
      note('同组参与者|同組參與者|同条件の参加者',s.samples);
    }
    for(const g of s.groups||[]){
      const [egg,mask]=g.key.split('/');
      note('原蛋|原蛋|卵',name(egg)+' · '+affixName(lang,mask)+' × '+g.n+' · '+pct(lang,g.percentile)
        +(g.referenceN?tr(' · 同组 | · 同組 | · 同条件 ')+g.referenceN+tr(' 枚，权重 | 枚，權重 | 個、重み ')+pct(lang,g.weight):''));
    }
  }
  if(code[0]==='D') {
    note('产物件数|產物件數|報酬数',s.products??s.n);
    // "high" on a Wilson result is the confidence bound. Legacy D01
    // receipts stored the actual rare count in "hits" only.
    const rare=s.rareCount??(code==='D01'?s.hits:s.method==='wilson'?null:s.high);
    if(Number.isSafeInteger(rare))note('高稀有件数|高稀有件數|高レア数',rare);
    if(s.boxes>0&&s.hitBoxes!==undefined)note('命中箱数 / 已开箱数|命中箱數 / 已開箱數|当たり箱 / 開封数',s.hitBoxes+' / '+s.boxes);
    if(s.productRate!==undefined)note('高稀有件数占比|高稀有件數占比|高レアの個数割合',pct(lang,s.productRate));
    note('获得种类|獲得種類|種類',s.count);
    note('当前连续未出高稀有|目前連續未出高稀有|高レア未獲得の継続数',s.tail);
    note('可比成绩|可比成績|比較できる記録',s.samples);
    for(const [id,hero] of s.examples||[])note('推荐搭配|推薦搭配|おすすめ',name(id)+' → '+name(hero));
  }
  if(s.hero){
    if(s.skill)note('技能等级 / 图鉴收录等级|技能等級 / 圖鑑收錄等級|スキルLv / 図鑑の記載Lv',name(s.skill)+' '+s.lv+' / '+s.cap);
    if(s.weapon)note('武器',name(s.weapon[0])+' Lv.'+s.weapon[1]);
    if(s.soul)note('灵子|靈子|霊子',name(s.soul[0])+' Lv.'+s.soul[1]);
    if(s.pet)note('奇波|奇波|キボ',name(s.pet));
    if(s.gear)list('装备|裝備|装備',s.gear.map(r=>r[0]));
  }
  return parts;
}

// Render the very same fields as the explanation below the card. Public
// works receive only their approved projection. Layout must not fetch data.
function cardFacts(data,item,body,place) {
  const tr=s=>t(data.lang,s),s=item.summary;
  const available=facts(data,item,true).filter(row=>row.key!=='最佳十连所得'||!s.awards?.length);
  const section=(title,keys,before)=>{
    const rows=keys?keys.flatMap(key=>available.filter(row=>row.key===key)):available.slice();
    if(!rows.length)return;
    const pool=node('section','');
    const list=node('ul','du-list min-w-0 max-w-full');
    if(title)pool.append(node('h4','pool-heading miao-subtitle',tr(title)));
    pool.append(list);
    for(const row of rows){
      available.splice(available.indexOf(row),1);
      const li=node('li','du-list-row min-w-0 max-w-full text-sm');
      li.append(node('span','du-list-col-grow whitespace-normal min-w-0',row.title),
        node('strong','du-list-col-wrap whitespace-normal min-w-0 tabular-nums',String(row.value)));
      list.append(li);
    }
    if(before)place.before(pool);else body.append(pool);
  };
  if(item.code[0]==='A'){
    section('本池记录|本池紀錄|ガチャの記録',['获得','总抽数','本池首次出金','最佳十连所得','最高稀有度','目标 UP'],true);
    section('继承与周期|繼承與週期|引継ぎと区間',['继承抽数','完整间隔','完整周期','未完成周期已抽'],true);
  }else if(s.species&&(s.axes||s.job)){
    section(null,['奇波'],true);
    section('词条与适配|詞條與適配|特性と相性',['推荐词条','负向词条','同系列未重复加分','彩色词条','其他词条']);
    section('获取时的记录|取得時的紀錄|入手時の記録',['获取时六维','核心属性','满资质','家园岗位资质','匹配工种的天赋']);
  }else if(s.hero){
    section('参评配置|參評配置|比較時の構成',['武器','装备','灵子','技能等级 / 图鉴收录等级','奇波']);
  }else if(item.code[0]==='D'){
    section('开箱结果|開箱結果|開封結果',['命中箱数 / 已开箱数','产物件数','高稀有件数','高稀有件数占比'],true);
  }
  section(null);
}

// Share the visible placement wording with the offline text export. The
// latter never reads the DOM, a profile, cohort text or the receipt history.
function placement(lang,{code,rank,n,tied}){
  const tr=s=>t(lang,s);
  if(n===1)return [tr('个人记录|個人紀錄|個人記録'),tr('同组仅自己|同組僅自己|同条件は自分のみ'),
    tr('只有一份成绩，暂时无法比较。|只有一份成績，暫時無法比較。|記録が1件のため比較できません。')];
  if(code==='E03'&&tied===n)return [tr('达成记录|達成記錄|達成記録'),
    tr('暂无属性差异|暫無屬性差異|能力差なし'),n+tr(' 人| 人| 人')];
  return [(tied>1?tr('并列名次|並列名次|同順位'):tr('名次|名次|順位'))+tr(' / 参与人数| / 參與人數| / 参加人数'),
    rank+' / '+n,tied>1?tied+tr(' 人同分| 人同分| 人が同点'):''];
}

const siteName=lang=>t(lang,'蓝源日报|藍源日報|藍源日報');

function saveText({lang,region,settling},item,include){
  const {code,summary,cohort}=item,tr=s=>t(lang,s);
  if(![item.n,item.tied,item.rank].every(n=>Number.isSafeInteger(n)&&n>0))throw Error('Invalid placement');
  const [title,value,note]=placement(lang,item);
  const lines=[siteName(lang)+' · '+regionText(lang,region)+' · '+tr(groups[code[0]]),
    label(lang,code),title+'  '+value,note];
  if(include){
    const wilson=summary.method==='wilson',score=wilson?summary.rate:summary.value;
    if(Number.isFinite(score))lines.push(tr('我的成绩 |我的成績 |自分の記録 ')+scoreText(lang,code,score,cohort));
    if(wilson&&Number.isSafeInteger(summary.hits)&&Number.isSafeInteger(summary.trials)){
      lines.push(tr('实际命中 |實際命中 |実測 ')+summary.hits+' / '+summary.trials);
      if(Number.isFinite(summary.low))lines.push(tr('排名取区间下限 |排名取區間下限 |区間の下限 ')+pct(lang,summary.low));
    }
  }
  if(settling)lines.push(tr('其余分组计算中|其餘分組計算中|ほかの条件は集計中'));
  lines.push(tr('仅含同服自愿参与的样本。|僅含同服自願參與的樣本。|同じサーバーで参加を希望した人の記録のみです。'));
  downloadFile('AzurPromilia.txt',new Blob(['\uFEFF',lines.filter(Boolean).join('\r\n')],{type:'text/plain;charset=utf-8'}));
}

function card(data,item,include) {
  const {lang,region}=data,{code,cohort,n,tied,summary}=item,tr=s=>t(lang,s);
  // The public and private versions share miao's wish-report.html slots.
  // Build only the selected projection. A hidden value never enters an image
  // source, the accessible text or the disconnected HTML download.
  const wrap=node('article','miao-report not-prose min-w-0 wrap-anywhere');
  if(data.published)wrap.dataset.publishedCard='';
  else wrap.dataset.privateCard='';
  const header=node('header',''),top=node('div','heading');
  const lead=node('div','min-w-0');
  const title=node('h3','miao-title',label(lang,code));
  lead.append(title,node('div','account',regionText(lang,region)+' · '+tr(groups[code[0]])));
  if(!data.batchRef&&(include||data.published))lead.append(node('div','notes',tr('更新 |更新 |更新 ')+data.asOf.slice(0,10)));
  const cover=node('div','sc-weapon');
  const model=include&&(summary.hero||summary.species||summary.item||summary.awards?.[0]);
  const art=node('img','no-lightbox sc-weapon-icon');
  art.alt='';art.loading='eager';art.decoding='async';
  if(model)art.src=portrait(model);
  else art.src='/game/ui-'+{A:'tex_mainui_icon_herolist',B:'tex_pet_icon_dna',C:'tex_icon_petegg_feng03',D:'tex_mainui_icon_soulessence',E:'tex_icon_equipment_item_weapon_4_1'}[code[0]]+'.webp';
  art.onerror=()=>{art.remove();cover.hidden=true;};
  cover.append(art);
  top.append(lead,cover);
  const sub=node('p','notes',include?scopeText(data,code,cohort):
    tr('已隐藏比较条件与成绩明细|已隱藏比較條件與成績明細|条件と成績の詳細は非表示です'));
  const metrics=node('div','metrics');
  const metric=(key,value)=>{
    const cell=node('div','metric');
    cell.append(node('b','',String(value)),node('span','',key));
    metrics.append(cell);
  };
  const compare=code==='E03'&&tied===n;
  const [heading,placeValue,note]=placement(lang,item);
  metric(heading,placeValue);
  if(include){
    const value=summary.method==='wilson'?summary.rate:summary.value;
    metric(tr(data.published?'公开成绩|公開成績|公開記録':'我的成绩|我的成績|自分の記録'),scoreText(lang,code,value,cohort));
  }
  const backdrop=node('img','sc-bg-img no-lightbox');
  backdrop.src=code[0]==='E'?(include&&summary.hero?portrait(summary.hero):'/game/city.webp'):media[code[0]];backdrop.alt='';backdrop.decoding='async';
  backdrop.onerror=()=>backdrop.remove();
  header.append(backdrop,top,metrics,sub);
  if(note)header.append(node('p','notes',note));
  const body=node('div','pool-main single'),group=node('div','column');
  body.append(group);
  if(include&&Array.isArray(summary.awards)&&summary.awards.length){
    const pool=node('section',''),row=node('div','award-grid');
    pool.append(node('h4','pool-heading miao-subtitle',tr('最佳十连所得|最佳十連所得|ベスト10連')),row);
    for(const id of summary.awards){
      const cell=node('figure',''),face=node('div','portrait'),img=node('img','no-lightbox');
      img.alt='';img.src=portrait(id);img.decoding='async';img.onerror=()=>face.remove();
      face.append(img);cell.append(face,node('figcaption','',data.labels?.[id]||'#'+id));row.append(cell);
    }
    group.append(pool);
  }
  if(data.published)body.append(node('p','text-sm',tr('玩家公开作品 · 发布时成绩|玩家公開作品 · 發佈時成績|公開作品 · 公開時の記録')));
  const relative=position(item);
  if(include&&relative&&!compare){
    body.append(node('p','text-sm',tr('超过 |超過 |下位 ')+relative.below+
      tr(' 人 · 同分折半后的分位 | 人 · 同分折半後的分位 | 人 · 同点を半分含む百分位 ')+pct(lang,relative.mid)));
  }
  if(include&&summary.target&&summary.preset){
    body.append(node('p','text-sm',tr('赛前目标 · |賽前目標 · |事前目標 · ')+(data.labels?.[summary.target]||'#'+summary.target)));
  }else if(include&&n>1&&data.comparable>0){
    body.append(node('p','text-sm',tr('从本页 |從本頁 |このページの ')+data.comparable+tr(' 项可比成绩中选出| 項可比成績中選出| 件の比較可能な記録から選択')));
  }
  if(include){
    const value=summary.method==='wilson'?summary.rate:summary.value;
    if(summary.method==='wilson')body.append(node('p','text-sm',tr('排名取区间下限 |排名取區間下限 |区間の下限 ')+pct(lang,summary.low)));
    if(item.median!=null&&item.high!=null){
      body.append(node('p','text-sm',tr('同组中位 |同組中位 |同条件の中央値 ')+scoreText(lang,code,item.median,cohort)
          +tr(' · 最高 | · 最高 | · 最高 ')+scoreText(lang,code,item.high,cohort)));
      if(summary.stat)body.append(node('p','text-sm',statLabel(lang,summary.stat)+tr(' 与中位差 | 與中位差 | 中央値との差 ')+
        changeText(lang,summary.stat,value-item.median)));
    }
    cardFacts(data,item,body,group);
  }
  if(include&&summary.reference){
    const version=node('p','text-sm',tr('资料版本 · |資料版本 · |参照データ · '));
    version.append(node('code','whitespace-normal break-all',summary.reference));
    body.append(version);
  }
  body.append(node('div','du-divider my-1',siteName(lang)),
    node('p','text-sm',tr('同服自愿参与 · 规则 |同服自願參與 · 規則 |参加者の集計 · ルール ')+data.rule));
  if(include&&data.batchRef)body.append(node('p','text-sm tabular-nums',editionText(lang,data)));
  wrap.append(header,body);
  return wrap;
}

function downloadFile(name,content){
  const a=node('a');a.download=name;
  if(content instanceof Blob){
    a.href=URL.createObjectURL(content);
    setTimeout(()=>URL.revokeObjectURL(a.href),30000);
  }else a.href=content;
  a.click();
}

async function saveVisual(element,library,ext,ok,lang,beforeDownload) {
  await library('html-to-image.js');
  await Promise.allSettled([...element.querySelectorAll('img')].map(el=>el.decode()));
  await document.fonts.ready;
  if(!ok())return;
  // Measure the selected card at export width, independent of the sidebar,
  // mobile viewport or page zoom. Use the same local fonts for measurement
  // and rasterization. A web font is not available inside the detached image.
  const frame=document.createElement('div');
  frame.inert=true;frame.setAttribute('aria-hidden','true');
  Object.assign(frame.style,{position:'fixed',left:'-100000px',top:'0',width:element.matches('[data-build-card]')?'1080px':'540px',pointerEvents:'none'});
  const copy=element.cloneNode(true);
  for(const it of [copy,...copy.querySelectorAll('*')]){
    it.removeAttribute('id');it.style.fontFamily='system-ui, sans-serif';
    it.style.animation='none';it.style.transition='none';
    if(it.tagName==='IMG')it.loading='eager';
  }
  Object.assign(copy.style,{width:'100%',maxWidth:'none'});
  frame.append(copy);element.parentNode.append(frame);
  let result;
  try{
    await Promise.all([...copy.querySelectorAll('img')].map(img=>img.decode().catch(()=>{img.hidden=true;})));
    if(!ok())return;
    result=await window.htmlToImage.toPng(copy,{pixelRatio:2,
      backgroundColor:getComputedStyle(element).backgroundColor,skipFonts:true});
  }finally{frame.remove();}
  if(!ok()||!result.startsWith('data:image/png;base64,'))return;
  if(beforeDownload){await beforeDownload();if(!ok())return;}
  const filename='AzurPromilia-'+new Date().toISOString().slice(0,10)+'.'+ext;
  if(ext==='html'){
    // A disconnected picture with accessible text. No scripts, requests,
    // active links, session state, raw HTML or personal identifiers.
    const doc=document.implementation.createHTMLDocument(siteName(lang));
    doc.documentElement.lang=lang;
    const charset=doc.createElement('meta');charset.setAttribute('charset','utf-8');
    const csp=doc.createElement('meta');csp.httpEquiv='Content-Security-Policy';
    csp.content="default-src 'none'; img-src data:; base-uri 'none'; form-action 'none'";
    const size=doc.createElement('meta');size.name='viewport';size.content='width=device-width, initial-scale=1';
    doc.head.prepend(charset,csp,size);
    const img=doc.createElement('img');img.src=result;img.alt=element.innerText;
    img.setAttribute('width','100%');
    doc.body.append(img);
    result=new Blob(['<!doctype html>',doc.documentElement.outerHTML],{type:'text/html;charset=utf-8'});
  }
  downloadFile(filename,result);
}

function receipts(mount,view,lang){
  const tr=s=>t(lang,s),report=view.acceptance;
  mount.replaceChildren();
  if(!report)return;
  const panel=node('div','du-card bg-brand-soft');
  const body=node('div','du-card-body min-w-0');
  const header=node('h3','du-card-title',tr('这次收录了什么？|這次收錄了什麼？|今回の集計状況'));
  const fresh=report.accepted,solo=view.items.filter(x=>x.n===1).length;
  const counts=[tr('有效回执 |有效回執 |有効な受領記録 ')+fresh,
    tr('本页可比较 |本頁可比較 |このページで比較可能 ')+(view.items.length-solo),
    tr('同组仅自己 |同組僅自己 |同条件は自分のみ ')+solo];
  body.append(header,node('p','text-sm',counts.join(' · ')));
  const lines=[];
  if(report.pending)lines.push(report.pending+tr(' 份记录已修订。请在插件中同步最新回执。| 份紀錄已修訂。請在外掛中同步最新回執。| 件の記録が修正されました。プラグインで最新の記録を同期してください。'));
  else if(!fresh)lines.push(tr('还没有有效回执。请在插件中查看本机记录和分享状态。|還沒有有效回執。請在外掛中查看本機紀錄和分享狀態。|有効な記録がありません。プラグインで端末の記録と共有を確認してください。'));
  const egg=view.observations?.pets?.reduce((n,r)=>n+(r.missingEgg||0),0)||0;
  if(egg)lines.push(egg+tr(' 只缺原蛋或词缀。已计入孵化总数，只看原始记录。| 隻缺原蛋或詞綴。已計入孵化總數，只看原始紀錄。| 匹は卵や特性が不明です。孵化数には含まれます。'));
  if(view.observations?.draws?.some(x=>['partial','rarity','schedule'].includes(x.status)))
    lines.push(tr('部分卡池缺少池期、稀有度或完整序列。展开原始统计可看具体原因。|部分卡池缺少池期、稀有度或完整序列。展開原始統計可看具體原因。|一部のガチャで開催期間、レア度または履歴が不足しています。集計元の記録をご確認ください。'));
  if(fresh&&!report.pending&&solo)lines.push(tr('已收到，不必重传。可按同一规则查看更长时间的记录。|已收到，不必重傳。可按同一規則查看更長時間的紀錄。|受領済みです。再送は不要です。対応する記録では期間を広げて確認できます。'));
  for(const line of lines)body.append(node('p','text-sm',line));
  if(view.coverage?.length){
    const list=node('ul','du-list');
    const sources=['捕捉与孵化|捕捉與孵化|捕獲と孵化','抽卡|抽卡|ガチャ','记忆拆封|記憶拆封|メモリー開封'];
    for(const range of view.coverage){
      const item=node('li','du-list-row');
      const content=node('div','du-list-col-grow min-w-0 space-y-1');
      content.append(node('strong','block',tr(sources[range.channel])),
        node('p','text-sm tabular-nums',range.start+(range.end!==range.start?' – '+range.end:'')),
        node('p','text-sm',tr('有回执 |有回執 |受領済み ')+range.received+' / '+range.span+
          tr(' 天 · 区间内缺 | 天 · 區間內缺 | 日 ・ 区間中の未確認 ')+range.gaps+tr(' 天| 天| 日')));
      item.append(content);list.append(item);
    }
    body.append(list,node('p','text-sm',tr('仅统计已提交的有效回执。缺少的日期不计零，首尾日期之外的游玩情况未知。|僅統計已提交的有效回執。缺少的日期不計零，首尾日期之外的遊玩情況未知。|受領済みの有効な記録のみです。欠けた日は0とせず、区間外のプレイ状況は不明です。')));
  }
  panel.append(body);mount.append(panel);
}

function trend(mount,previous,item,lang,receipts) {
  const tr=s=>t(lang,s),delta=transition(previous,item,receipts);
  if(!delta)return;
  const line=[];
  if(delta.reset)line.push(tr('规则已更新，前后数值不直接比较。|規則已更新，前後數值不直接比較。|ルール変更前の数値とは比較できません。'));
  else{
    if(delta.changed){
      const value=v=>scoreText(lang,item.code,v,item.cohort);
      line.push(tr('个人成绩 |個人成績 |自分の記録 ')+value(previous.summary.value)+' → '+value(item.summary.value));
    }
    if(delta.move){
      line.push(tr('名次 |排名 |順位 ')+delta.move.from+' → '+delta.move.to);
      if(delta.move.measured)line.push(tr('我的成绩未变，排在我前面的人数|我的成績未變，排在我前面的人數|自分の記録は変わらず、上位の人数が')+
        (delta.move.change>0?tr('增加 |增加 |増加 '):tr('减少 |減少 |減少 '))+Math.abs(delta.move.change)+tr(' 人| 人| 人'));
    }
    if(delta.participants)line.push(tr('参与人数 |參與人數 |参加人数 ')+previous.n+' → '+item.n);
    if(delta.added)line.push(tr('我的档案有新增日报|我的檔案有新增日報|自分の日報が追加されました'));
    if(delta.revised)line.push(tr('我的档案有更新版本的日报|我的檔案有更新版本的日報|自分の日報に改訂あり'));
    if(delta.added||delta.revised||delta.changed&&delta.move)line.push(tr('以上变化可能同时发生，无法确定单一原因。|以上變化可能同時發生，無法確定單一原因。|同時に変わる場合があり、原因は特定できません。'));
  }
  mount.append(node('p','text-sm',tr('上次查看至今 · |上次查看至今 · |前回の表示から · ')+line.join(' · ')));
}

function windowOptions(mount,item,{lang,rule},fetchRange){
  if(!dateRange(item.code,item.cohort,7))return;
  const tr=s=>t(lang,s);
  const panel=node('div','space-y-2 my-3');
  const bar=node('div','flex flex-wrap gap-2 items-center');
  const line=node('div','text-sm space-y-1');line.setAttribute('role','status');
  const context=tr('只延长日期。同服、同规则、同条件，每人取期间最佳。仅供对照，不改变下方原成绩。|只延長日期。同服、同規則、同條件，每人取期間最佳。僅供對照，不改變下方原成績。|同じサーバー・ルール・条件で期間のみ延長し、各自の期間最高記録を比べます。下の記録は変わりません。');
  let version=0;
  for(const days of [7,30]){
    const btn=action(days+tr(' 天对照| 天對照| 日で比較'),async()=>{
      const v=++version;
      line.textContent=tr('正在读取…|正在讀取…|確認中…');
      btn.disabled=true;
      try{
        const info=await fetchRange({code:item.code,cohort:item.cohort,days});
        if(v!==version||!panel.isConnected||rule!==info.rule)return;
        const place=info.n===1?tr('同组仅自己|同組僅自己|同条件は自分のみ'):
          tr(info.tied>1?'并列 |並列 |同順位 ':'名次 |名次 |順位 ')+info.rank+' / '+info.n;
        line.textContent=[info.start+' – '+info.end,place,
          tr(adjusted.has(item.code)?'区间下限 |區間下限 |区間の下限 ':'期间最佳 |期間最佳 |期間最高 ')+scoreText(lang,item.code,info.value,item.cohort)].join(' · ');
        if(info.previous){
          const self=node('p','');
          self.dataset.selfHistory=item.code;
          const metric=adjusted.has(item.code)?tr('区间下限|區間下限|区間の下限'):tr('成绩|成績|記録');
          const describe=(day,value)=>day+' '+scoreText(lang,item.code,value,item.cohort);
          self.textContent=tr('我的同条件|我的同條件|同条件の自分の')+metric+' · '+
            describe(info.previous.day,info.previous.value)+' → '+describe(info.end,item.summary.value);
          const distance=item.summary.value-info.previous.value;
          const absolute=Math.abs(distance);
          const change=adjusted.has(item.code)?new Intl.NumberFormat(lang,{maximumFractionDigits:3}).format(absolute*100)+tr(' 个百分点| 個百分點| ポイント'):scoreText(lang,item.code,absolute,item.cohort);
          const direction=distance===0?tr('无变化|無變化|変化なし'):
            (distance>0?tr('增加 |增加 |増加 '):tr('减少 |減少 |減少 '))+change;
          self.textContent+=' · '+direction;
          line.append(self);
        }
      }catch(e){if(v===version&&panel.isConnected)line.textContent=e.message;}
      finally{btn.disabled=false;}
    },'du-btn du-btn-soft du-btn-sm');
    btn.dataset.period=days;bar.append(btn);
  }
  const clear=action(tr('回到当日|回到當日|当日のみ'),()=>{version++;line.textContent='';},'du-btn du-btn-ghost du-btn-sm');
  bar.append(clear);panel.append(node('p','text-sm',context),bar,line);
  mount.append(panel);
}

export function personal(root,signal,library) {
  if(signal.aborted)return;
  const data=JSON.parse(root.dataset.rank),{lang}=data,tr=s=>t(lang,s);
  const take=key=>root.querySelector('[data-'+key+']');
  const form=take('proof'),input=form.querySelector('input'),enabled=take('signed'),notice=take('rank-status');
  const host=take('personal'),choice=take('choice'),sheet=take('sheet'),hint=root.querySelector('#private-hint');
  const waiting=take('review');
  const resume=action(tr('恢复本浏览器会话|恢復此瀏覽器工作階段|セッションを再開'),()=>load());
  form.append(resume);form.hidden=false;notice.textContent='';
  const channel=typeof BroadcastChannel==='function'?new BroadcastChannel('daily-rank'):null;
  let version=0,expiry,timer,request,current,offset=0;
  const directory=picker(root,data,signal),mark=favorite(root,data,signal);
  const preferences=(key,until)=>{directory(key,until);mark(key,until);};
  let previous=new Map(),bound='';
  const itemKey=row=>[row.code,row.cohort].join(':');
  let receive=receiveTemplate(root,data);
  const hide=()=>{receive?.(null);host.hidden=true;take('receipts').replaceChildren();take('panels').replaceChildren();choice.replaceChildren();sheet.replaceChildren();take('targets').replaceChildren();take('observations').replaceChildren();current=null;};
  const controls=busy=>{
    for(const el of [...form.elements,...enabled.querySelectorAll('button'),...waiting.querySelectorAll('button')])el.disabled=busy;
    host.setAttribute('aria-busy',String(busy));
  };
  const reset=(msg='')=>{
    if(bound)preferences();
    refreshPortfolio=()=>{};previous.clear();bound='';version++;request?.abort();clearTimeout(timer);expiry=0;
    hide();input.value='';notice.textContent=msg;
    enabled.hidden=true;waiting.hidden=true;form.hidden=false;hint.hidden=false;controls(false);
  };
  // A second link to this board is a same-document navigation. Forget the
  // previous invitation and clear the private view before accepting it.
  window.addEventListener('hashchange',()=>{
    if(!location.hash.startsWith('#mine?'))return;
    reset();
    root.querySelector('[data-invitation]')?.remove();
    receive=receiveTemplate(root,data);
  },{signal});
  const expired=tr('会话已结束，请重新生成查榜码。|工作階段已結束，請重新產生查榜碼。|期限が切れました。新しいコードを発行してください。');
  const unavailable=tr('暂时无法读取，请稍后再试。|暫時無法讀取，請稍後再試。|時間をおいて再度お試しください。');
  async function send(endpoint,body,abort) {
    const r=await fetch('/v3/rank/'+endpoint,{method:'POST',headers:{'Content-Type':'application/json','X-Daily-Rank':'3'},
      body:JSON.stringify(body),signal:abort,referrerPolicy:'no-referrer',cache:'no-store',credentials:'same-origin',redirect:'error'});
    if(!r.ok&&r.status===409&&endpoint==='portfolio'){
      const detail=await r.json().catch(()=>({}));
      throw new Error(detail.error==='capacity'?tr('已达 16 张，请先撤回一张。|已達 16 張，請先撤回一張。|16件に達しました。1件取り下げてください。'):
        tr('成绩已变化，请刷新后重新预览。|成績已變更，請重新整理後再預覽。|記録が変わりました。更新して確認してください。'));
    }
    if(!r.ok)throw new Error(r.status===401?expired:r.status===409?tr('已过生效时间，请重新读取。|已過生效時間，請重新讀取。|開始時刻を過ぎました。再読み込みしてください。'):r.status===429?
       tr('请求较多，请稍等一分钟。|請求較多，請稍等一分鐘。|1分後に再度お試しください。'):unavailable);
    return await r.json();
  }
  async function permit(view,live,abort){
    if(!live()||view!==current)throw new Error(expired);
    try{
      const result=await send('authorization',{form:view.form},abort);
      if(result.status!=='approved'||result.region!==view.region||!live()||view!==current)
        throw new Error(expired);
    }catch(e){
      if(view===current&&e.message===expired)reset(expired);
      throw e;
    }
  }
  function verify(reply,start){
    expiry=start+reply.seconds*1000;
    if(!(expiry>Date.now()))return reset(expired);
    clearTimeout(timer);timer=setTimeout(()=>reset(expired),expiry-Date.now());
    form.hidden=enabled.hidden=hint.hidden=true;
    waiting.hidden=false;
    const at=new Date(reply.requested).toISOString().slice(0,19).replace('T',' ')+' UTC';
    const until=new Date(expiry).toLocaleTimeString(lang);
    const digits=node('strong','font-mono text-xl',reply.challenge);
    notice.replaceChildren(regionText(lang,reply.region)+' · '+at+' · ',digits,
      node('span','block',tr('在签发码的插件里点「查看申请」。仅当数字和时间一致才批准。请在 |在簽發碼的外掛裡點「查看申請」。僅當數字和時間一致才核准。請在 |発行元の「申請を確認」で数字と時刻が一致した場合だけ許可してください。')+
        until+tr(' 前完成。| 前完成。| まで有効です。')));
    take('check').focus({preventScroll:true});
  }
  const renderPublic=record=>card({...data,region:record.region,rule:record.rule,
    published:true,comparable:0,asOf:record.batchTime||record.asOf,batchRef:record.batchRef,settling:record.settling},record.item,record.details);
  const refreshPublic=publicCards(root,data,signal,send,renderPublic,
    (frame,live,validate)=>saveVisual(frame,library,'png',live,lang,validate));
  let refreshPortfolio=()=>{};
  const manage=view=>async doc=>{
    if(current!==view||Date.now()>=expiry)throw new Error(expired);
    try{
      const answer=await send('portfolio',{...doc,form:view.form},request.signal);
      if(current!==view||Date.now()>=expiry)throw new Error(expired);
      return answer;
    }catch(e){
      if(current===view&&e.message===expired)reset(expired);
      throw e;
    }
  };
  const show=index=>{
    const item=current.items[index];
    sheet.replaceChildren();
    const nav=node('div','flex flex-wrap items-end gap-2 w-full min-w-0');
    const field=node('label','du-fieldset min-w-0 grow basis-60');
    field.append(node('span','du-fieldset-legend',tr('选择成绩|選擇成績|記録を選択')));
    const list=node('select','du-select w-full max-w-full pe-8 truncate');
    current.items.forEach((row,i)=>{
      const short=scopeText(data,row.code,row.cohort);
      const option=node('option','',label(lang,row.code)+' · '+(row.code[0]==='E'?short.split(' · ').slice(0,2).join(' · '):short));
      option.title=short;
      option.value=String(i);option.dataset.code=row.code;list.append(option);
    });
    list.value=String(index);
    list.onchange=()=>{show(Number(list.value));choice.querySelector('select').focus({preventScroll:true});};
    field.append(list);
    const link=node('a','du-btn du-btn-sm du-btn-soft',tr('查看同组排行|查看同組排行|同じ条件の順位'));
    if(item.n===1)link.textContent=tr('查看分组条件|查看分組條件|比較条件を確認');
    link.href='/rank?'+new URLSearchParams({region:data.region,lang,code:item.code,cohort:publicScope(item.code,item.cohort)})+'#boards';
    nav.append(field,link);choice.replaceChildren(nav);
    const opts=node('div','flex flex-wrap items-center gap-2 my-3');
    const check=node('input','du-checkbox shrink-0');check.type='checkbox';check.checked=true;
    const describe=node('label','label flex items-center gap-2');describe.append(check,tr('显示成绩明细|顯示成績明細|詳細を表示'));
    const preview=node('div','flex justify-center');
    const alert=node('p','text-sm');alert.setAttribute('role','status');
    const paint=()=>{preview.replaceChildren(card(data,item,check.checked));alert.textContent='';};
    check.onchange=paint;paint();
    opts.append(describe);
    for(const ext of ['png','html','txt'])opts.append(action(ext==='txt'?
      tr('保存文字版|儲存文字版|テキストを保存'):tr('保存 |儲存 |保存 ')+ext.toUpperCase(),async()=>{
      const el=preview.firstElementChild;
      const live=()=>!signal.aborted&&el.isConnected&&Date.now()<expiry;
      if(!live())return reset(expired);
      for(const el of opts.querySelectorAll('button,input'))el.disabled=true;
      try{
        await permit(view,live,request.signal);
        if(ext==='txt')saveText(data,item,check.checked);
        else await saveVisual(el,library,ext,live,lang);
        if(live())alert.textContent=tr('已生成文件。|已產生檔案。|生成しました。');
      }catch{if(live())alert.textContent=tr('导出失败，请重试。|匯出失敗，請重試。|保存できませんでした。');}
      finally{for(const el of opts.querySelectorAll('button,input'))el.disabled=false;}
    }));
    const view=current,epoch=version;
    const liveEdition=root.querySelector('[data-edition]')?.dataset.edition;
    if(liveEdition&&view.batchRef&&liveEdition!==view.batchRef)
      sheet.append(node('p','text-sm',tr('公榜与个人记录的统计批次不同，可重新打开同组排行核对。|公榜與個人紀錄的統計批次不同，可重新開啟同組排行核對。|公開順位とは集計時刻が異なります。同条件の順位を開き直してください。')));
    trend(sheet,previous.get(itemKey(item)),item,lang,view.acceptance);
    windowOptions(sheet,item,data,async payload=>{
      if(epoch!==version||Date.now()>=expiry)throw new Error(expired);
      try{return await send('reference',{...payload,form:view.form},request.signal);}
      catch(e){if(epoch===version&&e.message===expired)reset(expired);throw e;}
    });
    sheet.append(preview,opts,alert);
    benchmarks(sheet,item,data,manage(view));
    publish(sheet,item,data,view.publish,manage(view),renderPublic,()=>{
      refreshPublic();refreshPortfolio();
    });
    const reason=section(sheet,tr('为什么排在这里|為什麼排在這裡|順位の理由'));
    reason.item.dataset.reason=item.code;
    reason.body.append(node('strong','',scopeText(data,item.code,item.cohort)));
    for(const line of [...facts(data,item),...explanation(lang,item)])reason.body.append(node('p','text-sm',line));
    if(item.budget){
      const {n,rank,tied}=item.budget;
      const summary=item.summary;
      const group=section(sheet,tr('用同样投入比较|用同樣投入比較|同じ回数で比較'));
      group.item.dataset.budget=item.code;
      const same=item.code[0]==='A'?summary.n+tr(' 抽 · 继承 | 抽 · 繼承 | 回 · 引継ぎ ')+summary.carry+tr(' 抽| 抽| 回'):
        summary.n+tr(({B:' 只捕捉| 隻捕捉| 体捕獲',C:' 枚蛋| 枚蛋| 個の卵',D:' 件产物| 件產物| 個の報酬'})[item.code[0]]);
      group.body.append(node('p','',scopeText(data,item.code,item.cohort)+' · '+same));
      const p=position(item.budget);
      if(!p)group.body.append(node('p','',tr('仅你一份同投入记录，暂不排名。|僅你一份同投入紀錄，暫不排名。|同じ条件が1件だけのため順位はありません。')));
      else{
        group.body.append(node('p','',tr('名次|名次|順位')+' '+rank+' / '+n+
          ' · '+tr('同分含你 |同分含你 |同点（自分を含む）')+tied+' · '+tr('分位 |百分位 |百分位 ')+pct(lang,p.mid)));
        group.body.append(node('p','',tr('同等或更好 |同等或更好 |同じかそれ以上 ')+(n-p.below)+' / '+n));
      }
    }
    compareBox(sheet,data,item,view.items);
  };
  const load=async(page=0,code=null,target=null)=>{
    const epoch=++version;
    if(current&&code===null&&current.form===bound&&Date.now()<expiry){
      for(const item of current.items)previous.set(itemKey(item),{receipts:current.acceptance,code:item.code,cohort:item.cohort,n:item.n,rank:item.rank,rule:item.rule,summary:{value:item.summary.value,order:item.summary.order}});
      while(previous.size>240)previous.delete(previous.keys().next().value);
    }else previous.clear();
    request?.abort();request=new AbortController();
    const abort=request.signal;
    hide();controls(true);notice.textContent=tr('正在核对成绩…|正在核對成績…|確認中…');
    input.value='';
    try{
      if(!bound||code!==null){
        const issued=Date.now(),fresh=code!==null;
        const reply=fresh?await send('exchange',{code},abort):await send('authorization',{},abort);
        code=null;
        if(epoch!==version||abort.aborted||signal.aborted)return;
        if(fresh)channel?.postMessage('changed');
        if(reply.status==='pending')return verify(reply,issued);
        if(reply.status!=='approved')return reset(expired);
      }
      if(!data.labels)data.labels=await fetch('/game/names-'+lang+'.json',{signal:abort}).then(r=>r.ok?r.json():{}).catch(()=>({}));
      const start=Date.now();
      const view=await send('mine',{offset:page,overview:true},abort);
      if(!data.encounters && (view.panels?.saved?.some(p=>p.snapshot.battle)||view.items.some(r=>r.code==='E10'))){
        // One shared dictionary; no lookup discloses the encounter selected.
        data.encounters=await fetch('/game/encounters.json',{signal:abort,credentials:'omit'})
          .then(r=>r.ok?r.json():null).catch(()=>null);
      }
      if(epoch!==version||signal.aborted)return;
      offset=page;
      expiry=start+view.seconds*1000;
      if(!(expiry>Date.now()))return reset(expired);
      clearTimeout(timer);timer=setTimeout(()=>reset(expired),expiry-Date.now());
      waiting.hidden=hint.hidden=form.hidden=true;enabled.hidden=false;
      Object.assign(data,{region:view.region,asOf:view.asOf,rule:view.rule,batchRef:view.batchRef,settling:view.settling});
      if(bound!==view.form)previous.clear();
      if(bound!==view.form)preferences(view.form,expiry);
      bound=view.form;
      current=view;data.comparable=view.items.filter(x=>x.n>1).length;
      const accepted=node('div');
      take('receipts').append(accepted);
      receipts(accepted,view,lang);
      if(view.paused?.length)take('receipts').append(node('p','text-sm',
        tr('正在核对，暂不排列 · |正在核對，暫不排列 · |確認中のため順位対象外 · ')+view.paused.map(id=>label(lang,id)).join('、')));
      refreshPortfolio=portfolio(take('receipts'),data,view.publish,manage(view),renderPublic,refreshPublic);
      highlights(take('receipts'),lang,view.highlights||[],row=>{
        if(view!==current||epoch!==version||Date.now()>=expiry)return;
        const offset=Math.floor(row.idx/80)*80;
        if(offset!==page)return load(offset,null,row);
        show(row.idx%80);
        choice.scrollIntoView({block:'center'});choice.querySelector('select')?.focus({preventScroll:true});
      });
      notice.textContent=regionText(lang,view.region)+' · '+new Date(expiry).toLocaleTimeString(lang,{hour:'2-digit',minute:'2-digit'})+
        tr(' 自动退出| 自動登出| に終了');
      host.hidden=document.hidden;
      take('back').hidden=!page;take('more').hidden=!view.more;
      if(!view.choices)take('targets').textContent=tr('本次仅可查看和导出。需要设置目标时，请重新申请并在插件中允许设置目标。|本次僅可查看和匯出。需要設定目標時，請重新申請並在外掛中允許設定目標。|今回は閲覧と保存のみです。目標を設定するには再申請し、プラグインで目標の設定を許可してください。');
      else goals(take('targets'),data,async(endpoint,payload)=>{
        if(epoch!==version||abort.aborted||Date.now()>=expiry)throw new Error(expired);
        try{return await send(endpoint,{...payload,form:view.form},abort);}
        catch(e){if(epoch===version&&e.message===expired)reset(expired);throw e;}
      },change=>{
        if(!view.observations||epoch!==version)return;
        const {day,kind,item}=change;
        const list=view.observations.targets.filter(row=>row.day!==day||row.kind!==kind);
        if(item)list.unshift(change);
        view.observations.targets=list.slice(0,12);
        take('observations').replaceChildren();
        history(take('observations'),data,view.observations,view.panels,take('panels'));
      });
      const exportPersonal=async (element,ext)=>{
        const live=()=>epoch===version&&!signal.aborted&&element.isConnected&&Date.now()<expiry;
        if(!live())return reset(expired);
        await permit(view,live,abort);
        return saveVisual(element,library,ext,live,lang);
      };
      const panels=take('panels');
      const historyArea=take('observations');
      const status=node('div','text-sm');
      status.setAttribute('role','status');
      const read=action(tr('查看角色面板与原始统计|查看角色面板與原始統計|キャラ詳細と元の記録を見る'),async()=>{
        if(read.disabled||view!==current||epoch!==version||Date.now()>=expiry)return;
        read.disabled=true;
        status.textContent=tr('正在核对记录…|正在核對紀錄…|記録を確認中…');
        // Lucian #439. The actual response replaces the skeleton.
        const loading=node('div','ux u439 is-loading');
        loading.setAttribute('aria-hidden','true');
        loading.innerHTML='<div class="u439-sk"><i class="u439-im"></i><div class="u439-tx"><i class="a"></i><i class="b"></i><i class="c"></i></div><div class="u439-mt"><i></i><i></i></div></div>';
        status.append(loading);
        try{
          const detail=await send('insights',{form:view.form},abort);
          if(view!==current||epoch!==version||Date.now()>=expiry)return;
          if(detail.region!==view.region||detail.rule!==view.rule)throw Error(expired);
          if(detail.panels?.saved?.some(p=>p.snapshot.battle)&&!data.encounters)
            data.encounters=await fetch('/game/encounters.json',{signal:abort,credentials:'omit'})
              .then(r=>r.ok?r.json():null).catch(()=>null);
          if(view!==current||epoch!==version||Date.now()>=expiry)return;
          Object.assign(view,{observations:detail.observations,panels:detail.panels,coverage:detail.coverage});
          receipts(accepted,view,lang);
          historyArea.replaceChildren();
          history(historyArea,data,view.observations,view.panels,panels);
          const full=node('div','space-y-3');
          if(detail.batchRef&&detail.batchRef!==view.batchRef)full.append(node('p','text-sm',editionText(lang,detail)+
            tr(' · 明细已更新，请刷新榜单后核对。| · 明細已更新，請重新整理榜單後核對。| ・詳細が更新されました。順位を更新してください。')));
          buildView(full,{...data,asOf:detail.asOf,batchRef:detail.batchRef},view.panels,exportPersonal);
          if(historyArea.children.length)full.append(action(tr('转到原始统计|跳至原始統計|元の記録へ'),()=>{
            const target=historyArea.querySelector('summary');
            target?.focus({preventScroll:true});historyArea.scrollIntoView({block:'center'});
          }));
          status.remove();read.replaceWith(full);
          full.querySelector('summary,button')?.focus({preventScroll:true});
        }catch(e){
          if(view!==current||epoch!==version)return;
          if(e.message===expired)return reset(expired);
          status.textContent=unavailable;read.disabled=false;
        }
      });
      read.dataset.insights='';
      panels.append(read,status);
      petReview(take('panels'),data,async query=>{
        if(epoch!==version||Date.now()>=expiry)throw new Error(expired);
        try{
          const r=await send('companions',{...query,form:view.form},abort);
          if(epoch!==version||r.revision!==view.rule||r.region!==view.region||Date.now()>=expiry)
            throw new Error(expired);
          return r;
        }catch(e){if(epoch===version&&e.message===expired)reset(expired);throw e;}
      },exportPersonal);
      receive?.({...view,offset:page},async(board,from)=>{
        if(epoch!==version||Date.now()>=expiry)throw new Error(expired);
        try{return await send('mine',{code:board,offset:from},abort);}
        catch(e){if(epoch===version&&e.message===expired)reset(expired);throw e;}
      },index=>{
        if(view!==current||epoch!==version||Date.now()>=expiry)return;
        show(index);choice.scrollIntoView({block:'center'});choice.querySelector('select').focus({preventScroll:true});
      });
      if(view.items.length){
        const index=target?view.items.findIndex(r=>r.code===target.code&&r.cohort===target.cohort):0;
        show(Math.max(index,0));
        if(target){
          if(index<0)notice.textContent=tr('记录已变化，请回到第一页重新选择。|紀錄已變化，請回到第一頁重新選擇。|記録が更新されました。先頭で選び直してください。');
          else{choice.scrollIntoView({block:'center'});choice.querySelector('select')?.focus({preventScroll:true});}
        }
      }
      else sheet.textContent=tr('暂无可比成绩，请核对记录是否已结算。|暫無可比成績，請核對記錄是否已結算。|確定した記録を確認してください。');
    }catch(e){
      if(epoch===version&&!abort.aborted)reset(e.message===expired||e.message===unavailable||e.message.includes('1分')||e.message.includes('一分钟')?e.message:unavailable);
    }finally{if(epoch===version)controls(false);}
  };
  form.onsubmit=e=>{e.preventDefault();const code=input.value.trim();if(code)load(0,code);};
  take('back').onclick=()=>load(Math.max(0,offset-80));
  take('more').onclick=()=>load(offset+80);
  take('update').onclick=()=>load(offset);
  take('check').onclick=()=>load();
  take('cancel').onclick=take('leave').onclick=async()=>{
    reset();controls(true);channel?.postMessage('changed');
    try{
      await send('logout',{},signal);
      if(!signal.aborted){reset(tr('已经退出。|已登出。|ログアウトしました。'));input.focus();}
    }catch{if(!signal.aborted)reset(tr('页面已清空，网络恢复后请重试退出。|頁面已清空，網路恢復後請重試登出。|画面を消去しました。接続後に再度ログアウトしてください。'));}
  };
  if(channel)channel.onmessage=()=>reset();
  window.addEventListener('pagehide',()=>reset(),{signal});
  // Unlock an already-loaded page only for the same profile. No background
  // timer or repeated list download while the user is in the game.
  let focus=0;
  document.addEventListener('visibilitychange',async()=>{
    const turn=++focus,view=current;
    if(document.hidden){
      if(view)host.hidden=true;
      return;
    }
    if(expiry&&Date.now()>=expiry)return reset(expired);
    if(!view)return;
    const live=()=>current===view&&turn===focus&&Date.now()<expiry&&!signal.aborted;
    try{
      await permit(view,()=>current===view&&Date.now()<expiry&&!signal.aborted,request.signal);
      if(live())host.hidden=false;
    }catch(e){
      if(live())reset(e.message===expired?expired:unavailable);
    }
  },{signal});
  signal.addEventListener('abort',()=>{reset();channel?.close();},{once:true});
}
