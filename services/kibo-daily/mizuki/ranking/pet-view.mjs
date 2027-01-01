import {t,axes,number,pct,grades,formName,affixName,jobName} from './catalog.mjs';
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

export function petReview(mount,data,load,save) {
  const {lang}=data,tr=s=>t(lang,s),num=v=>number(lang,v);
  const name=id=>data.labels?.[id]||'#'+id;
  const {item,body}=section(mount,tr('我的奇波 · 捕捉与孵化对照|我的奇波 · 捕捉與孵化對照|自分のキボ・捕獲と孵化の比較'));
  item.dataset.petReview='';
  const status=node('p','text-sm');status.setAttribute('role','status');
  const filters=node('div','flex flex-wrap gap-2 min-w-0'),area=node('div','space-y-3');
  body.append(node('p','text-sm',tr('仅对照获取时的读数。打开后按需读取，不会放生、喂养、升级或换岗。|僅對照取得時的讀數。打開後按需讀取，不會放生、餵養、升級或換崗。|入手時の記録のみです。解放・育成・仕事変更は行いません。')),status,filters,area);
  const words=r=>[r.day,tr(r.origin===5?'捕捉|捕捉|捕獲':'孵化|孵化|孵化'),formName(lang,r.form)].join(' · ');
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
    if(row.origin===6)text((row.egg?name(row.egg):tr('原蛋未核|原蛋未核|卵未確認'))+' · '+
      (row.affix>=0?affixName(lang,row.affix):tr('词缀未核|詞綴未核|特性未確認')));
    text(tr('六维 |六維 |素質 ')+num(row.score)+' / 100','font-bold tabular-nums');
    const c=row.comparison;
    if(c)text(tr('同条件分位 |同條件分位 |同じ条件の百分位 ')+pct(lang,(c.below+c.tied/2)/c.n)+
      tr(' · 对照其他 | · 對照其他 | ・他の ')+num(c.n)+
      tr(' 个档案各自最佳，平分折半| 個檔案各自最佳，同分折半| 件の最高値と比較し、同点は半分'));
    else text(tr('其他同组记录不足，暂不显示分位|其他同組紀錄不足，暫不顯示分位|同条件の記録不足のため百分位は未表示'));
    const list=node('ul','du-list');
    row.axes.forEach((grade,i)=>{
      const line=node('li','du-list-row');
      line.append(node('span','du-list-col-grow',tr(axes[i])),node('strong','tabular-nums',grades[grade]||'—'));
      if(ref){
        const diff=grade-ref.axes[i];
        line.append(node('span','text-sm tabular-nums',diff?(diff>0?'+':'')+diff:'='));
      }
      list.append(line);
    });
    content.append(list);
    if(row.factor>0)text(tr('彩色词条 · |彩色詞條 · |虹特性 · ')+name(row.factor));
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
        ' · '+num(row.core.value)+' / 100');
      if(row.fit){
        text(tr('词条适配 |詞條適配 |特性の適合 ')+num(row.fit.value)+' / 100');
        text(tr('可替换槽位 |可替換槽位 |交換枠 ')+num(row.fit.slots)+
          tr(' · 每槽按推荐或负面效果计一次，固定因子不计。| · 每槽按推薦或負面效果計一次，固定因子不計。| ・各枠の推奨とマイナス効果を1回集計。固定因子は除外。'));
        const names=new Map();
        for(const gene of row.genes){
          const detail=name(gene).split(/[·・]/);
          if(detail.length<2)continue;
          const k=detail[0].trim();
          if(k)names.set(k,(names.get(k)||0)+1);
        }
        for(const [k,n] of names)if(n>1)text(k+tr('有多个同名等级，是否叠加请核对图鉴。|有多個同名等級，是否疊加請核對圖鑑。|は同名の段階違いです。重複効果は図鑑で確認してください。'));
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
    if(row.traits.length)text(tr('家园天赋 · |家園天賦 · |ホーム特性 · ')+row.traits.map(name).join('、'));
    if(row.genes.length){
      text(tr('获取时因子 · 在新标签查看图鉴|取得時因子 · 在新分頁查看圖鑑|入手時の因子・新しいタブで図鑑を確認'));
      links(row.genes);
    }
    text(tr('蓝源日报 · 初始资质 · |藍源日報 · 初始資質 · |入手時の素質 · ')+(meta.reference||'—'));
    return card;
  };

  function show(page){
    area.replaceChildren();
    if(!page.items.length){status.textContent=tr('暂无可逐只核对的资料|暫無可逐隻核對的資料|個体記録がありません');return;}
    const summary=catalog.find(x=>x.id===page.id);
    status.textContent=name(page.id)+' · '+tr('可逐只核对 |可逐隻核對 |個体記録 ')+num(summary.observed)+' / '+num(summary.total);
    const toolbar=node('div','flex flex-wrap gap-2');
    const picks=node('div','flex flex-wrap gap-2');
    const left=field(picks,tr('甲 · 选择记录|甲 · 選擇紀錄|A・記録を選択'),'petA');
    const right=field(picks,tr('乙 · 对照记录|乙 · 對照紀錄|B・比較する記録'),'petB');
    const mode=field(picks,tr('查看用途|查看用途|用途'),'petUse');
    const report=node('div','space-y-3');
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
        '只对照同工种获取时的资质。|只對照同工種取得時的資質。|同じ仕事の入手時の素質を比較。');
      report.append(node('p','text-sm',hint));
      if(b){
        const equal=a===b||left.value==='fixed'&&pinned===b;
        const verdict=use==='partner'&&!page.partners.length?'missing':preference(metrics(a,use),metrics(b,use));
        report.append(node('strong','block',equal?tr('请选择另一条记录|請選擇另一筆紀錄|別の記録を選んでください'):tr(verdicts[verdict])));
        if(a.origin!==b.origin||a.egg!==b.egg||a.affix!==b.affix)
          report.append(node('p','text-sm',tr('来源、原蛋或词缀不同。可以比较资质，不能用分位比较运气。|來源、原蛋或詞綴不同。可比較資質，不可用分位比較運氣。|入手方法・卵・特性が異なるため、素質のみ比較します。')));
        report.append(node('p','text-sm',tr('乙旁的差值按乙减甲计算，一级相差 1。|乙旁的差值按乙減甲計算，一級相差 1。|Bの差分はB−A。1段階を1とします。')));
      }
      if(b){
        const compare=node('ul','du-list bg-card rounded-box');
        const addLine=(label,metric,available=true)=>{
          const verdict=available?preference(metrics(a,metric),metrics(b,metric)):'missing';
          const line=node('li','du-list-row text-sm');
          const conclusion={first:'甲占优|甲占優|Aが優位',second:'乙占优|乙占優|Bが優位',same:'相同|相同|同じ',both:'各有用途|各有用途|それぞれに長所',missing:'资料不全|資料不全|未確認'};
          line.append(node('span','du-list-col-grow',label),node('strong','text-end',tr(conclusion[verdict])));
          compare.append(line);
        };
        addLine(tr('战斗|戰鬥|戦闘'),'battle');
        addLine(tr('配队|配隊|編成'),'partner',page.partners.length>0);
        for(const job of new Set([...a.jobs,...b.jobs].map(j=>j.job)))addLine(jobName(lang,job),String(job));
        report.append(compare);
      }
      const columns=node('div','grid grid-cols-1 xl:grid-cols-2 gap-3 min-w-0');
      for(const [row,caption] of [[a,tr('甲|甲|A')],[b,tr('乙|乙|B')]]){
        if(!row)continue;
        const column=node('div','space-y-2 min-w-0');
        const card=describe(row,caption,use,row===b?a:null,page);
        const actions=node('div','flex flex-wrap gap-2'),notice=node('p','text-sm');
        notice.setAttribute('role','status');
        for(const ext of ['png','html'])actions.append(action(tr('保存 |儲存 |保存 ')+ext.toUpperCase(),async()=>{
          try{
            await save(card,ext);
            notice.textContent=tr('已生成文件。|已產生檔案。|生成しました。');
          }catch{notice.textContent=error;}
        }));
        column.append(card,actions,notice);columns.append(column);
      }
      report.append(columns);
      const genes=[...new Set([...(a.genes||[]),...(b?.genes||[])])];
      report.append(node('p','text-sm',tr('有因子明细 |有因子明細 |因子の内訳あり ')+
        num(first[0]||0)+' / '+num(summary.observed)+tr(' · 未计入比例的缺读数 | · 未計入比例的缺讀數 | ・割合から除外した未確認数 ')+
        num(summary.observed-(first[0]||0))));
      if(genes.length&&first[0]){
        const find=node('div','space-y-2');
        const pick=field(find,tr('同种因子出现情况|同種因子出現情況|同じ種類の因子の内訳'),'petGene');
        const line=node('p','text-sm');
        for(const id of genes)pick.append(new Option(name(id),id));
        pick.onchange=()=>{
          const matches=page.items.filter(v=>v.genes.includes(Number(pick.value)));
          const overlap=new Set(matches.flatMap(v=>v.genes).filter(id=>id!==Number(pick.value)));
          line.textContent=tr('我的同种记录 · |我的同種紀錄 · |同種の自分の記録 · ')+
            num(first[pick.value]||0)+' / '+num(first[0])+' · '+pct(lang,(first[pick.value]||0)/first[0])+
            (overlap.size?tr(' · 本页同时出现 | · 本頁同時出現 | ・このページの組み合わせ ')+[...overlap].map(name).join('、'):'');
        };
        pick.onchange();find.append(line);report.append(find);
      }
      report.append(guide('kibo',page.id,tr('查看同种奇波图鉴|查看同種奇波圖鑑|キボ図鑑を見る')));
    };

    const label=(v,i)=>(page.offset+i+1)+' · '+words(v);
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
      if(left.value!=='fixed')pinned={...page.items[Number(left.value)],position:page.offset+Number(left.value)};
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
  const failed=()=>{ready=false;filters.replaceChildren();area.replaceChildren();
    status.textContent=error;};
  const read=async(offset=0)=>{
    const id=Number(chosen.value),version=++sequence;
    area.replaceChildren();status.textContent=busy;
    try{
      const page=await load({id,offset});
      if(version!==sequence||!body.isConnected)return;
      if(!offset){first=page.frequencies;reference=page.reference;}
      else if(reference!==page.reference)throw new Error(error);
      show(page);
    }catch{if(version===sequence)failed();}
  };
  item.addEventListener('toggle',async()=>{
    if(!item.open||ready)return;
    ready=true;status.textContent=busy;
    try{
      const page=await load({});
      if(!body.isConnected)return;
      catalog=page.species;
      if(!catalog.some(v=>v.observed)){
        status.textContent=tr('尚无包含完整六维的捕捉或孵化记录。|尚無包含完整六維的捕捉或孵化紀錄。|素質6項目を確認できた捕獲・孵化記録はまだありません。');return;
      }
      chosen=field(filters,tr('奇波 · 可对照数 / 获取数|奇波 · 可比較數 / 取得數|キボ・比較可能数 / 入手数'),'petSpecies');
      for(const v of catalog){
        const o=new Option(name(v.id)+' · '+num(v.observed)+' / '+num(v.total),v.id);
        o.disabled=!v.observed;chosen.append(o);
      }
      chosen.value=String(catalog.find(v=>v.observed).id);
      chosen.onchange=()=>{pinned=null;lastMode='battle';read();};
      read();
    }catch{failed();}
  });
}
