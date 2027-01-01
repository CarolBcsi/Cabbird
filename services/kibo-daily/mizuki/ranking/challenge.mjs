import {adjusted, changeText, number, codes, equipment, label, low, publicScope, regionText, scoreText, scopeText, t} from './catalog.mjs';
import {kindOf, requirement} from './handbook.mjs';
import {action, node, section} from './private-tools.mjs';

// A link describes one public comparison template. Never serialize a row,
// proof, report id, saved loadout, encrypted key or player's rank. Exact
// loadouts, egg mixes, and time/party combinations are deliberately omitted.
// Only the hash is used. Opening it does not read any personal data.
const decimal=/^(?:0|[1-9]\d{0,8})$/;
const day=/^20\d\d-(?:0[1-9]|1[012])-(?:0[1-9]|[12]\d|3[01])$/;
const build=/^\d{1,3}(?:\.\d{1,4}){1,3}$/;
const ruleId=/^20\d{2}\.\d{2}\.\d{2}-\d{1,4}$/;
const eventId=/^[a-f0-9]{20}$/;
const width={
  A01:4,A02:5,A03:3,A04:3,A05:3,A09:4,A10:4,A11:3,A13:3,A14:2,
  B01:1,B02:2,B03:1,B04:1,B05:1,B06:1,B07:1,B08:2,B09:2,
  B10:1,B11:1,B12:1,B13:3,B14:3,B15:2,B16:3,B17:2,B18:2,B19:3,B20:4,
  C01:3,C02:4,C03:4,C04:4,C05:3,C06:3,C07:5,C08:5,C09:4,C10:3,C11:2,C12:2,
  D01:2,D02:3,D03:2,D04:4,D05:3,D06:3,D07:3,D10:3,
  E01:7,E02:8,E03:7,E10:8,E11:7
};
const basic=(code,scope)=>publicScope(code,scope).split('/').slice(0,width[code]||0).join('/');
const limited=code=>equipment(code)||['C11','C12','E10'].includes(code);
function usable(code,scope) {
  if(!Object.hasOwn(width,code)||kindOf(code)!=='board'||!scope||scope.length>110)return false;
  const parts=scope.split('/');
  return parts.length===width[code]&&parts.every((value,index)=>{
    if(code[0]==='A'&&code!=='A14'&&index===2)return eventId.test(value);
    if(code[0]==='E'&&index===1)return build.test(value);
    if(code==='A14'||index===0&&/^(B0[1-9]|B1[6-9]|B20|C0[1-4]|C1[012]|D\d\d)$/.test(code))
      return day.test(value)&&Number.isFinite(Date.parse(value))&&new Date(value).toISOString().startsWith(value);
    return decimal.test(value);
  });
}
export function proposal(region,item,include=false) {
  const {code,rule,cohort,summary}=item;
  const scope=basic(code,cohort);
  if(!usable(code,scope)||!ruleId.test(rule)||!['jp','cn','global'].includes(region))return null;
  const deal={region,code,rule,scope};
  if(include&&Number.isFinite(summary.value))deal.score=Number(summary.value.toFixed(9));
  return deal;
}
export function parseTemplate(hash) {
  if(!hash.startsWith('#mine?')||hash.length>320)return null;
  const q=new URLSearchParams(hash.slice(6));
  const {region,code,rule,scope,score}=Object.fromEntries(q);
  for(const k of q.keys())if(!['region','code','rule','scope','score'].includes(k)||q.getAll(k).length!==1)return null;
  if(!['cn','global','jp'].includes(region)||!codes.includes(code)||!ruleId.test(rule)||!usable(code,scope))return null;
  if(score!==undefined&&(!/^(0|[1-9]\d{0,11})(\.\d{1,9})?$/.test(score)||!Number.isFinite(Number(score))))return null;
  return {region,code,rule,scope,...(score!==undefined?{score:Number(score)}:{})};
}

function describe(data,tpl){
  const {lang}=data,tr=s=>t(lang,s),{region,code,scope,rule,score}=tpl;
  const bits=scope.split('/');
  let text;
  if(code==='E10'){
    const [hero,patch,lv,rank,star,grade,stage,difficulty]=bits;
    const row=data.encounters?.stage?.[stage];
    text=[(data.labels?.[hero]||'#'+hero)+' Lv.'+lv,'v'+patch,
      tr('突破 |突破 |突破 ')+rank,star+'★',tr('阶段 |階段 |段階 ')+grade,
      row?.[lang==='ja-JP'?2:lang==='zh-TW'?1:0]||'#'+stage,tr('难度 |難度 |難易度 ')+difficulty].join(' · ');
  }else text=scopeText(data,code,scope);
  const out=[regionText(lang,region),label(lang,code),text,tr('规则 |規則 |ルール ')+rule];
  if(score!==undefined)out.push(tr('分享者标注 |分享者標註 |共有者の入力 ')+scoreText(lang,code,score,scope));
  return out.join(' · ');
}

export function difference(lang,code,value,scope){
  if(adjusted.has(code)||code==='A10'||code==='E02')
    return number(lang,value*(code==='E02'?1:100))+t(lang,' 个百分点| 個百分點| ポイント');
  if(code==='E01')return changeText(lang,scope.split('/')[6],value).replace(/^\+/,'');
  return scoreText(lang,code,value,scope);
}

export function compareTerms(left,right,lang) {
  const words=s=>t(lang,s);
  const diffs=[];
  if(left.region!==right.region)diffs.push(words('服务器不同|伺服器不同|サーバーが異なります'));
  if(left.rule!==right.rule)diffs.push(words('规则版本不同|規則版本不同|ルールの版が異なります'));
  if(left.code!==right.code){
    const pair=[left.code[0],right.code[0]].sort().join('');
    diffs.push(words(pair==='BC'?'捕捉与孵化的获取条件不同|捕捉與孵化的取得條件不同|捕獲と孵化は入手条件が異なります':
      pair==='AA'?'首次出金、平均间隔和命中率的口径不同|首次出金、平均間隔和命中率的口徑不同|初回・平均間隔・確率は別指標です':
      '比较项目不同|比較項目不同|比較項目が異なります'));
    return diffs;
  }
  const l=left.scope.split('/'),r=right.scope.split('/');
  const titles={
    A:['卡池类型|卡池類型|ガチャ種別','卡池|卡池|ガチャ','池期|池期|開催期間',
      left.code==='A09'?'十连次数|十連次數|10連の回数':'继承抽数|繼承抽數|引継ぎ回数','目标|目標|対象'],
    E:['角色|角色|キャラ','版本|版本|バージョン','等级|等級|レベル','突破','星级|星級|星数','阶段|階段|段階',
       left.code==='E10'?'副本|副本|ステージ':left.code==='E02'?'技能|技能|スキル':'属性|屬性|能力',
       left.code==='E10'?'难度|難度|難易度':'技能上限|技能上限|上限'],
    D:['日期|日期|日付','箱型|箱型|箱の種類',left.code==='D02'?'目标|目標|対象':'数量|數量|個数','批次|批次|回数']
  };
  const keys=titles[left.code[0]]||[];
  if(left.code==='A14')keys.splice(0,2,'开始日期|開始日期|開始日','结束日期|結束日期|終了日');
  if(left.code[0]==='C')keys.push(day.test(l[0])?'日期|日期|日付':'物种|物種|種類',
    ['C11','C12'].includes(left.code)?'蛋数|蛋數|卵の数':'原蛋|原蛋|卵','词缀|詞綴|特性',
    left.code==='C09'?'工种|工種|仕事':/C0[23]/.test(left.code)?'目标|目標|対象':'形态|形態|すがた','词条数|詞條數|特性数');
  if(left.code[0]==='B'){
    const names={'B02':'地图|地圖|エリア','B19':'地图|地圖|エリア','B20':'地图|地圖|エリア','B15':'工种|工種|仕事',
      'B09':'物种|物種|種類','B16':'物种|物種|種類'};
    keys.push(day.test(l[0])?'日期|日期|日付':'物种|物種|種類',
      names[left.code]||(day.test(l[0])?'样本数|樣本數|件数':'形态|形態|すがた'),
      ['B19','B20'].includes(left.code)?'首轮星彩|首輪星彩|初回星彩':'词条数|詞條數|特性数',
      '观察时长|觀察時長|観測時間');
  }
  l.forEach((a,i)=>{if(a!==r[i])diffs.push(words(keys[i]||'比较条件|比較條件|比較条件'));});
  return diffs;
}

// Render with the existing daisyUI collapses, fieldsets, selectors and
// status announcements. The checkbox only controls this specific link.
export function compareBox(mount,data,row,items) {
  const tr=s=>t(data.lang,s), base=proposal(data.region,row);
  if(!base)return;
  const {body,item}=section(mount,tr('比较两张成绩卡或分享条件|比較兩張成績卡或分享條件|記録の比較・条件の共有'));
  item.dataset.compareCards='';
  body.append(node('p','font-semibold',label(data.lang,row.code)),node('p','text-sm',requirement(data.lang,row.code)));
  const field=node('label','du-fieldset w-full min-w-0'),list=node('select','du-select w-full max-w-full truncate');
  field.append(node('span','du-fieldset-legend',tr('与本页另一条记录对照|與本頁另一筆紀錄對照|このページの別の記録と比較')),list);
  const compare=node('div','space-y-2 text-sm');
  compare.setAttribute('role','status');
  list.append(new Option(tr('选择一项对照|選擇一項對照|比較対象を選択'),''));list.dataset.compareWith='';
  for (const [idx,other] of items.entries()) {
    if(other===row||!proposal(data.region,other))continue;
    const title=label(data.lang,other.code)+' · '+scopeText(data,other.code,other.cohort);
    const option=new Option(title,idx);option.title=title;list.append(option);
  }
  list.onchange=()=>{
    compare.replaceChildren();if(!list.value)return;
    const other=items[Number(list.value)],peer=proposal(data.region,other);
    const diff=compareTerms(base,peer,data.lang);
    if(!diff.length&&row.cohort!==other.cohort)diff.push(tr('装备、搭档、蛋种组合或战斗条件不同|裝備、搭檔、蛋種組合或戰鬥條件不同|装備・パートナー・卵・戦闘条件が異なります'));
    if(row.summary.reference&&other.summary.reference&&row.summary.reference!==other.summary.reference)
      diff.push(tr('资料版本不同|資料版本不同|参照データの版が異なります'));
    if(diff.length)compare.append(node('p','font-medium',tr('条件不一致，以下项目只并排查看|條件不一致，以下項目只並排查看|条件が異なるため記録のみ表示')+' · '+diff.join(' · ')));
    const lines=node('ul','du-list');
    for (const r of [row,other]){
      const copy=node('div','du-list-col-grow min-w-0 break-words');
      copy.append(node('strong','block',label(data.lang,r.code)),node('span','block',scopeText(data,r.code,r.cohort)),
        node('span','tabular-nums',scoreText(data.lang,r.code,r.summary.value,r.cohort)));
      const entry=node('li','du-list-row');entry.append(copy);lines.append(entry);
    }
    compare.append(lines);
  };
  if(list.options.length>1)body.append(field,compare);
  body.append(node('div','du-divider',tr('分享试算条件|分享試算條件|条件の共有')));
  const checkbox=node('input','ui-checkbox');checkbox.type='checkbox';checkbox.dataset.shareValue='';
  const opt=node('label','label flex items-center gap-2');
  opt.append(checkbox,document.createTextNode(tr(adjusted.has(row.code)?
    '附上排名用的区间下限|附上排名用的區間下限|順位判定に使う区間下限も共有':
    '附上我的成绩|附上我的成績|自分の記録も共有')));
  const preview=node('p','text-sm break-words'),note=node('p','text-sm');
  const addr=node('input','du-input w-full');addr.readOnly=true;addr.dataset.compareLink='';
  const url=node('label','du-fieldset w-full min-w-0');
  url.append(node('span','du-fieldset-legend',tr('试算链接|試算連結|比較リンク')),addr);
  const update=()=>{
    const tpl=proposal(data.region,row,checkbox.checked);
    preview.textContent=describe(data,tpl);note.textContent='';
    const share=new URL('/rank',location.origin);
    share.search=new URLSearchParams({region:data.region,lang:data.lang,code:row.code}).toString();
    const args=new URLSearchParams(tpl);
    if(tpl.score!==undefined)args.set('score',String(tpl.score.toFixed(9)).replace(/\.?0+$/,''));
    share.hash='mine?'+args;
    addr.value=share.href;
  };
  checkbox.onchange=update;update();
  const copy=action(tr('复制试算链接|複製試算連結|比較リンクをコピー'),async()=>{
    try{await navigator.clipboard.writeText(addr.value);note.textContent=tr('已复制|已複製|コピーしました');}
    catch {addr.focus();addr.select();note.textContent=tr('已选中链接，可手动复制。|已選取連結，可手動複製。|選択したリンクをコピーしてください。');}
  });
  note.setAttribute('role','status');
  body.append(opt,preview,node('p','text-sm',tr('对方可见上面的条件，无法读取你的账号或其他记录。|對方可見上面的條件，無法讀取你的帳號或其他紀錄。|上の条件だけが共有され、アカウントと他の記録は共有されません。')),url,copy,note);
}


// The receiver explicitly resumes their own session. Only an optional board
// code and page number can be requested. Never query the sender by ID.
export function receiveTemplate(root,data) {
  if(!location.hash.startsWith('#mine?'))return;
  const tpl=parseTemplate(location.hash);
  const mine=root.querySelector('[data-mine]');
  const tr=s=>t(data.lang,s);
  window.history.replaceState(window.history.state,'',location.pathname+location.search+'#mine');
  const entry=node('div','space-y-2');entry.dataset.invitation='';
  mine.querySelector('h2').after(entry);
  requestAnimationFrame(()=>{if(entry.isConnected)mine.scrollIntoView({block:'start'});});
  if(!tpl){
    entry.append(node('p','du-alert du-alert-warning',tr('试算条件无效，请重新复制链接。|試算條件無效，請重新複製連結。|無効な条件です。リンクをコピーし直してください。')));
    return;
  }
  const title=node('strong','block',tr('用我的数据按相同条件试算|用我的資料按相同條件試算|自分の記録で同じ条件を比較'));
  const note=node('p','text-sm',tr('对方分享的条件仅供参考。使用自己的查榜码读取记录，试算不改变榜单。|對方分享的條件僅供參考。使用自己的查榜碼讀取紀錄，試算不改變榜單。|この条件は参考情報です。自分の照会コードで記録を読み込みます。順位には影響しません。'));
  entry.append(title,note);
  const preview=node('p','break-words',describe(data,tpl)),result=node('div','space-y-2');
  result.setAttribute('role','status');entry.append(preview,result);
  return (view,lookup,open)=>{
    result.replaceChildren();
    if(!view){
      preview.textContent=describe({lang:data.lang,pools:data.pools},tpl);
      return;
    }
    preview.textContent=describe(data,tpl);
    const start=()=>{
      result.replaceChildren();
      if(view.region!==tpl.region){
        result.append(node('p','text-sm',tr('服务器不同。请使用同服的成绩。|伺服器不同。請使用同服的成績。|同じサーバーの記録を読み込んでください。')));
        return;
      }
      const changed=view.rule!==tpl.rule;
      const compare=async(records,offset=0,more=false)=>{
        const status=node('div','space-y-2');result.replaceChildren(status);
        const run=async()=>{
          status.textContent=tr('正在读取自己的记录…|正在讀取自己的紀錄…|自分の記録を読込中…');
          try{
            const page=await lookup(tpl.code,offset);
            if(!status.isConnected)return;
            if(!page||page.rule!==view.rule||page.region!==view.region||page.form!==view.form)throw Error();
            compare(page.items,offset+80,page.more);
          }catch {if(status.isConnected)status.textContent=tr('请刷新自己的成绩后再试。|請重新整理自己的成績後再試。|自分の記録を更新してください。');}
        };
        const active={...tpl,rule:view.rule};
        const options=records.map(row=>({row,p:proposal(view.region,row)}))
          .filter(x=>x.p&&x.row.code===tpl.code).map(x=>({...x,diff:compareTerms(active,x.p,data.lang)}));
        options.sort((a,b)=>a.diff.length-b.diff.length);
        if(!options.length)status.append(node('p','text-sm',tr('这页没有对应记录。|此頁沒有對應紀錄。|このページに該当記録はありません。')));
        for(const {row,p,diff} of options.slice(0,3)){
          const group=node('div','space-y-2'),match=!diff.length;
          group.append(node('strong','block',match?tr('公开条件相同|公開條件相同|公開条件が一致'):
            tr('条件不同，不能直接比较|條件不同，不能直接比較|条件が異なるため直接比較できません')+' · '+diff.join(' · ')));
          const score=scoreText(data.lang,row.code,row.summary.value,row.cohort);
          group.append(node('p','text-sm',describe(data,p)),
            node('p','tabular-nums',tr('我的成绩 |我的成績 |自分の記録 ')+score));
          if(match&&limited(tpl.code)){
            group.append(node('p','text-sm',tr('未分享完整配装、蛋种或战斗条件，不计算差值。|未分享完整配裝、蛋種或戰鬥條件，不計算差值。|装備・卵・戦闘条件の詳細は非共有のため差分は計算しません。')));
          } else if(match&&!changed&&tpl.score!==undefined&&!['B13','C07'].includes(tpl.code)){
            const delta=Number(row.summary.value.toFixed(9))-tpl.score;
            const sign=delta>0?'+':delta<0?'−':'';
            const amount=difference(data.lang,tpl.code,Math.abs(delta),row.cohort);
            const better=low.has(tpl.code)?tr('越低越好|越低越好|低いほど上位'):tr('越高越好|越高越好|高いほど上位');
            group.append(node('p','text-sm',tr('我的成绩减去对方标注 |我的成績減去對方標註 |自分の値から相手の申告値を引いた差 ')+sign+amount+' · '+better));
          }
          const index=view.items.indexOf(row);
          if(index!==-1)group.append(action(tr('查看这条记录|查看這筆紀錄|この記録を見る'),()=>open(index)));
          status.append(group);
          if(match)break;
        }
        if((!options.length||options[0].diff.length)&&more)
          status.append(action(tr('查找本项其他记录|尋找本項其他紀錄|この項目の他の記録を確認'),run));
      };
      const same=()=>compare(view.items,0,view.more||view.offset>0||view.items.length>=80);
      if(changed){
        result.append(node('p','text-sm',tr('原规则已更新，旧成绩只读。|原規則已更新，舊成績唯讀。|ルール更新済み。旧記録は閲覧のみです。')),
          action(tr('仅用当前规则看我的成绩|僅用當前規則看我的成績|現在のルールで自分の記録を見る'),same));
      }else same();
    };
    result.append(action(tr('用我的数据试算|用我的資料試算|自分の記録で比較'),start));
  };
}
