import {profilePreview} from './share-canvas.mjs';
import {usage,conditions,explainUsage,eggSteps,stagesSummary} from './usage-view.mjs';
import {regionText,t,axes,displayStat,statLabel,number,pct,grades,formName,affixName,jobName} from './catalog.mjs';
import {node,action,section} from './private-tools.mjs';
import {field,gameLink,figure} from './fitting.mjs';

// Keep acquisition data immutable. Re-evaluating a use never changes the
// actual rolled stats, published ordering or in-game assignment.
export function preference(first,second){
  if(!first.length||first.length!==second.length||![...first,...second].every(Number.isFinite))return 'missing';
  const up=first.some((n,i)=>n>second[i]),down=first.some((n,i)=>n<second[i]);
  return up?(down?'both':'first'):(down?'second':'same');
}
export function metrics(row,use){
  if(use==='battle')return [...row.axes,row.fit?.value];
  if(use==='partner')return [...(row.core?.levels||[null]),row.fit?.value];
  const job=row.jobs.find(x=>x.job===Number(use));
  return job?[job.grade]:[];
}

// A cross-time pair can be inspected side by side but never scored.
export function verdictFor(a,b,use,page,lang){
  const job=!['battle','partner'].includes(use);
  if(!!a.current!==!!b.current||a.form!==b.form||
    (a.current&&(a.level!==b.level||a.patch!==b.patch))||
    (job&&conditions(a,b,use,page,lang).length)||
    (!job&&a.fit?.slots!==b.fit?.slots)||
    (use==='partner'&&!page.partners.length))return 'missing';
  return preference(metrics(a,use),metrics(b,use));
}

export function aptitudes(content,lang,row,ref) {
  const tr=s=>t(lang,s),num=v=>number(lang,v);
  const text=v=>content.append(node('p','text-sm',v));
  const list=node('ul','du-list');
  list.dataset.aptitudes='';
  const total=row.positions?.[0]?.n;
  if(total>1){
    text(tr('逐项对照 |逐項對照 |比較対象 ')+num(total)+
      tr(' 只完整记录，含本只。偶数样本取中间偏低档。| 隻完整記錄，含本隻。偶數樣本取中間偏低級。| 体（この個体を含む）。偶数は中央の低い側を採用。'));
  }
  const primary=[5,1,3,7,230,229],actual=new Map(row.stats||[]);
  row.axes.forEach((grade,i)=>{
    const line=node('li','du-list-row flex flex-wrap gap-2 items-center min-w-0');
    const main=node('div','grow min-w-0');
    main.append(node('strong','text-sm',tr(axes[i])+' · '+grades[grade]));
    const key=primary[i],points=row.values?.[i];
    const brief=[];
    if(actual.has(key))brief.push(tr('当前 |目前 |現在 ')+displayStat(lang,key,actual.get(key)));
    if(points)brief.push(tr('基础与加成 |基礎與加成 |基礎と加算 ')+displayStat(lang,key,points[0])+
      (points[1]<0?' ':' + ')+displayStat(lang,key,points[1]));
    if(row.potential?.[i]!=null)brief.push(tr('资质值 |資質值 |資質値 ')+num(row.potential[i]));
    if(brief.length)main.append(node('p','text-sm',brief.join(' · ')));
    const m=row.positions?.[i];
    if(m&&m.n>1){
      main.append(node('p','text-sm',tr('中位 |中位 |中央値 ')+grades[m.median]+' · '+
        tr('同档 |同級 |同ランク ')+num(m.tied)+' / '+num(m.n)+' ('+pct(lang,m.tied/m.n)+')'));
      main.append(node('p','text-sm',tr('分位 |百分位 |百分位 ')+pct(lang,(m.below+m.tied/2)/m.n)));
    }
    line.append(main);
    if(ref){
      const before=ref.axes[i];
      const hint=grade===before?tr('同档|同級|同じ'):grade>before?tr('更高|較高|高い'):tr('更低|較低|低い');
      line.append(node('span','du-badge du-badge-soft text-sm h-auto whitespace-normal',
        grades[before]+' → '+grades[grade]+' · '+hint));
    }
    list.append(line);
  });
  content.append(list);
  const extra=[...actual].filter(([key])=>!primary.includes(key));
  if(extra.length)text(extra.map(([key,value])=>statLabel(lang,key)+' '+displayStat(lang,key,value)).join(' · '));
}

export function petReview(mount,data,load,save) {
  const {lang}=data,tr=s=>t(lang,s),num=v=>number(lang,v);
  const name=id=>data.labels?.[id]||'#'+id;
  const {item,body}=section(mount,tr('我的奇波 · 捕捉、孵化与当前面板|我的奇波 · 捕捉、孵化與目前面板|自分のキボ・捕獲・孵化と現在'));
  item.dataset.petReview='';
  const status=node('p','text-sm');status.setAttribute('role','status');
  const filters=node('div','flex flex-wrap gap-2 min-w-0'),area=node('div','space-y-3');
  body.append(node('p','text-sm',tr('获取时的记录与当前面板分开。当前面板由你在插件中选取，仅本人可见，不参与排名。|取得時的記錄與目前面板分開。目前面板由你在外掛中選取，僅本人可見，不參與排名。|入手時と現在の記録を区別します。プラグインで選んだ現在の記録は本人専用で、順位には使いません。')),status,filters,area);
  const words=r=>r.current?[tr('当前 |目前 |現在 ')+(r.slot?'B':'A'),r.day,formName(lang,r.form),'Lv.'+r.level,'v'+r.patch].join(' · '):[r.day,tr(r.origin===5?'捕捉|捕捉|捕獲':'孵化|孵化|孵化'),formName(lang,r.form)].join(' · ');
  const busy=tr('正在读取…|正在讀取…|読込中…');
  let ready=false,sequence=0,catalog=[],chosen,first={},pinned,reference;
  const error=tr('读取失败，请刷新成绩后重试。|讀取失敗，請重新整理成績後重試。|記録を更新して再試行してください。');
  const guide=(book,id,title=name(id))=>{
    const a=gameLink(data,book,id,title);a.target='_blank';a.rel='noopener noreferrer';return a;
  };
  const describe=(row,caption,use,ref,meta)=>{
    const card=node('article','du-card bg-card w-full min-w-0');
    const content=node('div','du-card-body gap-2 min-w-0 break-words');
    card.append(content);
    const head=node('div','flex flex-wrap gap-2 items-center');
    head.append(figure(meta.id),node('h3','du-card-title',caption+' · '+name(meta.id)));
    const text=(v,cls='text-sm')=>content.append(node('p',cls,v));
    content.append(head);
    text(words(row));
    if(row.origin===6)eggSteps(content,row,data,guide,meta);
    if(row.current)text(tr('本人选择的现状快照，未用于初始资质比较。|本人選擇的現況快照，未用於初始資質比較。|現在の状態です。初期の素質の集計には含めません。'));
    else if(row.positions?.[0]?.n>1)text(tr('六维平均分位 |六維平均百分位 |素質の平均百分位 ')+pct(lang,row.score/100),'font-bold tabular-nums');
    else text(tr('同条件完整样本不足，仅展示实测档位。|同條件完整樣本不足，僅顯示實測級別。|同じ条件の記録が足りないため実測ランクのみ表示します。'));
    const c=row.comparison;
    if(c)text(tr('相对其他档案最佳的分位 |相對其他檔案最佳的百分位 |他の記録の最高値に対する百分位 ')+pct(lang,(c.below+c.tied/2)/c.n)+
      tr(' · 对照其他 | · 對照其他 | ・他の ')+num(c.n)+
      tr(' 个档案各自最佳，平分折半| 個檔案各自最佳，同分折半| 件の最高値と比較し、同点は半分'));
    else if(!row.current)text(tr('其他同组记录不足，暂不显示分位|其他同組紀錄不足，暫不顯示分位|同条件の記録不足のため百分位は未表示'));
    for(const key of ['rainbow',use]){
      const value=row.uses?.[key];
      if(!value)continue;
      const label=tr(key==='rainbow'?'彩色词条数量|彩色詞條數量|虹特性数':key==='battle'?'词条适配|詞條適配|特性の適合':
        key==='partner'?'同形态核心资质|同形態核心資質|同じ姿の推奨素質':'所选工种资质|所選工種資質|選択した作業適性');
      const ahead=value.n-value.below-value.tied;
      text(label+' · '+tr('以本只参评 |以本隻參評 |この個体なら ')+(value.tied?tr('并列 |並列 |同順位 '):'')+
        num(ahead+1)+' / '+num(value.n+1)+tr(' · 每个其他档案取同组最佳| · 每個其他檔案取同組最佳| ・他の各記録は同条件で最高の1件'));
    }
    aptitudes(content,lang,row,ref);

    const rainbow=row.genes.filter(id=>meta.guidance?.rainbow?.includes(id)&&!meta.guidance?.innate?.includes(id));
    if(rainbow.length>1)text(tr('彩色词条 · |彩色詞條 · |虹特性 · ')+rainbow.map(name).join('、'));
    else if(row.factor>0||rainbow.length)text(tr('彩色词条 · |彩色詞條 · |虹特性 · ')+name(rainbow[0]||row.factor));
    else if(row.factor<0)text(tr('彩色词条未读取|彩色詞條未讀取|虹特性未確認'));
    else text(tr('未出现彩色词条|未出現彩色詞條|虹特性なし'));
    const links=(ids,book='factor')=>{
      const nav=node('div','flex flex-wrap gap-2');
      for(const id of ids)nav.append(guide(book,id));
      if(ids.length)content.append(nav);
    };
    if(use==='battle'||use==='partner'){
      if(use==='partner'){
        if(meta.partners.length){
          text(tr('有配队记录的角色|有配隊紀錄的角色|編成例のあるキャラ'));
          links(meta.partners,'hero');
        }else text(tr('暂无同种配队依据，无法判断搭档协同。|暫無同種配隊依據，無法判斷搭檔協同。|編成例がないため連携の評価はできません。'));
      }
      if(row.core)text(tr('推荐维度 · |推薦維度 · |推奨能力 · ')+row.core.preferred.map(k=>tr(axes[k])).join(' / ')+
        (row.core.n>1?' · '+tr('同形态 |同形態 |同形態 ')+num(row.core.n)+tr(' 只 · 平均分位 | 隻 · 平均百分位 | 体・平均百分位 ')+pct(lang,row.core.value/100):''));
      if(row.fit){
        text(tr('词条适配 |詞條適配 |特性の適合 ')+num(row.fit.value)+' / 100');
        text(tr('可替换槽位 |可替換槽位 |交換枠 ')+num(row.fit.slots)+
          tr(' · 同系列只计最高档一次，固定因子不计。| · 同系列只計最高級一次，固定因子不計。| ・同系列は最高段階を1回だけ評価。固定因子は対象外。'));
        for (const [key,s] of [['matched','推荐|推薦|推奨'],['penalty','有负面效果|有負面效果|マイナス効果'],['other','未列入推荐|未列入推薦|推奨外']]){
          if(row.fit[key].length)text(tr(s)+' · '+row.fit[key].map(name).join('、'));
        }
      }else text(tr('缺少可用槽位或推荐依据，适配分暂缺。|缺少可用槽位或推薦依據，適配分暫缺。|枠数または推奨情報が未確認です。'));
    }else{
      const work=row.jobs.find(x=>String(x.job)===use);
      text(jobName(lang,use)+' · '+(work?num(work.grade):tr('未读取|未讀取|未確認')));
      if(work?.matched.length)text(tr('匹配工种的天赋 · |符合工種的天賦 · |対応する才能 · ')+work.matched.map(name).join('、'));
    }
    for(const j of row.jobs)if(String(j.job)!==use)text(jobName(lang,j.job)+' · '+num(j.grade));
    if(row.traits.length&&['partner','battle'].includes(use))text(tr('家园天赋 · |家園天賦 · |ホーム特性 · ')+row.traits.map(name).join('、'));
    explainUsage(content,row,use,data,meta,guide);
    text(tr(row.current?'蓝源日报 · 当前面板 · |藍源日報 · 目前面板 · |現在のパネル · ':'蓝源日报 · 初始资质 · |藍源日報 · 初始資質 · |入手時の素質 · ')+(meta.reference||'—'));
    return card;
  };

  function show(page){
    area.replaceChildren();
    const acquired=page.items;
    const roster=page.current||[];
    page={...page,items:[...acquired,...roster]};
    if(!page.items.length){status.textContent=tr('暂无可逐只核对的资料|暫無可逐隻核對的資料|個体記録がありません');return;}
    const summary=catalog.find(x=>x.id===page.id);
    status.textContent=name(page.id)+' · '+tr('可逐只核对 |可逐隻核對 |個体記録 ')+num(summary.observed)+' / '+num(summary.total);
    if(roster.length)status.textContent+=' · '+tr('当前面板 |目前面板 |現在の記録 ')+num(roster.length);
    const toolbar=node('div','flex flex-wrap gap-2');
    const picks=node('div','flex flex-wrap gap-2');
    const left=field(picks,tr('甲 · 选择记录|甲 · 選擇紀錄|A・記録を選択'),'petA');
    const right=field(picks,tr('乙 · 对照记录|乙 · 對照紀錄|B・比較する記録'),'petB');
    const mode=field(picks,tr('查看用途|查看用途|用途'),'petUse');
    const report=node('div','space-y-3');
    stagesSummary(area,page,lang);
    area.append(toolbar,picks,report);
    const draw=()=>{
      report.replaceChildren();
      const a=left.value==='fixed'?pinned:page.items[Number(left.value)];
      const b=right.value===''?null:page.items[Number(right.value)];
      const use=mode.value;
      if(!a)return;
      const verdicts={first:'甲在上述条件下占优|甲在上述條件下占優|この条件ではAが優位',
        second:'乙在上述条件下占优|乙在上述條件下占優|この条件ではBが優位',
        both:'各有用途，建议都保留|各有用途，建議都保留|それぞれに長所があります',
        missing:'条件不全，暂不判优|條件不全，暫不判優|条件が足りないため判定できません',
        same:'已核指标相同|已核指標相同|確認済みの値は同じです'};
      const hint=tr(use==='battle'?'比较六维与词条适配。|比較六維與詞條適配。|素質6項目と特性の相性を比較。':
        use==='partner'?'比较推荐维度与适配，需有同种配队实例。|比較推薦維度與適配，需有同種配隊實例。|推奨能力と特性を比較。編成例が必要です。':
        '先核岗位，再比所选时点的资质和天赋。|先核崗位，再比所選時點的資質和天賦。|配置先を確認してから、選択時点の適性と才能を比較。');
      report.append(node('p','text-sm',hint));
      if(b){
        const equal=a===b||left.value==='fixed'&&pinned===b;
        const differences=conditions(a,b,use,page,lang);
        if(differences.length)report.append(node('p','text-sm',tr('需分开看 · |需分開看 · |条件の違い · ')+differences.join(' · ')));
        const verdict=verdictFor(a,b,use,page,lang);
        report.append(node('strong','block',equal?tr('请选择另一条记录|請選擇另一筆紀錄|別の記録を選んでください'):tr(verdicts[verdict])));
        if(a.current||b.current)
          report.append(node('p','text-sm',tr('可逐项看差异，未核定为同一个体，不推算成长幅度。|可逐項看差異，未核定為同一個體，不推算成長幅度。|同一個体とは限りません。項目ごとの差を表示し、成長量は推定しません。')));
        else if(a.origin!==b.origin||a.egg!==b.egg||a.affix!==b.affix)
          report.append(node('p','text-sm',tr('来源、原蛋或词缀不同。可以比较资质，不能用分位比较运气。|來源、原蛋或詞綴不同。可比較資質，不可用分位比較運氣。|入手方法・卵・特性が異なるため、素質のみ比較します。')));
        report.append(node('p','text-sm',tr('乙的箭头表示从甲到乙的实际档位，只比较高低。|乙的箭頭表示從甲到乙的實際級別，只比較高低。|Bの矢印はAからBへのランクの順序です。')));
      }
      if(b){
        const compare=node('ul','du-list bg-card rounded-box');
        const addLine=(label,metric,available=true)=>{
          const verdict=available?verdictFor(a,b,metric,page,lang):'missing';
          const line=node('li','du-list-row text-sm');
          const conclusion={first:'甲占优|甲占優|Aが優位',second:'乙占优|乙占優|Bが優位',same:'相同|相同|同じ',both:'各有用途|各有用途|それぞれに長所',missing:'资料不全|資料不全|未確認'};
          line.append(node('span','du-list-col-grow',label),node('strong','text-end',tr(conclusion[verdict])));
          compare.append(line);
        };
        addLine(tr('战斗|戰鬥|戦闘'),'battle');
        addLine(tr('配队|配隊|編成'),'partner',page.partners.length>0);
        for(const job of new Set([...a.jobs,...b.jobs].map(j=>j.job)))addLine(jobName(lang,job),String(job));
        report.append(compare);
        if(a!==b){
          const preview=section(report,tr('甲乙对照卡|甲乙對照卡|A・Bの比較カード'));
          preview.item.dataset.petPair='';
          const card=node('article','du-card bg-card w-full max-w-md min-w-0 wrap-anywhere overflow-hidden');
          const content=node('div','du-card-body gap-2 min-w-0 px-3 sm:px-5');
          const head=node('div','flex flex-wrap items-center gap-2');
          const modeName=mode.selectedOptions[0]?.textContent;
          head.append(figure(page.id),node('h3','du-card-title',name(page.id)+' · '+modeName));
          const leftName=tr('甲|甲|A'),rightName=tr('乙|乙|B');
          content.append(head,node('p','text-sm',leftName+' · '+words(a)),node('p','text-sm',rightName+' · '+words(b)));
          const diff=conditions(a,b,use,page,lang);
          if(diff.length)content.append(node('p','text-sm',tr('条件差异 · |條件差異 · |条件の違い · ')+diff.join(' · ')));
          content.append(node('strong','',tr(verdicts[verdictFor(a,b,use,page,lang)])),node('p','text-sm',hint));
          const lines=node('ul','du-list min-w-0');
          const add=(label,x,y)=>{
            const line=node('li','du-list-row flex flex-wrap gap-2 items-center min-w-0');
            const title=node('strong','text-sm grow',label);
            const pair=node('span','tabular-nums text-sm min-w-0',x+' → '+y);
            line.append(title,pair);lines.append(line);
          };
          for(let i=0;i<6;i++)add(tr(axes[i]),grades[a.axes[i]]||'—',grades[b.axes[i]]||'—');
          const matching=['battle','partner'].includes(use);
          const read=row=>row.jobs.find(job=>String(job.job)===use);
          if(matching){
            const score=row=>row.fit?num(row.fit.value)+' / 100':'—';
            add(tr('词条适配|詞條適配|特性の適合'),score(a),score(b));
          }else add(jobName(lang,use),read(a)?.grade??'—',read(b)?.grade??'—');
          content.append(lines);
          for(const [which,row] of [[leftName,a],[rightName,b]]){
            const note=(title,values)=>{
              if(values?.length)content.append(node('p','text-sm',which+' · '+tr(title)+' · '+values.map(name).join('、')));
            };
            if(matching){
              note('推荐词条|推薦詞條|推奨特性',row.fit?.matched);
              note('同系列未加分|同系列未加分|同系列のため加点なし',row.fit?.overlap);
              note('负向词条|負向詞條|マイナス特性',row.fit?.penalty);
              if(use==='partner')note('协同词条|協同詞條|連携特性',usage(row,use,page.guidance).team);
            }else note('匹配岗位|符合崗位|作業に適合',read(row)?.matched);
          }
          content.append(node('p','text-sm',tr('按甲 → 乙逐项对照，不代表成长或概率。|按甲 → 乙逐項對照，不代表成長或機率。|A → Bの比較。成長や確率は表しません。')),
            node('p','text-sm','蓝源日报 · '+regionText(lang,data.region)+tr(' · 资料版本 | · 資料版本 | ・資料版 ')+(page.reference||'—')));
          card.append(content);
          const tools=node('div','flex flex-wrap gap-2'),line=node('p','text-sm');
          line.setAttribute('role','status');
          for(const ext of ['png','html'])tools.append(action(tr('保存对照 |儲存對照 |比較を保存 ')+ext.toUpperCase(),async()=>{
            try{
              await save(card,ext);
              line.textContent=tr('已生成文件。|已產生檔案。|生成しました。');
            }catch{line.textContent=error;}
          }));
          preview.body.append(card,tools,line);
        }
      }
      const columns=node('div','grid grid-cols-1 xl:grid-cols-2 gap-3 min-w-0');
      for(const [row,caption] of [[a,tr('甲|甲|A')],[b,tr('乙|乙|B')]]){
        if(!row)continue;
        const column=node('div','space-y-2 min-w-0');
        const card=describe(row,caption,use,row===b?a:null,page);
        const sheet=profilePreview(data,{...row,species:page.id});
        if(sheet)column.append(sheet.host);
        const actions=node('div','flex flex-wrap gap-2'),notice=node('p','text-sm');
        notice.setAttribute('role','status');
        for(const ext of ['png','html'])actions.append(action(tr('保存 |儲存 |保存 ')+ext.toUpperCase(),async()=>{
          try{
            await save(sheet?.current()||card,ext);
            notice.textContent=tr('已生成文件。|已產生檔案。|生成しました。');
          }catch{notice.textContent=error;}
        }));
        if(row.origin===6){
          for(const current of roster.filter(x=>x.form===row.form&&b!==x)){
            actions.append(action(tr('对照当前 |對照目前 |現在と比較 ')+(current.slot?'B':'A'),()=>{
              if(row!==a)left.value=right.value;
              right.value=String(page.items.indexOf(current));select();right.focus();
            }));
          }
        }
        column.append(card,actions,notice);columns.append(column);
      }
      report.append(columns);
      if(a.current&&(!b||b.current))return;
      const genes=[...new Set([...(a.current?[]:a.genes||[]),...(b?.current?[]:b?.genes||[])])];
      report.append(node('p','text-sm',tr('有因子明细 |有因子明細 |因子の内訳あり ')+
        num(first[0]||0)+' / '+num(summary.observed)+tr(' · 未计入比例的缺读数 | · 未計入比例的缺讀數 | ・割合から除外した未確認数 ')+
        num(summary.observed-(first[0]||0))));
      if(genes.length&&first[0]){
        const find=node('div','space-y-2');
        const pick=field(find,tr('同种因子出现情况|同種因子出現情況|同じ種類の因子の内訳'),'petGene');
        const line=node('p','text-sm');
        for(const id of genes)pick.append(new Option(name(id),id));
        pick.onchange=()=>{
          const matches=acquired.filter(v=>v.genes.includes(Number(pick.value)));
          const overlap=new Set(matches.flatMap(v=>v.genes).filter(id=>id!==Number(pick.value)));
          line.textContent=tr('我的同种记录 · |我的同種紀錄 · |同種の自分の記録 · ')+
            num(first[pick.value]||0)+' / '+num(first[0])+' · '+pct(lang,(first[pick.value]||0)/first[0])+
            (overlap.size?tr(' · 本页同时出现 | · 本頁同時出現 | ・このページの組み合わせ ')+[...overlap].map(name).join('、'):'');
        };
        pick.onchange();find.append(line);report.append(find);
      }
      report.append(guide('kibo',page.id,tr('查看同种奇波图鉴|查看同種奇波圖鑑|キボ図鑑を見る')));
    };

    const label=(v,i)=>v.current?words(v):(page.offset+i+1)+' · '+words(v);
    if(pinned&&Math.floor(pinned.position/24)!==page.offset/24)
      left.append(new Option(tr('已选 |已選 |選択済み ')+(pinned.position+1)+' · '+words(pinned),'fixed'));
    right.append(new Option(tr('单只查看|查看單隻|単体表示'),''));
    page.items.forEach((v,i)=>{
      left.append(new Option(label(v,i),i));right.append(new Option(label(v,i),i));
    });
    if(left.value==='fixed')right.value='0';
    else{
      if(pinned)left.value=String(pinned.position-page.offset);
      if(page.items.length>1)right.value=left.value==='0'?'1':'0';
    }
    mode.append(new Option(tr('战斗|戰鬥|戦闘'),'battle'),new Option(tr('配队|配隊|編成'),'partner'));
    const jobs=new Set([...page.items,...(pinned?[pinned]:[])].flatMap(r=>r.jobs).map(j=>j.job));
    for(const job of [...jobs].sort((a,b)=>a-b))mode.append(new Option(jobName(lang,job),job));
    if([...mode.options].some(o=>o.value===lastMode))mode.value=lastMode;
    mode.onchange=()=>{lastMode=mode.value;draw();};
    const select=()=>{
      for(const option of right.options)option.disabled=option.value===left.value;
      if(left.value===right.value)right.value=page.items.length>1?(left.value==='0'?'1':'0'):'';
      draw();
    };
    left.onchange=select;right.onchange=draw;
    const move=to=>{
      if(left.value!=='fixed'){
        const chosen=page.items[Number(left.value)];
        const ids=[...chosen.genes,...chosen.traits];
        pinned=chosen.current?null:{...chosen,position:page.offset+Number(left.value),
          notes:Object.fromEntries(ids.filter(id=>page.guidance?.notes[id]).map(id=>[id,page.guidance.notes[id]]))};
      }
      read(to);
    };
    if(page.offset||page.more){
      toolbar.append(node('p','text-sm w-full',tr('翻页时保留甲，方便对照其他页。|翻頁時保留甲，方便對照其他頁。|移動後もAを保持します。')));
      if(page.offset)toolbar.append(action(tr('上一页|上一頁|前へ'),()=>move(page.offset-24)));
      if(page.more)toolbar.append(action(tr('下一页|下一頁|次へ'),()=>move(page.offset+24)));
    }
    select();
  }
  let lastMode='battle';
  const failed=()=>{ready=false;chosen=null;filters.replaceChildren();area.replaceChildren();
    status.textContent=error;};
  const read=async(offset=0)=>{
    const id=Number(chosen.value),version=++sequence;
    area.replaceChildren();status.textContent=busy;
    try{
      const page=await load({id,offset});
      if(version!==sequence||!body.isConnected)return;
      if(!offset){first=page.frequencies;reference=page.reference;}
      else if(reference!==page.reference)throw new Error(error);
      if(pinned&&pinned.notes&&page.guidance)Object.assign(page.guidance.notes,pinned.notes);
      show(page);
    }catch{if(version===sequence)failed();}
  };
  // A character's linked snapshot is not a capture or a standalone A/B slot.
  // Look up only the species, through the existing owner-authorized reader.
  let requested=0;
  const chooseSpecies=id=>{
    requested=0;
    if(!catalog.some(v=>v.id===id&&(v.observed||v.current))){
      ++sequence;
      chosen.querySelector('option[value=""]')?.remove();
      const empty=new Option(name(id)+' · '+tr('暂无记录|暫無紀錄|記録なし'),'');
      empty.disabled=true;chosen.prepend(empty);chosen.value='';
      area.replaceChildren();
      status.textContent=name(id)+' · '+tr('暂无同种获取记录或独立面板。|暫無同種取得紀錄或獨立面板。|同種の入手記録や個別のパネルはありません。');
    }else if(Number(chosen.value)!==id){
      chosen.value=String(id);
      chosen.onchange();
    }
  };
  const open=async()=>{
    if(!item.open||ready)return;
    ready=true;status.textContent=busy;
    try{
      const page=await load({});
      if(!body.isConnected)return;
      catalog=page.species;
      if(!catalog.some(v=>v.observed||v.current)){
        status.textContent=tr('尚无包含完整六维的捕捉或孵化记录。|尚無包含完整六維的捕捉或孵化紀錄。|素質6項目を確認できた捕獲・孵化記録はまだありません。');return;
      }
      chosen=field(filters,tr('奇波 · 可对照数 / 获取数|奇波 · 可比較數 / 取得數|キボ・比較可能数 / 入手数'),'petSpecies');
      for(const v of catalog){
        const o=new Option(name(v.id)+' · '+num(v.observed)+' / '+num(v.total),v.id);
        if(v.current)o.text+=' · '+tr('面板 |面板 |現在 ')+v.current;
        o.disabled=!v.observed&&!v.current;chosen.append(o);
      }
      chosen.selectedIndex=-1;
      chosen.onchange=()=>{
        chosen.querySelector('option[value=""]')?.remove();
        pinned=null;lastMode='battle';read();
      };
      chooseSpecies(requested||catalog.find(v=>v.observed||v.current).id);
    }catch{failed();}
  };
  item.addEventListener('toggle',open);
  item.addEventListener('review-species',({detail:id})=>{
    if(!Number.isSafeInteger(id)||id<=0)return;
    item.open=true;
    item.querySelector('summary').focus({preventScroll:true});
    item.scrollIntoView({block:'start'});
    if(chosen)chooseSpecies(id);
    else{requested=id;open();}
  });
}
