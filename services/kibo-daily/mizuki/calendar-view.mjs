import {matrix} from './matrix.mjs';

// Reuse the same daisyUI lists and disclosure as the schedule, and
// Miyuki's table from the other report pages. No per-player rows here.
function poolFirsts($,host,e,calendar,title,lang,words){
  const group=[e.kind,e.id,e.occurrence].join('/');
  const row=calendar.firsts?.get(group);
  if(!row)return;
  const fmt=new Intl.NumberFormat(lang,{maximumFractionDigits:2});
  const count=n=>(typeof n==='number'?fmt.format(n):n)+words(' 抽',' 抽',' 回');
  const people=n=>n+words(' 人',' 人',' 人');
  const rank=(code,key)=>'/rank?'+new URLSearchParams({region:calendar.region,lang,code,cohort:key})+'#boards';
  const line=$('<li></li>').attr('data-pool-first',e.occurrence);
  const top=$('<div class="du-list-row"></div>');
  const copy=$('<div class="min-w-0 du-list-col-grow"></div>');
  const heading=$('<strong></strong>').text(title+' · '+e.start.slice(0,10));
  const actor=calendar.rewardNames?.[row.reward];
  const label=actor||'';
  if(row.reward&&actor&&calendar.heroIndex?.[row.reward]&&/^1\d{5}$/.test(String(row.reward))){
    const a=$('<a></a>').attr('href','/atlas?'+new URLSearchParams({
      region:calendar.region,lang,edition:lang,book:'hero',entry:row.reward
    })+'#entries');
    a.append($('<img class="no-lightbox w-14 h-14 object-contain" loading="lazy" alt="">')
      .attr({src:'/game/portraits/'+row.reward+'.webp',alt:actor}));
    top.append(a);
  }
  copy.append(heading);
  const description=words('全期参与 ','全期參與 ','期間中の参加 ')+people(row.total)+
    words(' · 可核首次位置 ',' · 可核首次位置 ',' · 初回の位置を確認 ')+people(row.located);
  if(row.best){
    const cost=row.low===row.high?count(row.low):count(row.low+'–'+row.high);
    const answer=words('本池最少 ','本池最少 ','最少 ')+count(row.best)+
      words('出五星','出五星','で★5')+(label?' · '+label:'');
    const ref=row.high===row.low?rank('A01',group+'/'+(row.low-row.best)):rank('A05',group);
    copy.append($('<a class="block"></a>').attr('href',ref).text(answer));
    copy.append($('<div class="text-sm"></div>').text(
      words('含继承共 ','含繼承共 ','引継ぎを含む合計 ')+cost+(row.tied>1?' · '+people(row.tied)+words('并列','並列',' 同数'):'')));
  }
  copy.append($('<div class="text-sm"></div>').text(description));
  const detail=text=>copy.append($('<div class="text-sm"></div>').text(text));
  if(row.pulls>0){
    const up=row.known===row.gold?row.up:row.up+words('（另有 ','（另有 ','（不明 ')+(row.gold-row.known)+words(' 个待核）',' 個待核）','件）');
    detail(words('共 ','共 ','合計 ')+count(row.pulls)+' · '+words('五星 ','五星 ','★5 ')+row.gold+' · UP '+up);
    detail(people(row.winners)+words('获得五星','獲得五星','が★5を獲得'));
  }
  if(row.typical_first!=null)detail(words('首次五星中位 ','首次五星中位 ','初回★5の中央値 ')+count(row.typical_first)+
    words('（仅本池投入）','（僅本池投入）','（今期の消費のみ）'));
  if(row.cycles>0){
    copy.append($('<a class="block text-sm"></a>').attr('href',rank('A03',group)).text(
      row.cycles+words(' 个完整周期 · 平均 ',' 個完整週期 · 平均 ',' 区間完了 · 平均 ')+count(row.average)+
      words(' · 中位 ',' · 中位 ',' · 中央値 ')+count(row.median)+words('（含继承）','（含繼承）','（引継ぎ込み）')));
  }else detail(words('缺少完整周期，暂不计算间隔。','缺少完整週期，暫不計算間隔。','完了区間がないため間隔は未集計です。'));
  if(top.children('a').length&&Number.isInteger(row.profiles)){
    const links=$('<div class="flex flex-wrap gap-3 text-sm mt-2"></div>');
    const jump=(text,path,params,hash)=>$('<a></a>').attr('href',path+'?'+new URLSearchParams({
      region:calendar.region,lang,...params})+hash).text(text);
    links.append(jump(words('角色图鉴','角色圖鑑','キャラ図鑑'),'/atlas',{edition:lang,book:'hero',entry:row.reward},'#entries'),
      jump(words('参与面板对照 ','參與面板對照 ','比較に参加 ')+people(row.profiles),'/rank',{group:'E',hero:row.reward},'#boards'),
      jump(words('同角色公开作品','同角色公開作品','同キャラの公開記録'),'/rank',{group:'E',hero:row.reward},'#showcase'),
      jump(words('模拟配装','模擬配裝','装備シミュレーション'),'/rank',{group:'E',hero:row.reward},'#try-build'),
      jump(words('我的配装','我的配裝','自分の装備'),'/rank',{group:'E',hero:row.reward},'#mine'));
    copy.append(links);
    detail(words('面板按本服该角色独立统计，来源不限本池。','面板按本服該角色獨立統計，來源不限本池。','公開データは同サーバーの全入手経路のものです。'));
  }
  if(row.waiting){
    copy.append($('<div class="text-sm"></div>').text(people(row.waiting)+
      words('还没出五星，最多已抽 ','還沒出五星，最多已抽 ','はまだ★5なし、最多 ')+count(row.longest)));
  }
  top.append(copy);
  line.append(top);
  const match=row.milestones[0];
  if(row.total>match.unknown){
    const panel=$('<details></details>').append($('<summary></summary>')
      .text(words('前几抽能出五星？','前幾抽能出五星？','最初の★5は何回目？')));
    const columns=[
      words('本池抽数','本池抽數','ガチャ回数'),words('已中','已中','獲得'),words('未中','未中','未獲得'),words('未满','未滿','途中')
    ];
    const small=$('<ul class="du-list xl:hidden"></ul>');
    for(const m of row.milestones){
      const text=$('<div class="min-w-0 du-list-col-grow"></div>');
      text.append($('<strong class="block"></strong>').text(words('前 ','前 ','最初の ')+count(m.k)));
      text.append($('<span class="tabular-nums"></span>').text(
        [m.hits,m.misses,m.pending].map((v,i)=>columns[i+1]+' '+v).join(' · ')));
      small.append($('<li class="du-list-row"></li>').append(text));
    }
    panel.append(small,$('<div class="hidden xl:block"></div>').append(
      matrix($,title,columns,row.milestones.map(m=>[count(m.k),String(m.hits),String(m.misses),String(m.pending)]))));
    panel.append($('<p class="text-sm"></p>').text(words(
      '人数按本池抽数统计。提前抽中也算已中，未满次数且未中的人单列。包含继承起点，不能当作官方概率。',
      '人數按本池抽數統計。提前抽中也算已中，未滿次數且未中的人單列。包含繼承起點，不能當作官方機率。',
      'ガチャごとの人数です。早く入手して終了した場合は獲得、上限前の未獲得は途中です。引継ぎを含むため公式確率とは異なります。')));
    if(match.unknown)panel.append($('<p class="text-sm"></p>').text(people(match.unknown)+
      words('缺少完整记录，未计入。','缺少完整紀錄，未計入。','は記録不足のため集計外です。')));
    panel.append($('<a></a>').attr('href',rank('A13',group)).text(words(
      '同池投入与出金表现','同池投入與出金表現','同じガチャの回数と結果')));
    line.append(panel);
  }else if(!row.best){
    copy.append($('<a></a>').attr('href',rank('A05',group))
      .text(words('首次位置待核，先看命中率','首次位置待核，先看命中率','初回位置は未確認。獲得率を見る')));
  }
  host.append(line);
}

// Bind verified periods to the existing report links. Dates on a player's
// report describe the samples; keep them separate from publisher schedules.
export function poolContent($, root, calendar, lang, home=false) {
  if(!calendar) return;
  const words=(cn,tw,jp)=>lang==='ja-JP'?jp:lang==='zh-TW'?tw:cn;
  const labels={
    next:words('即将开放','即將開放','開催予定'),update:words('更新日','更新日','更新日'),
    active:words('进行中','進行中','開催中'),closed:words('已结束','已結束','終了'),
    announced:words('新池预告','新池預告','開催予告'),conflict:words('时间待核','時間待核','日程確認中')
  };
  const scope=words('观测日程','觀測日程','観測スケジュール');
  const after=words('更新后','更新後','更新後');
  const until=words('截止','截止','まで');
  const fmt=(s)=>s.length===10?s+' '+after:s.slice(0,16).replace('T',' ');
  const period=e=>{
    if(!e.through||!e.start)return words('具体时间待核','具體時間待核','日時確認中');
    const range=fmt(e.start)+' – '+fmt(e.through)+' '+until+' (UTC+'+Number(e.through.slice(20,22))+')';
    const minutes=Math.ceil((Date.parse(e.through)-Date.now())/60000);
    if(e.phase!=='active'||!(minutes>0))return range;
    const left=minutes>=1440?Math.floor(minutes/1440)+words(' 天 ',' 天 ','日 ')+
      Math.floor(minutes%1440/60)+words(' 小时',' 小時','時間'):
      Math.floor(minutes/60)+words(' 小时 ',' 小時 ','時間 ')+minutes%60+words(' 分钟',' 分鐘','分');
    return range+' · '+words('还剩约 ','還剩約 ','残り約 ')+left;
  };
  const menu=$('#menus a[href^="/draws"]').first().attr('href');
  const build=(e)=>{
    if(!e.id||!e.through||!e.start||!['active','closed','update'].includes(e.phase))return;
    const q=new URLSearchParams({region:calendar.region,period:'0',source:'12',type:String(e.kind),pool:String(e.id)});
    if(lang!=='zh-CN') q.set('lang',lang);
    const end=calendar.lastClosed;
    if(!end||end<e.start.slice(0,10)) return;
    q.set('from',e.start.slice(0,10));
    q.set('day',end<e.through.slice(0,10)?end:e.through.slice(0,10));
    return '/draws?'+q.toString()+'#draws';
  };
  // Empty and unavailable are different. Keep unpublished dates and
  // separate markets out of the participant count.
  const availability=e=>{
    if(home||!e.occurrence||!['active','closed','update'].includes(e.phase))return '';
    if(e.market!==calendar.region)return words('此区的开池时间单列，不混算其他区的抽数。','此區的開池時間單列，不混算其他區的抽數。','地域別の日程です。他地域のガチャ回数は合算しません。');
    if(!e.version||!e.through||!e.start)return words('池期或规则仍待核对。','池期或規則仍待核對。','開催期間・ルールを確認中です。');
    if(!calendar.firsts)return words('暂时无法读取参榜记录。','暫時無法讀取參榜紀錄。','参加記録を取得できません。');
    if(calendar.firsts.has([e.kind,e.id,e.occurrence].join('/')))return '';
    if(!calendar.lastClosed||e.start.slice(0,10)>calendar.lastClosed)return words('等待首日结算。','等候首日結算。','初日の集計待ちです。');
    return words('本期还没有可核对的参榜记录。','本期還沒有可核對的參榜紀錄。','今回の集計対象となる参加記録はまだありません。');
  };
  const panel=$('<details class="not-prose"></details>').attr('id','observation-schedule');
  panel.append($('<summary></summary>').text(scope));
  const list=$('<ul class="du-list"></ul>');
  const titles=new Map(),firsts=$('<ul class="du-list not-prose"></ul>');
  if(!home) root.find('.banner-grid article').each((_,n)=>{
    const entry=$(n);
    const url=entry.find('a[href]').first().attr('href');
    if(!url?.startsWith('/draws?'))return;
    const q=new URL(url,'http://localhost').searchParams;
    const id=Number(q.get('pool')),kind=Number(q.get('type'));
    const localName=entry.find('strong').first().text().replace(/\s*›$/,'');
    titles.set(kind+'/'+id,localName);
    const events=calendar.events.filter(e=>e.id===id&&e.kind===kind&&e.start&&e.through);
    const day=q.get('day');
    const from=q.get('from')||(day&&Number(q.get('period'))>0?
      new Date(Date.parse(day)-(Number(q.get('period'))-1)*86400000).toISOString().slice(0,10):'');
    const valid=events.filter(e=>(!day||e.start.slice(0,10)<=day)&&(!from||e.through.slice(0,10)>=from));
    if(valid.length!==1) return;
    const event=valid[0];
    poolFirsts($,firsts,event,calendar,localName||event.name,lang,words);
    entry.find('> a.text-link').remove();
    entry.find('> small').filter((_,el)=>/^(活动期|活動期|開催期間)/.test($(el).text())).remove();
    entry.append($('<small></small>').text(period(event)));
    if(availability(event))entry.append($('<div class="text-sm"></div>').text(availability(event)));
    const href=build(event);
    if(href) entry.append($('<a class="text-link"></a>').attr('href',href)
      .text(words('看活动期间','看活動期間','開催期間で見る')));
  });
  if(firsts.children().length){
    const anchor=root.find('.banner-grid').first();
    firsts.prepend($('<li class="p-3 text-sm"></li>').text(words(
      '首次五星 · 自愿参榜账号的整期记录，独立于上方日期筛选',
      '首次五星 · 自願參榜帳號的整期紀錄，獨立於上方日期篩選',
      '最初の★5 · 参加アカウントの全開催期間を集計。上の日付指定とは別です。')));
    anchor.after(firsts);
  }
  for (const e of calendar.events.toSorted((a,b)=>(a.phase==='closed')-(b.phase==='closed'))) {
    if(home&&e.phase==='closed') continue;
    const row=$('<li class="du-list-row"></li>');
    row.append($('<span class="du-badge du-badge-soft whitespace-nowrap"></span>').text(labels[e.phase]));
    const content=$('<div class="min-w-0"></div>');
    const title=titles.get(e.kind+'/'+e.id)||e.name;
    const url=build(e);
    const item=url?$('<a></a>').attr('href',url):$('<strong></strong>');
    const market=e.market==='tw'?words('台服','台服','台湾'):e.market==='kr'?words('韩服','韓服','韓国'):'';
    item.text((market?market+' · ':'')+title);
    content.append(item);
    if(e.target) content.append($('<span></span>').text(' · '+e.target));
    content.append($('<small class="block"></small>').text(period(e)));
    if(e.targets&&!home&&e.market===calendar.region){
      const four=e.targets.group.map(id=>calendar.rewardNames?.[id]);
      if(four.length&&four.every(Boolean))content.append($('<small class="block"></small>').text(
        words('四星提升 · ','四星提升 · ','★4 ピックアップ · ')+four.join('、')));
    }
    if(availability(e))content.append($('<div class="text-sm"></div>').text(availability(e)));
    content.append($('<small class="block"></small>').text(e.sources.join(' · ')));
    row.append(content);
    list.append(row);
  }
  if (!list.children().length && home) return;
  if (!list.children().length) {
    panel.append($('<p></p>').text(words('尚无可核实的本服池期。下方日期仅表示公开抽取记录。','尚無可核實的本服池期。下方日期僅表示公開抽取記錄。','開催日程が未確認のため、公開記録の対象日を表示します。')));
  } else {
    panel.append(list);
    const upcoming=calendar.events.filter(e=>['announced','next'].includes(e.phase));
    const current=calendar.events.filter(e=>e.phase==='active');
    const brief=[...new Set((upcoming.length?upcoming:current).map(e=>e.target||e.name))];
    if(brief.length) panel.children('summary').text(scope+' · '+(upcoming.length?labels.announced:labels.active)+' · '+brief.join(' / '));
  }
  if(calendar.region==='global'&&calendar.events.length)
    panel.append($('<p class="text-sm"></p>').text(words('国际服日报合并统计。台服与韩服日程分列，不用于反推玩家地区。','國際服日報合併統計。台服與韓服日程分列，不用於反推玩家地區。','国際版の集計は共通です。台湾・韓国の日程は別表示で、地域の推定には使いません。')));
  if (calendar.stale)
    panel.append($('<p class="text-sm"></p>').text(words('资料更新暂缓，沿用上次核对结果。','資料更新暫緩，沿用上次核對結果。','更新保留中。前回の確認結果を表示しています。')));
  if (home) {
    if (menu) panel.append($('<a></a>').attr('href',menu).text(words('查看本服抽卡统计','查看本服抽卡統計','観測記録を見る')));
    root.append(panel);
  } else if(root.find('.banners .panel-title').length) root.find('.banners .panel-title').first().after(panel);
  else root.find('.scope').first().after(panel);
}
