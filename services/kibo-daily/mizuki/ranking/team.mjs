// Original daisyUI collapse, fieldset, menu, input and list components.
// The only data saved in this tab are the explicitly selected calculator
// inputs. Nothing here reads a game account, a private session or a log.
import {assign,rows} from './team-engine.mjs';
import {node,action} from './private-tools.mjs';
import {number,t} from './catalog.mjs';

function readTeam(key) {
  const empty=()=>({members:[],stock:{},borrow:false});
  try{
    const data=JSON.parse(sessionStorage.getItem(key)||'null');
    if(!data||typeof data.stock!=='object'||!data.stock||typeof data.borrow!=='boolean'||
       !Array.isArray(data.members)||data.members.length>3||
       data.members.some(m=>!Array.isArray(m?.locks)||m.locks.length!==5||m.locks.some(b=>typeof b!=='boolean')||
         !Array.isArray(m.options)||m.options.length>256||typeof m.base!=='string'||typeof m.scope!=='string'))return empty();
    if(data.members.length)assign(data.members,data.stock,data.borrow);
    return data;
  }catch{return empty();}
}

export function planner(root) {
  const form=root.querySelector('form#loadout.fit-fields');
  const board=root.querySelector('#matches [data-team-options]');
  if(!form||!board||root.querySelector('[data-team-planner]'))return;
  const lang=root.lang,tr=s=>t(lang,s),fmt=n=>number(lang,n);
  const read=name=>form.elements.namedItem(name);
  const field=name=>read(name)?.value||'';
  const fingerprint=()=>new URLSearchParams(new FormData(form)).toString();
  const original=fingerprint();
  const id=Number(field('actor')),region=field('region');
  const opts=rows(board.dataset.teamOptions);
  const selected=[...board.children].findIndex(li=>li.querySelector('a[aria-current=page]'));
  const hero=read('actor')?.selectedOptions[0]?.textContent;
  const pick=opts[Math.max(0,selected)];
  if(!hero||!pick||!id)return;
  const names=new Map(),slotNames=[];
  for(let i=0;i<5;i++){
    const select=read('pin'+(i+1));
    if(!select)return;
    slotNames.push(select.previousElementSibling?.textContent||'#'+(i+1));
    for(const o of select.options)if(Number(o.value)>0)names.set(Number(o.value),o.textContent);
  }
  const title=item=>names.get(item)||'#'+item;
  const membersById=new Map(Array.from(read('actor').options,o=>[Number(o.value),o.textContent]));
  const name=actor=>membersById.get(actor)||'#'+actor;
  const key='kibo:team:v1:'+region;
  const data=readTeam(key);
  const scope=['enemy','monsterlv','cracked','trigger'].map(field).join('/');
  const base=Array.from(form.elements).filter(n=>n.name&&
    /^(actor|rank|spirit|spiritlv|awaken|abilitylv|enemy|monsterlv|cracked|trigger|enhance|stars|cast\d+)$/.test(n.name))
    .map(n=>n.name+'='+n.value).join('&');
  const settings=['rank','spirit','spiritlv','awaken','abilitylv','enhance','stars'];
  const locks=pick.ids.map((item,i)=>Number(field('pin'+(i+1)))===item);
  const stockMissing=Array.from(form.elements).filter(e=>/^omit\d+$/.test(e.name)).map(e=>Number(e.name.slice(4)));
  const fixed=tr('设为当前穿戴|設為目前穿戴|現在の装備に設定');
  const details=node('details','not-prose du-collapse du-collapse-arrow bg-brand-soft my-3 scroll-mt-28');
  details.dataset.teamPlanner='';details.id='party';
  const label=tr('三人配装 · 分配共用装备|三人配裝 · 分配共用裝備|3人編成・装備の割り当て');
  const summary=node('summary','du-collapse-title font-semibold cursor-pointer',label);
  const pane=node('div','du-collapse-content min-w-0 space-y-3');
  const status=node('p','text-sm');status.setAttribute('role','status');
  const note=node('p','text-sm',tr(
    '先加入当前角色，再回上方换人并计算。每件默认一份，按自己的库存改数量。仅本标签页保留，不会改游戏装备。|先加入目前角色，再回上方換人並計算。每件預設一份，依庫存調整數量。僅此分頁保留，不會改動遊戲裝備。|今のキャラを追加し、上のフォームで次のキャラを計算してください。装備は各1個を仮定します。このタブだけで保存し、ゲーム内の装備は変更しません。'));
  const roster=node('div','space-y-2'),limits=node('div'),result=node('div','space-y-2');

  const store=()=>{
    try{sessionStorage.setItem(key,JSON.stringify(data));}
    catch{status.textContent=tr('浏览器不允许保存，仅当前页有效。|瀏覽器不允許保存，僅目前頁面有效。|保存できません。このページのみ有効です。');}
  };
  const recalc=()=>{store();solve();};
  function marked(title,checked,change) {
    const label=node('label','du-label whitespace-normal break-words');
    const input=node('input','du-checkbox du-checkbox-sm');
    input.type='checkbox';input.checked=checked;input.onchange=()=>change(input.checked);
    label.append(input,node('span','',title));
    return label;
  }
  const active=()=>data.members.find(m=>m.actor===id);
  function insert(equipped){
    if(fingerprint()!==original){
      status.textContent=tr('上方条件已改，请先重新计算。|上方條件已改，請先重新計算。|条件が変わりました。再計算してください。');
      return;
    }
    const prior=active();
    if(!prior&&data.members.length>=3){
      status.textContent=tr('已有三人。先移除一位再添加。|已有三人。先移除一位再新增。|すでに3人です。1人外してから追加してください。');
      return;
    }
    let current=pick,markedCurrent=equipped;
    const same=prior?.base===base;
    if(same&&!equipped&&prior.equipped){
      current=prior.current;
      markedCurrent=true;
    }
    if(locks.some((p,j)=>p&&current.ids[j]!==pick.ids[j])||
       prior?.locks.some((p,j)=>p&&(prior.current.ids[j]!==current.ids[j]||locks[j]&&current.ids[j]!==pick.ids[j]))){
      status.textContent=tr('锁定装备与新方案不符，请先检查锁定部位。|鎖定裝備與新方案不符，請先檢查鎖定部位。|固定した装備と異なります。固定箇所を確認してください。');
      return;
    }
    const candidate={actor:id,current,options:opts,scope,base,
      equipped:markedCurrent,locks:locks.map((p,j)=>p||Boolean(prior?.locks[j])),
      cast:settings.map(field)};
    // Never change an explicitly saved reference under a different level,
    // rotation or target without an intentional second action.
    if(prior?.equipped&&!same&&!equipped){
      status.textContent=tr('试算条件已改变，请先重新设置当前穿戴，或移除此角色。|試算條件已改變，請先重新設定目前穿戴，或移除此角色。|条件が変わりました。現在装備を設定し直すか、キャラを外してください。');
      return;
    }
    if(!prior)data.members.push(candidate);
    else data.members[data.members.indexOf(prior)]=candidate;
    for(const item of stockMissing)data.stock[item]=0;
    status.textContent=hero+' · '+tr(markedCurrent?'已按指定穿戴比较。|已按指定穿戴比較。|指定装備と比較します。':'已加入。选中方案作为比较起点。|已加入。選取方案作為比較起點。|追加しました。選択した候補が比較基準です。');
    redraw();store();
  }
  const add=action('',()=>insert(false),'du-btn du-btn-primary h-auto py-2 whitespace-normal');
  add.dataset.teamAdd='';
  const equip=action(fixed,()=>insert(true),'du-btn du-btn-soft h-auto py-2 whitespace-normal');
  const links=node('div','flex flex-wrap items-center gap-2');
  const next=node('a','du-btn du-btn-ghost no-styling',tr('换角色计算|換角色計算|次のキャラ'));
  next.href='#loadout';
  next.addEventListener('click',()=>read('actor').focus({preventScroll:true}));
  const clear=action(tr('清空本队|清空本隊|編成をクリア'),()=>{
    data.members=[];data.stock={};data.borrow=false;
    try{sessionStorage.removeItem(key)}catch{}
    status.textContent=tr('已清空本页队伍。|已清空本頁隊伍。|編成をクリアしました。');
    redraw();
  },'du-btn du-btn-ghost du-btn-sm');
  links.append(add,equip,next,clear);
  function solve(){
    const items=data.members;
    result.replaceChildren();
    if(!items.length)return;
    const v=assign(items,data.stock,data.borrow);
    if(v.reason==='target'){
      result.append(node('p','du-alert',tr('目标、敌人等级、击破状态或触发条件不同。请在上方设成相同条件后更新。|目標、敵人等級、擊破狀態或觸發條件不同。請在上方設成相同條件後更新。|敵・敵レベル・ブレイク・発動条件が異なります。上の条件を揃えて再計算してください。')));
      return;
    }
    if(!v.plans.length){
      const conflicts=v.blocked.map(item=>title(item)+' × '+(data.stock[item]??1));
      result.append(node('p','du-alert',tr('没有可行搭配。核对锁定与件数|沒有可行搭配。核對鎖定與件數|割り当てできません。固定と所持数を確認')+' · '+conflicts.join('、')));
      return;
    }
    const heading={original:'保留原方案|保留原方案|元の装備を維持',least:'尽量少换|盡量少換|変更を最小に',best:'队伍收益优先|隊伍收益優先|合計優先'};
    result.append(node('p','text-sm',fmt(v.tests)+tr(' 种可行组合。只比较本次候选的期望伤害之和，未计协同、冷却和增益覆盖。| 種可行組合。只比較本次候選的期望傷害總和，未計協同、冷卻與增益覆蓋。| 通り。候補内の期待ダメージ合計です。連携、クールタイム、バフ稼働率は含みません。')));
    if(v.truncated)result.append(node('p','du-alert',tr('候选已截取，仅列目前找到的方案。|候選已截取，僅列目前找到的方案。|候補を絞った暫定結果です。')));
    for(const plan of v.plans){
      const details=node('details','du-collapse du-collapse-arrow bg-base-100');
      details.dataset.plan=plan.kind;
      details.open=plan===v.plans.at(-1);
      const label=tr(heading[plan.kind])+' · '+fmt(plan.sum);
      const list=node('ul','du-list du-collapse-content');
      plan.items.forEach((set,i)=>{
        const before=items[i].current;
        const entry=node('li','du-list-row');
        const caption=node('div','du-list-col-grow min-w-0 break-words');
        const delta=set.damage-before.damage;
        caption.append(node('strong','',name(items[i].actor)+' · '+fmt(set.damage)+(delta?' ('+(delta>0?'+':'')+fmt(delta)+')':'')));
        set.ids.forEach((item,slot)=>{
          const old=before.ids[slot];
          caption.append(node('p','text-sm',slotNames[slot]+' · '+(item===old?'':title(old)+' → ')+title(item)));
        });
        entry.append(caption);
        list.append(entry);
      });
      details.append(node('summary','du-collapse-title font-medium',label+' · '+plan.cost+tr(' 处改动| 處改動| 箇所変更')),list);
      result.append(details);
    }
  }
  function redraw() {
    const total=data.members.length;
    summary.textContent=label+' · '+total+' / 3';
    add.textContent=hero+' · '+tr(active()?'更新候选|更新候選|候補を更新':'加入队伍|加入隊伍|編成に追加');
    clear.hidden=!total;
    roster.replaceChildren();
    limits.replaceChildren();

    if(total){
      const mode=marked(tr('分场借用，允许同件轮换|分場借用，允許同件輪換|別の戦闘で使い回す'),data.borrow,
        v=>{data.borrow=v;recalc()});
      mode.querySelector('input').dataset.borrow='';
      roster.append(mode);
    }
    const actors=new Map();
    for(const m of data.members){
      const fields=node('fieldset','du-fieldset');
      fields.append(node('legend','du-fieldset-legend',name(m.actor)+' · '+tr(m.equipped?'指定穿戴|指定穿戴|指定装備':'比较起点|比較起點|比較基準')));
      const summary=node('details','du-collapse du-collapse-arrow bg-base-100');
      summary.dataset.locks=m.actor;
      summary.append(node('summary','du-collapse-title',tr('锁定部位|鎖定部位|部位を固定')+' · '+fmt(m.current.damage)));
      const slots=node('div','du-collapse-content grid gap-1');
      m.current.ids.forEach((v,i)=>{
        slots.append(marked(slotNames[i]+' · '+title(v),m.locks[i],b=>{m.locks[i]=b;recalc()}));
      });
      summary.append(slots);
      fields.append(summary,action(tr('移除|移除|外す')+' '+name(m.actor),()=>{
        data.members=data.members.filter(x=>x!==m);
        redraw();store();
      },'du-btn du-btn-ghost du-btn-sm'));
      roster.append(fields);
      for(const option of [m.current,...m.options])for(const item of option.ids){
        if(!actors.has(item))actors.set(item,new Set());
        actors.get(item).add(m.actor);
      }
    }
    if(total){
      const stock=node('details','du-collapse du-collapse-arrow bg-base-100');
      stock.dataset.stockPanel='';
      const fields=node('fieldset','du-fieldset du-collapse-content');
      fields.append(node('legend','du-fieldset-legend whitespace-normal',
        tr('0 表示没有，冲突装备排在前面|0 表示沒有，衝突裝備排在前面|未所持は0、競合する装備を先頭に表示')));
      const order=[...actors.keys()].sort((a,b)=>actors.get(b).size-actors.get(a).size||a-b);
      for(const v of order){
        const row=node('label','flex items-center justify-between gap-2');
        const qty=node('select','du-select du-select-sm w-auto');
        qty.dataset.teamStock=String(v);
        const titleText=title(v);
        qty.setAttribute('aria-label',titleText);
        for(let i=0;i<=3;i++)qty.add(new Option(String(i),String(i)));
        qty.value=String(data.stock[v]??1);
        qty.onchange=()=>{data.stock[v]=Number(qty.value);recalc()};
        row.append(node('span','break-words',titleText+' · '+[...actors.get(v)].map(name).join(' / ')),qty);
        fields.append(row);
      }
      stock.append(node('summary','du-collapse-title',tr('调整可用数量|調整可用數量|所持数を変更')+' · '+order.filter(i=>actors.get(i).size>1).length+tr(' 件共用| 件共用| 件共通')),fields);
      limits.append(stock);
    }
    solve();
  }
  pane.append(note,links,status,roster,limits,result);
  details.append(summary,pane);
  root.querySelector('#matches .fit-actor').after(details);
  redraw();
  if(data.members.length||location.hash==='#party')details.open=true;
}
