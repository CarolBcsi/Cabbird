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
  const period=e=>e.through ? fmt(e.start)+' – '+fmt(e.through)+' '+until+' (UTC+'+Number(e.through.slice(20,22))+')':
    words('具体时间待核','具體時間待核','日時確認中');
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
  const panel=$('<details class="not-prose"></details>').attr('id','observation-schedule');
  panel.append($('<summary></summary>').text(scope));
  const list=$('<ul class="du-list"></ul>');
  const titles=new Map();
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
    const valid=events.filter(e=>!day||e.start.slice(0,10)<=day);
    if(valid.length!==1) return;
    const event=valid[0];
    entry.find('> a.text-link').remove();
    entry.find('> small').filter((_,el)=>/^(活动期|活動期|開催期間)/.test($(el).text())).remove();
    entry.append($('<small></small>').text(period(event)));
    const href=build(event);
    if(href) entry.append($('<a class="text-link"></a>').attr('href',href)
      .text(words('看活动期间','看活動期間','開催期間で見る')));
  });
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
