import {t,label,scopeText,publicScope,number,changeText,scoreText} from './catalog.mjs';
import {action,node,section} from './private-tools.mjs';

function toggle(title){
  const label=node('label','du-label flex w-full items-center whitespace-normal gap-2 min-h-11');
  const input=node('input','du-checkbox du-checkbox-sm shrink-0');
  input.type='checkbox';
  label.append(input,node('span','min-w-0 break-words',title));
  return {label,input};
}

// The same daisyUI card is rendered from the same public projection on
// both sides of consent. A private result is never the gallery template.
export function publicCards(root,data,signal,send,render,save){
  const {region,lang,group='',code=''}=data,tr=v=>t(lang,v);
  const mount=root.querySelector('[data-showcase]');
  if(!mount)return ()=>{};
  const {item,body}=section(mount,tr('玩家公开作品|玩家公開作品|みんなの公開記録')+(code?' · '+label(lang,code):'')+(data.hero?' · '+(data.actor||'#'+data.hero):''));
  item.dataset.showcaseBoard='';
  const state=node('p','text-sm');
  state.setAttribute('role','status');
  const area=node('div','grid grid-cols-1 xl:grid-cols-2 gap-3');
  const menu=node('div','flex flex-wrap gap-2');
  body.append(node('p','text-sm',tr('只列本服玩家主动发布的作品，按发布时间排列。卡上名次和人数固定在发布当天，实时数据见公榜。|只列本服玩家主動發佈的作品，按發佈時間排列。卡上排名與人數為當時記錄，即時資料請看公榜。|このサーバーで公開された作品を新着順で表示します。順位・母数は公開時点の値です。')),state,area,menu);
  let turn=0;
  const clear=()=>{turn++;area.replaceChildren();menu.replaceChildren();state.textContent='';};
  const gone=tr('作品已撤回、已到期或暂时不可用。|作品已撤回、已到期或暫時不可用。|取り下げ済み、期限切れ、または取得できません。');
  async function read(offset){
    clear();
    const thisTurn=turn;
    const live=()=>turn===thisTurn&&item.open&&item.isConnected&&!signal.aborted;
    state.textContent=tr('正在读取作品…|正在讀取作品…|読み込み中…');
    try{
      const page=await send('showcase',{region,code,group,offset,...(data.hero?{hero:data.hero}:{})},signal);
      if(!live())return;
      if(page.items.some(c=>c.details)&&!data.labels){
        data.labels=await fetch('/game/names-'+lang+'.json',{signal}).then(r=>r.ok?r.json():{}).catch(()=>({}));
      }
      if(!live())return;
      state.textContent=page.items.length?'':tr('这个分组还没有公开作品。参加排名不会自动公开作品。|這個分組尚無公開作品。參加排名不會自動公開作品。|このグループにはまだ公開作品がありません。参加だけでは公開されません。');
      for(const record of page.items){
        const entry=node('div','min-w-0 space-y-2');
        const frame=render(record);
        entry.append(frame);
        const ref=node('a','du-btn du-btn-link',tr('同组公榜|同組公榜|同条件の順位'));
        const {code:id,cohort}=record.item;
        const params=new URLSearchParams({region,lang,code:id});
        if(record.details&&cohort)params.set('cohort',publicScope(id,cohort));
        ref.href='/rank?'+params+'#boards';
        entry.append(ref);
        if(record.download){
          const exportBtn=action(tr('保存作品 PNG|儲存作品 PNG|画像を保存'),async()=>{
            exportBtn.disabled=true;
            try{
              await save(frame,()=>live()&&frame.isConnected,async()=>{
                const current=await send('showcase',{region,download:record.card},signal);
                if(current.card!==record.card||!current.download)throw new Error();
              });
            }catch{if(live()){entry.remove();state.textContent=gone;}}
            finally{exportBtn.disabled=false;}
          });
          exportBtn.dataset.authorizedDownload='';
          entry.append(exportBtn);
        }
        area.append(entry);
      }
      if(offset)menu.append(action(tr('上一页|上一頁|前へ'),()=>read(offset-12)));
      if(page.more)menu.append(action(tr('下一页|下一頁|次へ'),()=>read(offset+12)));
    }catch(e){if(live())state.textContent=e.message||gone;}
    if(live())menu.append(action(tr('刷新作品|重新整理作品|更新'),()=>read(offset)));
  }
  item.ontoggle=()=>item.open?read(0):clear();
  if(location.hash==='#showcase')item.open=true;
  const reset=()=>{clear();item.open=false;};
  // Do not leave a revocable card in a back/forward snapshot.
  window.addEventListener('pagehide',reset,{signal});
  document.addEventListener('visibilitychange',()=>{if(document.hidden)reset();},{signal});
  return ()=>{if(item.open)read(0);};
}

export function portfolio(mount,data,allowed,send,render,changed){
  const {lang}=data,tr=v=>t(lang,v);
  const {body,item}=section(mount,tr('管理我的公开作品|管理我的公開作品|公開作品の管理'));
  item.dataset.portfolio='';
  let turn=0;
  async function load(){
    const epoch=++turn;
    const live=()=>item.isConnected&&item.open&&epoch===turn;
    const state=node('p','text-sm',tr('正在读取…|正在讀取…|読み込み中…'));
    state.setAttribute('role','status');body.replaceChildren(state);
    try{
      const current=await send({operation:'list'});
      if(!live())return;
      state.textContent=current.items.length?tr('撤回会停止在线展示，无法收回已保存的图片。|撤回會停止線上展示，無法收回已儲存的圖片。|取り下げ後も保存済みの画像は残ります。'):tr('还没有公开作品。|還沒有公開作品。|公開作品はありません。');
      if(!allowed&&current.items.length)body.append(node('p','',tr('若要撤回，请在插件中选择「允许管理公开作品」。|若要撤回，請在外掛中選擇「允許管理公開作品」。|取り下げるにはプラグインで公開作品の管理を許可してください。')));
      for(const c of current.items){
        const slot=node('div','du-card bg-card du-card-body min-w-0');
        const title=label(lang,c.item.code);
        const spec=c.details?scopeText(data,c.item.code,c.item.cohort):tr('纯成绩|純成績|順位のみ');
        slot.append(node('strong','',title+' · '+spec),node('p','text-sm',c.asOf+' → '+c.until+' UTC · '+
          (!c.visible?tr('原成绩已变化，已下架|原成績已變更，已下架|元の記録が変わり非公開になりました'):c.download?
            tr('可保存|可儲存|保存可'):tr('仅展示|僅展示|閲覧のみ'))));
        const detail=section(slot,tr('查看已发布内容|查看已發佈內容|公開内容の確認'));
        detail.item.ontoggle=()=>detail.item.open?detail.body.replaceChildren(render(c)):detail.body.replaceChildren();
        if(allowed){
          const remove=action(tr('撤回这张作品|撤回這張作品|この作品を取り下げる'),async()=>{
            remove.disabled=true;
            try{
              await send({operation:'remove',card:c.card});
              changed();if(live())await load();
            }catch(e){if(live()){state.textContent=e.message;remove.disabled=false;}}
          });
          remove.dataset.withdrawCard='';
          slot.append(remove);
        }
        body.append(slot);
      }
    }catch(e){if(live())state.textContent=e.message;}
  }
  item.ontoggle=()=>{if(item.open)load();else{turn++;body.replaceChildren();}};
  return ()=>{if(item.open)load();};
}

export function benchmarks(mount,item,data,send){
  const {code,cohort,summary}=item;
  if(!['E01','E02','E03','E11'].includes(code))return;
  const {lang}=data,tr=s=>t(lang,s);
  const {item:pane,body}=section(mount,tr('与同组作品比较|與同組作品比較|同条件の作品と比較'));
  pane.dataset.benchmarks=code;
  let turn=0;
  const live=epoch=>pane.open&&pane.isConnected&&turn===epoch;
  const score=v=>scoreText(lang,code,v,cohort);
  const unavailable=tr('没有可比较的授权作品。|沒有可比較的授權作品。|比較が許可された作品はありません。');
  const error=tr('作品或成绩已变动，请刷新我的成绩。|作品或成績已變動，請重新整理我的成績。|記録が変わりました。自分の記録を更新してください。');
  const prompt=node('p','text-sm',scopeText(data,code,cohort));
  const now=node('p','text-sm');now.setAttribute('role','status');
  function display(row){
    if(!Number.isFinite(row?.value)||row.mine!==summary.value){now.textContent=error;return;}
    const d=row.mine-row.value;
    const change=code==='E02'?(d>0?'+':'')+number(lang,d)+tr(' 个百分点| 個百分點| ポイント'):changeText(lang,summary.stat,d);
    now.textContent=tr('我的成绩 |我的成績 |自分 ')+score(row.mine)+' · '+tr('对照 |對照 |比較 ')+score(row.value)+
      ' · '+tr('我的差值 |我的差值 |差 ')+change;
  }
  pane.ontoggle=async()=>{
    const epoch=++turn;
    body.replaceChildren();
    if(!pane.open)return;
    const select=node('select','du-select w-full min-w-0 pe-7');
    const holder=node('label','du-fieldset min-w-0');
    holder.append(node('span','du-fieldset-legend',tr('对照记录|對照紀錄|比較対象')),select);
    const waiting=tr('正在核对条件…|正在核對條件…|照合中…');
    body.append(prompt,now);
    now.textContent=waiting;
    try{
      const ask=card=>send({operation:'compare',code,cohort,...(card?{card}:{})});
      const {items}=await ask();
      if(!live(epoch))return;
      if(!items.length){now.textContent=unavailable;return;}
      const median=Number.isFinite(item.median);
      select.add(new Option(median?tr('同组中位|同組中位|同条件の中央値'):tr('选择对照|選擇對照|比較する作品を選択'),'-1'));
      for(const [i,r] of items.entries())select.add(new Option((i+1)+' · '+score(r.value)+' · '+r.day,String(i)));
      const initial=()=>{if(median)display({mine:summary.value,value:item.median});else now.textContent='';};
      initial();
      body.insertBefore(holder,now);
      body.append(node('p','text-sm',tr('同条件下最多列出 12 份公开作品，按成绩排列。差值受其他配置影响。|同條件下最多列出 12 份公開作品，依成績排列。差值受其他配置影響。|同条件の作品を成績順に最大12件表示。差には他の装備も影響します。')));
      select.onchange=async()=>{
        const n=+select.value;
        if(n===-1)return initial();
        select.disabled=true;now.textContent=waiting;
        try{
          const page=await ask(items[n].card);
          if(live(epoch))display(page.items[0]);
        }catch{if(live(epoch)){holder.remove();now.textContent=error;}}
        finally{select.disabled=false;}
      };
    }catch{if(live(epoch))now.textContent=error;}
  };
}

export function publish(mount,item,data,allowed,send,render,changed){
  const tr=v=>t(data.lang,v);
  const pane=section(mount,tr('将这项成绩公开|將這項成績公開|この記録を公開'));
  pane.item.dataset.publishCard='';
  if(!allowed){
    pane.body.append(node('p','',tr('当前只可查看作品。重新生成查榜码后，在插件选择「允许管理公开作品」才可发布或撤回。|目前僅可查看作品。重新產生查榜碼後，在外掛選擇「允許管理公開作品」才可發佈或撤回。|現在は閲覧のみです。コードを再発行し、プラグインで公開作品の管理を許可してください。')));
    return;
  }
  const details=toggle(tr('显示比较条件和成绩明细|顯示比較條件和成績明細|比較条件と記録を表示'));
  const compare=toggle(tr('允许完全同组的玩家比较这项成绩。他们能推知分组所用的装备或培养条件。|允許完全同組的玩家比較這項成績。他們能推知分組所用的裝備或培養條件。|同条件のプレイヤーに比較を許可します。条件から一部装備や育成状況を推測できます。'));
  const mayCompare=['E01','E02','E03','E11'].includes(item.code);
  compare.input.disabled=true;
  const save=toggle(tr('允许其他人在本站保存这张 PNG|允許其他人在本站儲存這張 PNG|サイトからの画像保存を許可'));
  const notice=node('p','text-sm');
  notice.setAttribute('role','status');
  const preview=node('div','space-y-2 min-w-0');
  let turn=0;
  function reset(){turn++;notice.textContent='';preview.replaceChildren();}
  const start=action(tr('预览公开内容|預覽公開內容|公開内容を確認'),async()=>{
    reset();
    const epoch=turn;
    const live=()=>turn===epoch&&pane.item.isConnected&&pane.item.open;
    const scope={code:item.code,cohort:item.cohort,details:details.input.checked,download:save.input.checked,...(mayCompare&&compare.input.checked?{compare:true}:{})};
    start.disabled=true;
    try{
      const data=await send({operation:'preview',...scope});
      if(!live())return;
      const confirm=action(tr('确认公开 30 天|確認公開 30 天|30日間公開する'),async()=>{
        if(!live())return;
        for(const el of [details.input,save.input,compare.input,start,confirm,cancel])el.disabled=true;
        try{
          const issued=await send({operation:'publish',...scope,proof:data.proof});
          changed();
          if(live()){
            preview.replaceChildren();
            notice.textContent=tr('已公开，截止日期 |已公開，截止日期 |公開期限 ')+issued.until+' UTC';
          }
        }catch(e){if(live()){reset();notice.textContent=e.message;}}
        finally{for(const el of [details.input,save.input,start,confirm,cancel])el.disabled=false;compare.input.disabled=!details.input.checked;}
      },'du-btn du-btn-primary');
      const cancel=action(tr('取消|取消|キャンセル'),()=>{reset();start.focus();});
      confirm.dataset.confirmPublication='';
      preview.append(render(data.snapshot),confirm,cancel);
    }catch(e){if(live())notice.textContent=e.message;}
    finally{start.disabled=false;}
  });
  start.dataset.preparePublication='';
  details.input.onchange=()=>{
    if(!details.input.checked)compare.input.checked=false;
    compare.input.disabled=!details.input.checked;reset();
  };
  compare.input.onchange=save.input.onchange=reset;
  pane.item.ontoggle=()=>{if(!pane.item.open)reset();};
  const options=node('div','du-fieldset grid grid-cols-1 gap-1 min-w-0 w-full');
  options.append(details.label,save.label);
  if(mayCompare)options.append(compare.label);
  pane.body.append(node('p','text-sm',tr('确认后所有访客可见。每人最多 16 张，同组新作品替换旧作品。可随时在「管理我的公开作品」撤回，已保存的图片无法收回。|確認後所有訪客可見。每人最多 16 張，同組新作品取代舊作品。可在「管理我的公開作品」撤回，已儲存的圖片無法收回。|確認後は全員に公開されます。最大16件、同条件は差し替えです。公開作品の管理で取り下げられますが、保存された画像は回収できません。')),
    options,start,notice,preview);
}
