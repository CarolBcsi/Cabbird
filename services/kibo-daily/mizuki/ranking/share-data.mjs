// Data-only projection shared by the browser and the authenticated compact
// response. Never include a snapshot, owner, link, key, timestamps of play
// or an unfiltered raw description. Public works pass a smaller projection.
import {profileFor} from './profile-sheet.mjs';
import {axes,grades,formName,jobName,affixName,regionText,groups,statLabel,
  statFormat,changeText,pct,scoreText,scopeText,label,t,position} from './catalog.mjs';

function panelGroup(lang,code){
  const labels={
    E01:'同定弦等养成阶段，不限武器和套装|同調律等養成階段，不限武器和套裝|同じ調律等の育成段階、装備は不問',
    E02:'同一技能与图鉴上限|同一技能與圖鑑上限|同じスキルと図鑑上限',
    E03:'武器、灵子、技能等级与搭档种类相同，比较其他装备|武器、靈子、技能等級與搭檔種類相同，比較其他裝備|武器・霊子・スキルLv・キボの種類を揃えて他の装備を比較',
    E07:'同阶段的常驻属性，不含临时加成|同階段的常駐屬性，不含臨時加成|同じ育成段階の常時能力。一時効果は除外',
    E11:'装备与灵子养成档位、技能等级相同，不限款式|裝備與靈子養成級別、技能等級相同，不限款式|装備・霊子の育成段階とスキルLvが一致、種類は不問'
  };
  return labels[code]?t(lang,labels[code]):'';
}
function comparisons(lang,row){
  const a=row.code==='E01'&&row.profile?.matched;
  if(!a)return '';
  const tr=s=>t(lang,s);
  const place=(v,label)=>v?.n>1&&v.rank&&v.rank<=v.n?
    tr(label)+(v.tied===v.n?tr('全组同值|全組同值|全員同値'):((v.tied>1?tr('并列 |並列 |同率 '):'')+'#'+v.rank))+' / '+v.n:'';
  return [place(a.weapon,'同武器 |同武器 |同じ武器 '),place(a.loadout,'同配装与技能 |同配裝與技能 |同じ装備とスキル ')].filter(Boolean).join('    ');
}
export function facts(data,row,structured=false) {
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
    if(!structured&&panelGroup(lang,code)){
      note('主榜条件|主榜條件|比較条件',panelGroup(lang,code));
      const result=comparisons(lang,row);
      if(result){
        note('细分对照|細分對照|内訳',result);
        note('对照口径|對照方式|条件',tr('同武器含等级、品阶和品质。同配装还要求另外四件装备、灵子和已记录的技能等级一致，均不限同行奇波。|同武器含等級、品階和品質。同配裝另要求其他四件裝備、靈子與已記錄的技能等級一致，均不限同行奇波。|武器のLv・段階・品質も一致。同じ装備では他の4部位・霊子・記録済みのスキルLvも一致。同行キボは不問。'));
      }
    }
    if(s.skill)note('技能等级 / 图鉴收录等级|技能等級 / 圖鑑收錄等級|スキルLv / 図鑑の記載Lv',name(s.skill)+' '+s.lv+' / '+s.cap);
    if(s.weapon)note('武器',name(s.weapon[0])+' Lv.'+s.weapon[1]);
    if(s.soul)note('灵子|靈子|霊子',name(s.soul[0])+' Lv.'+s.soul[1]);
    if(s.pet)note('奇波|奇波|キボ',name(s.pet));
    if(s.gear)list('装备|裝備|装備',s.gear.map(r=>r[0]));
  }
  return parts;
}

export function placement(lang,{code,rank,n,tied}){
  const tr=s=>t(lang,s);
  if(n===1)return [tr('个人记录|個人紀錄|個人記録'),tr('同组仅自己|同組僅自己|同条件は自分のみ'),
    tr('只有一份成绩，暂时无法比较。|只有一份成績，暫時無法比較。|記録が1件のため比較できません。')];
  if(code==='E03'&&tied===n)return [tr('达成记录|達成記錄|達成記録'),
    tr('暂无属性差异|暫無屬性差異|能力差なし'),n+tr(' 人| 人| 人')];
  return [(tied>1?tr('并列名次|並列名次|同順位'):tr('名次|名次|順位'))+tr(' / 参与人数| / 參與人數| / 参加人数'),
    rank+' / '+n,tied>1?tied+tr(' 人同分| 人同分| 人が同点'):''];
}

export const siteName=lang=>t(lang,'蓝源日报|藍源日報|藍源日報');


// Only local game identifiers, screened in both renderers. A category
// illustration is decorative; it must not imply a receipt for a rare item.
const covers={
 A:[104001,108001,101008,108003,101010],B:[500020,500573,500360],C:[500573,500360,500020],
 D:[10014],E:[101010,104001,108001,101008]
};
function modelID(s){
  return s.hero||s.species||s.specimens?.[0]?.[0]||s.item||s.awards?.[0]||s.prizes?.[0]?.[0]||s.egg||0;
}
const clean=value=>String(value??'').replace(/[\p{Cc}\p{Cf}<>]|##|https?:\S+/giu,'').trim();
const brief=(v,len=28)=>{const a=Array.from(clean(v));return a.length<=len?a.join(''):a.slice(0,len-1).join('')+'…';};
const makePair=(key,value,image=0)=>[brief(key,17),brief(value,26),image];

export function ticket(data,item,include){
  const {lang,region}=data,tr=s=>t(lang,s);
  const {code,rank,n,tied,cohort}=item,key=code[0];
  const s=include?item.summary:{};
  const name=id=>data.labels?.[id]||'#'+id;
  const rel=position(item),same=code==='E03'&&tied===n;
  const solo=n===1,placed=!!rel&&!same;
  const art=include?modelID(s):0;
  const cover=covers[key][(Number(code.slice(1))-1)%covers[key].length];
  const setup=include?scopeText(data,code,cohort):'';
  const score=include?scoreText(lang,code,s.method==='wilson'?s.rate:s.value,cohort):'';
  const tag=solo?tr('仅有个人记录|僅有個人紀錄|自分の記録のみ'):
    same?tr('暂无属性差异|暫無屬性差異|能力差なし'):
    tied>1?tr('并列名次|並列名次|同順位'):tr('同组名次|同組名次|同じ条件の順位');
  const place=placed?'#'+rank+' / '+n:tr('共 |共 |計 ')+n+tr(' 人| 人| 人');
  const mark=placed?pct(lang,rel.mid):'';
  const title=label(lang,code);
  const display=include?tr('我的成绩|我的成績|自分の記録'):tr('已隐藏明细|已隱藏明細|詳細は非表示');
  const local=tr('同服自愿参与|同服自願參與|同じサーバーの参加者');
  const header=siteName(lang)+'  /  '+regionText(lang,region)+'  ·  '+tr(groups[key]);
  const meta=[data.rule||item.rule,data.batchRef||'',data.asOf?.slice(0,10)].filter(Boolean).join('   ·   ');
  const info=placed?[
    makePair(tr('参与人数|參與人數|参加人数'),n),
    makePair(tr('排在前面|排在前面|上位人数'),rank-1),
    makePair(tr('同分人数|同分人數|同点人数'),tied),
    makePair(tr('超过人数|超過人數|下位人数'),rel.below)
  ]:[makePair(tr('参与人数|參與人數|参加人数'),n)];
  const out={
    title,header,meta,place,tag,mark,cover,art,
    sub:brief(setup,54),name:brief(art?name(art):tr(groups[key]),25),score,
    caption:data.published?tr('发布时成绩|發佈時成績|公開時の記録'):display,
    legend:placed?tr('同分折半分位|同分折半百分位|同点を半分含む百分位'):tr('仅展示记录|僅展示紀錄|記録のみ'),
    note:placed?(tied>1?tied+tr(' 人同分| 人同分| 人同点'):tr('超过 |超過 |下位 ')+rel.below+tr(' 人| 人| 人')):tag,
    stamp:local+(data.settling?tr(' · 其余组计算中| · 其餘組計算中| ・ほかの条件は集計中'):''),
    rows:[],strip:[],axes:[],prizes:[]
  };
  const row=(k,v)=>{if(v!==null&&v!==undefined&&v!=='')out.rows.push(makePair(tr(k),v));};
  if(include){
    if(s.specimens?.length){
      out.strip=s.specimens.map(([id,count])=>makePair(name(id),'× '+count,id));
      row('特殊物种数|特殊物種數|特殊個体の種類',s.kinds);
      if(s.kinds>out.strip.length)row('物种展示|物種展示|表示種数',out.strip.length+' / '+s.kinds);
    }
    if(s.forms?.length===5)for(const [i,count] of s.forms.entries())
      if(count)row(formName(lang,i+1),count);
    if(s.stat)row('面板属性|面板屬性|ステータス',statLabel(lang,s.stat));
    if(s.method==='wilson'){
      row('命中 / 尝试|命中 / 嘗試|獲得 / 試行',s.hits+' / '+s.trials);
      row('排名用下限|排名用下限|順位判定の下限',pct(lang,s.low));
    }
    if(key==='A'){
      const events=data.pools?.[cohort.split('/')[2]];
      out.pool=brief(events?.split(' · ')[0]||(s.pool?tr('卡池 |卡池 |ガチャ ')+s.pool:title));
      out.prizes=(s.prizes||s.awards?.map(id=>[id,null,1])||(s.item?[[s.item,s.gap||null,1]]:[])).slice(0,7)
        .map(([id,gap,count])=>[id,brief(name(id),12),(gap?gap+tr(' 抽| 抽| 回'):'—')+(count>1?' ×'+count:'')]);
      if(['A05','A03'].includes(code)&&s.cycles&&Number.isFinite(s.spent)){
        out.average=scoreText(lang,'A03',s.spent/s.cycles);
        row('平均出金间隔|平均出金間隔|平均間隔',out.average);
      }
      if(code==='A05'){
        out.detail=[tr('共 |共 |計 ')+s.n+tr(' 抽| 抽| 回'),s.gold+tr(' 金| 金| 最高レア'),
          ...(s.known===s.gold&&s.known?['UP × '+s.up]:[]),...(out.average?[tr('平均 |平均 |平均 ')+out.average]:[])].join('    ');
        out.record=s.combinations>out.prizes.length?tr('展示 7 / |展示 7 / |表示 7 / ')+s.combinations:
          s.gold===0?tr('尚未出金|尚未出金|最高レアなし'):
          out.prizes.length?tr('五星与出金间隔|五星與出金間隔|最高レアと間隔'):tr('仅有汇总|僅有匯總|集計のみ');
        out.pullTitle=tr('抽卡战报|抽卡戰報|ガチャレポート')+'  /  '+out.pool;
        out.pullNote=tr('按奖品归类 · 数字为出金间隔 · 未确认的间隔显示为 —|按獎品歸類 · 數字為出金間隔 · 未確認的間隔顯示為 —|入手品ごとに表示 · 数字は最高レアの間隔、未確認は —');
        out.pullCount=tr('首池命中率和名次 · 共 {n} 期|首池命中率和名次 · 共 {n} 期|先頭のガチャの獲得率と順位 · {n} 件');
      }
    }
    if(s.axes?.length===6&&s.axes.every(v=>Number.isInteger(v)&&v>=1&&v<grades.length)){
      out.axes=s.axes.map((v,i)=>[tr(axes[i]),grades[v],Math.round(v*10000/9)]);
    }
    const parts=[s.weapon,...s.gear||[],s.soul].filter(v=>Array.isArray(v)&&v[0]);
    if(parts.length)out.strip=parts.map(([id,lv,stars,quality])=>makePair(name(id),
      'Lv.'+lv+(stars!=null?'  '+stars+'★':'')+(quality!=null?tr('  品质 |  品質 |  品質 ')+quality:''),id));
    if(!out.strip.length&&out.prizes.length)
      out.strip=out.prizes.slice(0,5).map(([id,name,gap])=>makePair(name,gap==='—'?gap:tr('间隔 |間隔 |間隔 ')+gap,id));
    if(!out.strip.length&&out.axes.length)out.strip=out.axes.map(([attr,g])=>makePair(attr,g));
    if(s.level)row('等级|等級|レベル','Lv.'+s.level+'  ★'+(s.star??0));
    if(s.rank!=null&&s.grade!=null)row('突破 / 定弦|突破 / 定弦|突破 / 調律',s.rank+' / '+s.grade);
    for(const fact of facts(data,item,true)){
      if(['获取时六维','最佳十连所得','装备','95% 区间','实际命中'].includes(fact.key)||String(fact.value).length>38)continue;
      if(out.rows.length>=5)break;
      row(fact.title,fact.value);
    }
    if(item.benchmark?.median!=null)row(s.method==='wilson'?'下限中位数|下限中位數|下限の中央値':'同组中位|同組中位|同条件の中央値',scoreText(lang,code,item.benchmark.median,cohort));
    if(item.budget?.n>1)row('同投入名次|同投入名次|同じ回数の順位','#'+item.budget.rank+' / '+item.budget.n);
    if(s.day&&!setup.includes(s.day))row('记录日期|紀錄日期|記録日',s.day);
    if(Array.isArray(s.cardStats)&&s.cardStats.length&&['E01','E07'].includes(code)){
      // Each axis is a within-cohort midrank percentile. Absolute hero
      // attributes have different units, so they belong in the stat list.
      out.rows=s.cardStats.map(([id,value])=>makePair(statLabel(lang,id),statFormat(lang,id,value)));
      out.caption=statLabel(lang,s.stat);
      const measured=s.cardStats.filter(([, ,v])=>Number.isInteger(v)&&v>=0&&v<=10000);
      if(measured.length>=3&&measured.some(([id])=>id===s.stat)){
        out.axes=measured.map(([id,_,v])=>[statLabel(lang,id),Math.round(v/100)+'%',v]);
        out.note=tr('各轴为同组分位|各軸為同組百分位|各軸は同条件の百分位');
      }
      if(out.rows.length<6&&item.benchmark?.median!=null)
        row(tr('中位 |中位 |中央値 ')+statLabel(lang,s.stat),scoreText(lang,code,item.benchmark.median,cohort));
    }
  }
  if(!out.strip.length)out.strip=info;
  else if(out.strip.length<4&&placed&&!out.axes.length)
    out.strip.push(...info.slice(-(4-out.strip.length)));
  out.badge=placed?(tied>1?tag:rank===n?tr('第 {n} 名|第 {n} 名|{n}位').replace('{n}',n):tr('前 |前 |上位 ')+pct(lang,rank/n)):tag;
  if(out.rows.length<5)row('服务器|伺服器|サーバー',regionText(lang,region));
  if(out.rows.length<5)row('统计截至|統計截至|集計日',data.asOf?.slice(0,10));
  if(out.rows.length<5)row('规则版本|規則版本|ルール',data.rule||item.rule);
  if(!include){
    out.name='';
    out.score=place;
    out.caption=tag;
    out.tag=display;
    out.place='';
    out.note='';
  }
  if(include){
    const profile=profileFor(data,item,out);
    if(profile){
      out.profile=profile;
      if(profile.hero&&panelGroup(lang,code)){
        profile.effects.push([tr('主榜条件|主榜條件|比較条件'),panelGroup(lang,code),0]);
        const ref=comparisons(lang,item);
        if(ref)out.comparison=[tr('细分对照|細分對照|内訳'),ref,0];
      }
    }
  }
  out.rows=out.rows.slice(0,6);
  return out;
}

// A single, explicit page selection. No hidden auto-paging and no totals
// computed by adding the same pool under its several different measures.
export function sheetRows(page,index,layout){
  if(layout==='B1')return [index,...page.map((_,i)=>i).filter(i=>i!==index)].slice(0,12);
  if(layout==='B3'){
    const seen=new Set(),rows=[];
    for(const i of [index,...page.map((_,i)=>i).filter(i=>i!==index)]){
      const r=page[i];
      if(r.code!=='A05'||seen.has(r.cohort))continue;
      seen.add(r.cohort);rows.push(i);
      if(rows.length===6)break;
    }
    if(rows.length)return rows;
  }
  return [index];
}
