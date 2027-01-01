// shadcn/ui · MIT © 2023 shadcn (../shadcn/LICENSE)
// https://github.com/shadcn-ui/ui/tree/main/apps/v4/registry/new-york-v4/ui
// item.tsx, badge.tsx, separator.tsx, empty.tsx, tabs.tsx. Map registry slots to
// server-rendered elements, retaining native links, dt/dd, list and summary
// semantics. Use Mizuki tokens and allow long descriptions to wrap in full.

const group='group/item-group flex flex-col min-w-0 not-prose my-3';
const item='group/item flex flex-wrap items-center rounded-md border border-transparent text-sm transition-colors duration-100 outline-none focus-visible:border-ring focus-visible:ring-[3px] focus-visible:ring-ring/50 gap-2.5 py-3 min-w-0 not-prose';
const body='flex flex-1 flex-col gap-1 min-w-0 wrap-anywhere';
const title='flex w-fit items-center gap-2 text-sm leading-snug font-medium max-w-full flex-wrap wrap-anywhere';
const description='text-sm leading-normal font-normal text-muted-foreground wrap-anywhere';
const actions='flex items-center gap-2 flex-wrap max-w-full';
const badge='inline-flex w-fit items-center justify-center gap-1 rounded-full border border-border text-foreground px-2 py-0.5 text-xs font-medium max-w-full wrap-anywhere';
const excluded='table,[data-slot=table-container],#axes,.segment,.stat-card,.control-sheet,.filters,.map-pane,[data-map],.tool-form,[data-crafting],[data-try-build]';

function slot(el,name,classes) {
  return el.attr('data-slot',name).addClass(classes);
}

function rows(list) {
  slot(list,'item-group',group+' list-none p-0 divide-y divide-border');
  if (list.is('ol,ul')) list.attr('role','list');
  const lines=list.children('li,div').removeClass('gap-2 py-2 du-list-row');
  return slot(lines,'item',item+' tabular-nums');
}

function divider($) {
  return $('<div data-slot="item-separator" data-orientation="horizontal" aria-hidden="true" class="my-0 h-px w-full shrink-0 bg-border"></div>');
}

function placeholders($,scope) {
  scope.find('.empty').each((_,el)=>{
    const box=$(el);
    if (box.closest(excluded).length || box.attr('data-slot')) return;
    const head=box.children('div').first();
    if (!head.children('strong').length) return;
    slot(box,'empty','not-prose flex min-w-0 flex-1 flex-col items-center justify-center gap-6 rounded-lg border-dashed p-6 text-center text-balance');
    slot(head,'empty-header','flex max-w-sm flex-col items-center gap-2 text-center');
    slot(head.children('strong'),'empty-title','text-lg font-medium tracking-tight');
    slot(head.children('p'),'empty-description','text-sm/relaxed text-muted-foreground');
  });
}

function talents($,scope,t) {
  const panel=scope.find('#talents');
  const lists=panel.find('ol.talent-lines');
  if (lists.length) {
    // The former CSS axis disappeared during SSR. Keep the denominator rule.
    panel.children('p.note').each((_,el)=>{
      const note=$(el);
      if (note.children().length) return;
      const text=note.text();
      const trimmed=text.replace(/(?:点位从左到右为 0 至 100%|點位從左到右為 0 至 100%|左端は0%、右端は100%です)\s*$/u,'');
      if (text!==trimmed) note.text(trimmed);
    });
    lists.each((_,el)=>{
      const list=$(el);
      rows(list).each((_,li)=>{
        const line=$(li), label=line.children('span').first(), score=line.children('.talent-score');
        if (!score.length || label.is('.talent-score')) return;
        line.children('.talent-axis[aria-hidden=true]:empty').remove();
        slot(label,'item-content',body);
        slot(label.children('a,b'),'item-title',title);
        slot(label.children('small'),'item-description',description);
        slot(score,'item-content','flex flex-col items-end gap-1 shrink-0 tabular-nums');
        score.children('b').addClass('font-semibold text-base leading-snug');
        const count=score.children('small').addClass('text-xs text-muted-foreground');
        if (!count.children().length && /^[\d,]+\s*\/\s*[\d,]+$/.test(count.text().trim()))
          count.append(t(' 只',' 隻',' 匹'));
      });
    });
  }

  const labor=scope.find('#labor');
  const missing=labor.children('p.job-absent');
  const suffix=t(' · 当前范围没有这个工种的评分',' · 目前範圍沒有這個工種的評分',' · この条件では評価未取得');
  // Preserve each #work-N destination when several jobs share the same state.
  if (missing.length && missing.toArray().every(n=>!$(n).children().length && $(n).text().endsWith(suffix))) {
    const block=slot($('<div></div>'),'item',item);
    missing.first().before(block);
    block.append(slot($('<span></span>'),'item-title',title).text(t('暂无评分的工种','暫無評分的工種','評価未取得の作業')));
    const names=slot($('<div></div>'),'item-actions',actions);
    block.append(names);
    missing.each((_,n)=>{
      const name=$(n);
      name.text(name.text().slice(0,-suffix.length));
      names.append(slot(name.removeClass('text-sm'),'badge',badge+' m-0 scroll-mt-24'));
    });
  }
  const legend=labor.children('.labor-legend');
  slot(legend,'item-header','flex flex-wrap items-center justify-between gap-2 text-sm my-3');
  legend.children('span').each((_,n)=>{
    const label=$(n);
    if (!label.children().length && ['分数从低到高，点越大占比越高','分數由低至高，點越大佔比越高','左から右へ高得点、点の大きさは割合'].includes(label.text()))
      label.text(t('全部工种的实测分数范围','全部工種的實測分數範圍','全作業の実測スコア範囲'));
  });
  labor.find('details.job-result').each((_,el)=>{
    const job=$(el), head=job.children('summary');
    head.addClass('not-prose min-w-0 tabular-nums');
    head.children('img').addClass('shrink-0 size-9');
    const label=head.children('.job-caption'), score=head.children('.job-mean');
    slot(label.removeClass('flex-wrap gap-2 items-center'),'item-content',body+' min-w-14').removeClass('min-w-0');
    slot(label.children('b'),'item-title',title);
    slot(label.children('small'),'item-description',description);
    slot(score.removeClass('gap-2 flex-wrap items-center'),'item-actions','flex flex-wrap items-baseline justify-end gap-x-2 max-w-full w-24');
    score.children('small').last().addClass('basis-full text-end text-xs text-muted-foreground');
    job.find('.job-detail>p.note').each((_,n)=>{
      const note=$(n);
      if (note.children().length) return;
      const match=/^(.+?)\s+([\d,.]+%\s*·\s*[\d,]+\s*\/\s*[\d,]+)$/.exec(note.text());
      if (match) note.text(match[1]+' ').append($('<span class="inline-block tabular-nums"></span>').text(match[2]));
    });
    job.find('ol.job-exact').each((_,ol)=>{
      const list=rows($(ol).removeClass('du-list'));
      slot(list.children('b'),'item-title',title+' flex-1');
      list.children('small').addClass('min-w-14 text-end text-sm text-muted-foreground');
    });
  });
}

// Keep the original radio group, native arrow keys and labels. A separate
// named peer for each server category controls exactly one result without JS.
const traits={
  'trait-0':['peer/all','peer-checked/all:bg-brand-soft peer-checked/all:text-foreground peer-focus-visible/all:ring-2','peer-checked/all:block'],
  'trait-2':['peer/flash','peer-checked/flash:bg-brand-soft peer-checked/flash:text-foreground peer-focus-visible/flash:ring-2','peer-checked/flash:block'],
  'trait-3':['peer/dual','peer-checked/dual:bg-brand-soft peer-checked/dual:text-foreground peer-focus-visible/dual:ring-2','peer-checked/dual:block'],
  'trait-5':['peer/star','peer-checked/star:bg-brand-soft peer-checked/star:text-foreground peer-focus-visible/star:ring-2','peer-checked/star:block']
};

function rainbow($,scope) {
  const tabs=scope.find('#rainbow > fieldset.trait-tabs');
  const choices=tabs.children('input[type=radio][name=trait]');
  if (!choices.length || choices.filter('[checked]').length!==1 ||
      choices.length!==tabs.children('.trait-content').length) return;
  if (!choices.toArray().every(n=>Object.hasOwn(traits,n.attribs.id) &&
    $(n).next('label').attr('for')===n.attribs.id && $(n).next().next('.trait-content').length)) return;
  slot(tabs,'tabs-list','group/tabs-list not-prose min-w-0 flex flex-wrap items-center gap-1 p-0 my-3');
  tabs.children('legend').addClass('sr-only');
  choices.each((_,n)=>{
    const radio=$(n), label=radio.next('label'), pane=label.next('.trait-content');
    const [peer,selected,visible]=traits[n.attribs.id];
    radio.removeClass('du-radio').addClass('sr-only '+peer);
    slot(label,'tabs-trigger','relative inline-flex grow basis-2/5 sm:basis-0 items-center justify-center gap-1.5 cursor-pointer rounded-md border border-transparent px-2 py-2 text-sm font-medium text-muted-foreground ring-ring '+selected);
    slot(pane,'tabs-content','order-last basis-full min-w-0 hidden '+visible);
  });
  tabs.find('.readings').addClass('flex flex-wrap gap-x-4 gap-y-2 my-3 tabular-nums text-sm');
  tabs.find('.traits').each((_,node)=>{
    const block=$(node), head=block.children('.trait-head'), lines=block.children('.trait');
    if (!lines.length || !lines.toArray().every(line=>$(line).children('[data-head]').length===3)) return;
    slot(block,'item-group',group+' divide-y divide-border');
    head.addClass('hidden md:grid grid-cols-4 gap-2 py-2 text-sm text-muted-foreground');
    slot(lines,'item','group/item grid grid-cols-2 md:grid-cols-4 items-center gap-2 py-3 text-sm tabular-nums');
    const names=slot(lines.children('span:first-child'),'item-content',body);
    slot(names.children('b'),'item-title',title);
    names.children('small').addClass('text-xs text-muted-foreground');
    lines.children('[data-head]').each((_,el)=>{
      const value=$(el);
      if (!value.children('small').length) value.prepend($('<small class="block md:sr-only text-xs text-muted-foreground"></small>').text(value.attr('data-head')));
    });
  });
}

function distributions($,scope,t) {
  scope.find('#grades .readings,#crowns .readings,#rainbow .trait-scope').addClass('not-prose flex flex-wrap items-baseline gap-x-4 gap-y-1 text-sm my-3');
  scope.find('#grades .grades,#crowns .tiers').each((_,el)=>{
    const list=$(el);
    const lines=rows(list);
    slot(lines.children('b'),'item-title',title+' flex-1');
    if (list.hasClass('grades')) {
      lines.children('strong').each((_,v)=>{
        const count=$(v);
        if (!count.children().length && /^[\d,]+$/.test(count.text())) count.append(t(' 只',' 隻',' 匹'));
      });
      lines.children('span').addClass('text-end min-w-14 text-muted-foreground');
    } else {
      lines.children('span:first-of-type').addClass('text-muted-foreground');
      lines.children('span:last-of-type').removeClass('ml-auto').addClass('min-w-14 text-end font-medium');
    }
  });
  scope.find('figure.quantity[data-quantity] > figcaption').each((_,el)=>{
    const fig=$(el);
    // The converted bubble chart uses category buttons and a linear x scale.
    fig.children('.q-scale').filter((_,n)=>!$(n).children().length && /对数刻度|對數刻度|対数目盛/u.test($(n).text())).remove();
    fig.children('span').each((_,node)=>{
      const hint=$(node);
      if (!hint.children().length && /选一行看明细|選一列看明細|各行で内訳/u.test(hint.text()))
        hint.text(t('横轴是每份日报的只数，点越大，日报越多。选择类别查看明细。','橫軸是每份日報的隻數，點越大，日報越多。選擇類別查看明細。','横軸は日報ごとの匹数です。点が大きいほど日報が多く、種類を選ぶと内訳を確認できます。'));
    });
  });
}

function records($,scope) {
  scope.find('.draw-history,.hour-table,.draw-lists ul').each((_,ul)=>{
    const list=$(ul);
    const lines=rows(list);
    slot(lines.children(':first-child'),'item-title',title);
    if (list.hasClass('draw-history') || list.hasClass('hour-table')) {
      lines.children('strong').addClass('min-w-12');
      lines.children('span:nth-child(2)').addClass('font-medium');
      lines.children('.hour-mix,span:nth-child(3)').addClass('text-muted-foreground');
      if (list.hasClass('draw-history')) lines.children('span:last-child').addClass('ms-auto text-muted-foreground');
    } else {
      lines.children('b,strong').addClass('ms-auto');
      lines.children('small').addClass('text-sm text-muted-foreground');
    }
  });
  scope.find('.draw-atlas').each((_,el)=>{
    const list=$(el);
    slot(list.removeClass('grid grid-cols-1 md:grid-cols-2 gap-2'),'item-group',group);
    list.children('.atlas-draw-row').each((i,n)=>{
      const row=$(n), link=row.children('a').first();
      if (i && !row.prev('[data-slot=item-separator]').length) row.before(divider($));
      slot(row.removeClass('gap-2'),'item',item+' tabular-nums');
      link.removeClass('flex-wrap').addClass('wrap-anywhere');
      const label=link.children('span:not(.draw-thumb)').first();
      slot(label,'item-content',body);
      slot(label.children('strong').removeClass('block'),'item-title',title);
      slot(label.children('small'),'item-description',description);
      link.children('.draw-thumb').addClass('size-10 shrink-0');
      link.children('b').addClass('shrink-0 text-end');
    });
  });
  const weekly=scope.find('#weekly .weekly-list');
  weekly.removeClass('xl:grid-cols-3');
  slot(weekly.children('a'),'item',item+' px-3 border-border no-styling');
  weekly.children('a').children('img').addClass('size-14 shrink-0');
  const label=slot(weekly.children('a').children('span'),'item-content',body);
  slot(label.children('b'),'item-title',title);
  slot(label.children('small'),'item-description',description);
  label.children('strong').addClass('text-base font-semibold tabular-nums');
  scope.find('.week-compare > a').each((_,a)=>{
    const line=$(a);
    slot(line,'item',item+' px-3 border-border no-styling');
    line.children('span').addClass('text-muted-foreground');
    line.children('small').addClass('basis-full text-sm text-muted-foreground');
    const count=line.children('strong').first();
    if (count.length) {
      const suffix=count.get(0).nextSibling;
      const value=$('<span class="basis-full tabular-nums"></span>');
      count.before(value);
      value.append(count.addClass('me-1 text-lg'));
      if (suffix?.type==='text') value.append(suffix);
    }
  });
  scope.find('#species .tile-facts,#species .tile-actions').addClass('flex items-center flex-wrap gap-x-3 gap-y-1 text-sm');
  scope.find('#species .tile-actions>a:not(.atlas-action)').addClass('py-1');
  scope.find('#species .tiles').removeClass('xl:grid-cols-3');
  scope.find('#species .tile>a.pet').removeClass('p-3 gap-3').addClass('p-0 gap-2');
  scope.find('#species .tile .avatar').addClass('flex flex-col items-center shrink-0 gap-1 text-xs text-muted-foreground');
  scope.find('#species .tile .avatar>img').addClass('size-12');
  scope.find('#species .tile .pet-name').removeClass('gap-2').addClass('gap-1 flex-1 min-w-0 wrap-anywhere');
  scope.find('#species .pet-name>span').removeClass('block').addClass('inline-flex flex-wrap items-center gap-1 text-xs text-muted-foreground wrap-anywhere');
  scope.find('#species .tile .pet-n').addClass('inline-flex items-baseline gap-1 shrink-0 tabular-nums');
  scope.find('#species .tile .pet-name>strong').addClass('basis-full');
}

function eggs($,scope) {
  scope.find('#outcomes > h3').addClass('flex flex-wrap items-baseline gap-x-3 gap-y-1');
  scope.find('#outcomes > h3 > small').addClass('text-sm text-muted-foreground font-normal');
  scope.find('#outcomes .outcome-row').each((_,el)=>{
    const line=slot($(el).removeClass('gap-2 py-2'),'item',item+' border-b-border');
    slot(line.children('a').first(),'item-title',title+' basis-full');
    line.children('span').addClass('tabular-nums');
    slot(line.children('div').removeClass('ml-auto'),'item-actions',actions+' basis-full gap-x-4');
  });
  scope.find('#modifiers .egg-row').each((_,el)=>{
    const line=slot($(el).removeClass('gap-2 py-2'),'item',item+' border-b-border');
    slot(line.children('strong'),'item-title',title+' grow');
    line.children('[data-head]').addClass('inline-flex items-baseline tabular-nums');
    line.find('[data-head] small').addClass('text-xs text-muted-foreground');
  });
  scope.find('#eggs .egg-grid').removeClass('xl:grid-cols-3');
  scope.find('#eggs .egg-tile').each((_,el)=>{
    const egg=slot($(el),'item',item+' px-3 border-border no-styling content-start');
    slot(egg.children('strong'),'item-title',title+' basis-full');
    egg.children('strong').children('small').addClass('font-normal text-muted-foreground');
    slot(egg.children('.fledglings'),'item-actions',actions+' basis-full');
    slot(egg.children('.yield'),'item-description',description+' basis-full');
  });
}

// shadcn/ui item.tsx, card.tsx and field.tsx. Use the container of each
// calculator (not the combined width of the two sidebars) for wrapping.
// Keep existing form names, related fragment ids and the local checklist DOM.
const smallGrid='not-prose grid w-full min-w-0 gap-3 grid-cols-[repeat(auto-fit,minmax(min(100%,10rem),1fr))]';
const largeGrid='not-prose grid w-full min-w-0 gap-3 grid-cols-[repeat(auto-fit,minmax(min(100%,15rem),1fr))]';
const toolCard='flex flex-col min-w-0 gap-3 rounded-xl border border-border bg-card p-4 text-card-foreground shadow-sm not-prose';
function calculator($,scope) {
  const entries=scope.find('#entries');
  if(!entries.length)return;
  const inside=selector=>entries.find(selector).filter((_,n)=>!$(n).closest('table,[data-map],.map-scene').length);
  inside('dl').filter((_,el)=>!$(el).is('[data-slot]')&&!!$(el).find('>div>dt').length).each((_,el)=>{
    const list=$(el), desc=rows(list);
    slot(desc.children('dt'),'item-title',title+' text-muted-foreground grow basis-24');
    slot(desc.children('dd'),'item-description',description+' m-0 text-end text-foreground tabular-nums basis-28 grow');
    desc.children('dd').find('a').addClass('wrap-anywhere');
  });
  // Fields in the slot must stay associated with their label and legend.
  inside('.iv-pet,.bench-settings,.blend-stocks,.strike-controls,.ink-settings,.ride-conditions,.bin-search,.yard-select,.roster-shelf .roster-controls').addClass(smallGrid+' my-2 items-end');
  inside('.tool-form fieldset>div.grid').removeClass('grid-cols-1 sm:grid-cols-2 xl:grid-cols-3').addClass(smallGrid);
  inside('.tool-form fieldset>.iv-values>div').addClass('flex flex-col gap-2 min-w-0');
  inside('form label:has(input:not([type=checkbox],[type=hidden],[type=radio])),form label:has(select)').each((_,el)=>{
    const field=$(el);
    if(field.closest('[data-slot=table-container],.lookup,.cal,.filter-tabs,.segment,.stock-grid').length||
       field.find('input:not([type=hidden]),select').length!==1)return;
    field.removeClass('flex-wrap items-center gap-2');
    slot(field,'field','group/field flex flex-col gap-1.5 min-w-0 items-start grow basis-36 text-sm');
    // In an axis pair the flex direction is vertical: a 9rem label
    // basis reserves 9rem of blank height for each input instead of width.
    if(field.parent().hasClass('flex-col'))field.removeClass('basis-36 grow');
    field.children('span').first().addClass('text-sm font-medium');
    field.find('input,select').addClass('w-full');
  });
  inside('form fieldset legend').addClass('text-sm text-wrap max-w-full');
  inside('.draft-btn,.yard-pair,.mark-types,.match-mode,.agenda-readout,.agenda-row,.shop-checks,.travel-group li>div:first-child,.ride-list nav,.agenda-clock').addClass(actions+' my-2');
  inside('.draft-btn a,.ride-list nav a,.yard-pair>a,.mark-roles section>a').addClass('du-btn du-btn-sm no-styling');
  inside('.hit-line header,.daily-quotes header,.catch-result header,.soul-panel header,.heal-comparison header,.name-strip header').addClass(actions+' justify-between my-2 font-semibold');
  inside('.daily-quotes header h3').addClass('m-0');
  inside('.hit-line header small,.daily-quotes time').addClass('text-sm text-muted-foreground');
  inside('.agenda-row').addClass('justify-between border-b border-border py-1 tabular-nums');
  inside('.agenda-note,.iv-evidence,.agenda-tide,.client-report,.rate-aside,.wish-prose').addClass('not-prose my-3 leading-relaxed text-sm');
  inside('.agenda-tide p,.iv-evidence p,.wish-prose p').addClass('my-2');
  inside('.iv-evidence p,.agenda-note').addClass(actions);
  inside('.shop-sr').addClass('sr-only');
  inside('.shop-tabs,.heal-comparison,.mark-roles,.travel-rewards,.agenda-columns,.lab-slots,.soul-grid').addClass(largeGrid+' my-4');
  inside('.shop-tabs>a,.mark-roles>section,.heal-comparison>article,.lab-slots>section,.soul-grid>article,.hit-line,.name-strip')
    .each((_,el)=>slot($(el),'card',toolCard+' my-2'));
  inside('.shop-tabs>a').addClass('no-styling');
  inside('.shop-tabs>a[aria-current],.shop-tabs>a.active').addClass('bg-brand-soft');
  inside('.heal-comparison p,.mark-roles h4,.mark-roles p').addClass('m-0');
  inside('.heal-comparison strong').addClass('text-lg tabular-nums');
  inside('.heal-comparison nav,.soul-panel nav').addClass('mt-auto mb-0');
  inside('.wish-act,.agenda-note,.agenda-done,.hit-line,.rate-readout,.catch-steps,.iv-reading').addClass('tabular-nums');
  inside('.wish-pair').addClass(largeGrid+' items-start my-4');
  inside('.rate-cards,.match-eight').addClass(smallGrid+' my-3 list-none p-0');
  inside('.rate-cards a,.match-eight li').each((_,n)=>slot($(n),'item',item+' no-styling justify-between border-border px-3 tabular-nums'));
  inside('.match-eight small,.roster-lead').each((_,n)=>slot($(n),'badge',badge));
  inside('.pulse-nodes').addClass(actions+' not-prose list-none py-2 px-0');
  inside('.pulse-mark>a').addClass('du-btn du-btn-sm du-btn-circle no-styling tabular-nums');
  inside('.pulse-mark>a[aria-current],.pulse-mark.selected>a').addClass('du-btn-primary');
  inside('.catch-steps').addClass('not-prose list-decimal list-inside space-y-2 my-3 py-1 px-0');
  inside('.catch-steps b').addClass('ms-3');
  inside('.catch-steps small').addClass('ms-3 text-sm text-muted-foreground');
  inside('.travel-group ul,.travel-rewards ol,.isle-list,.ride-list,.sale-list').each((_,el)=>{
    const list=$(el);
    if(!list.is('ul,ol'))return;
    rows(list);
  });
  inside('.ride-list>li>div').addClass(actions+' grow basis-24');
  inside('.ride-list>li>div>small').addClass('text-sm text-muted-foreground');
  inside('.sale-list>li>a').addClass(item+' no-styling w-full py-0 justify-between');
  inside('.sale-list>li>a>span').addClass('flex flex-col gap-1 basis-16 min-w-0 grow text-sm');
  inside('.sale-list small').addClass('text-muted-foreground');
  inside('.stock-grid').removeClass('grid-cols-1 sm:grid-cols-2 xl:grid-cols-3').addClass(largeGrid);
  inside('.mark-gallery,.roster-actors,.roster-choices,.gene-pets').addClass(actions+' not-prose my-2');
  inside('.roster-actors>span,.roster-choices>span').addClass(actions);
  const units=inside('a.teammate,.gene-pets>a');
  slot(units,'item',item+' no-styling py-1 gap-2');
  units.each((_,el)=>{
    const link=$(el);
    if(!link.find('img').length){
      const href=link.attr('href')||'';
      if(!href.startsWith('/atlas?'))return;
      const params=new URLSearchParams(href.split('?')[1].split('#')[0]),id=params.get('entry');
      const part={hero:'/game/portraits/',kibo:'/icons/'}[params.get('book')];
      if(!part||!/^\d{5,9}$/.test(id))return;
      link.prepend($('<img alt="" width="40" height="40" loading="lazy" data-optional-art>').attr('src',part+id+'.webp'));
    }
  });
  slot(units.children('img'),'item-media','size-10 object-contain shrink-0 no-lightbox my-0');
  slot(units.children('span'),'item-title',title);
  units.find('small').addClass('text-muted-foreground');
  // Lucian 426 data summary and 098 counter, one accessible link per axis.
  inside('.iv-matches').each((_,node)=>{
    const host=$(node),axes=host.children('a.iv-reading');
    if(!axes.length)return;
    host.addClass('u426-cd not-prose').attr('data-size',axes.length);
    axes.addClass('stat-card u426-c no-styling');
    axes.children('span').attr('data-slot','stat-label');
    axes.children('strong').attr('data-metric','').addClass('u426-n');
  });
  inside('.iv-tracks').addClass(largeGrid+' my-3');
  inside('.iv-track').each((_,node)=>{
    const panel=slot($(node),'card',toolCard);
    slot(panel.children('h4'),'card-title','leading-none font-semibold my-0');
    const list=panel.children('ol');
    const lines=rows(list);
    const target=panel.children('p');
    const grade=target.children('span').text().trim().match(/(?:^|\s)(SSS|SS|S|A|B|C|D|E|F)$/)?.[1];
    lines.addClass('justify-between px-2').removeClass('py-3').addClass('py-1.5');
    slot(lines.children('span'),'item-title',title);
    lines.filter((_,el)=>$(el).children('span').text().trim()===grade).addClass('bg-brand-soft font-semibold');
    slot(target,'card-footer',actions+' m-0 justify-between pt-2 border-t border-border font-medium tabular-nums');
  });
}

function atlas($,scope) {
  const entry=scope.find('.atlas #entries').first();
  if (!entry.children('.atlas-return').length || !entry.children('.atlas-focus').length) return;
  const back=entry.children('.atlas-return').first();
  const book=new URLSearchParams((back.find('a').first().attr('href')||'').split('?')[1]?.split('#')[0]).get('book');
  if (!book || ['tools','map','field'].includes(book)) return;
  slot(back,'item-actions',actions+' not-prose justify-between my-3');
  const focus=entry.children('.atlas-focus');
  slot(focus,'item',item+' my-3');
  focus.children('.atlas-media').addClass('my-0 w-full max-w-48 shrink-0 mx-auto');
  focus.children('.atlas-media').children('img').addClass('mx-auto');
  slot(focus.children('div'),'item-content',body+' w-full').removeClass('flex-1').addClass('grow basis-52');
  focus.children('div').children('h2').addClass('text-xl font-semibold');
  focus.find('p.atlas-meta').addClass('m-0 flex flex-wrap items-center gap-1 text-sm');
  entry.find('.atlas-skill>summary>img').addClass('inline-block align-middle me-2 my-0');
  entry.find('dl.atlas-facts,dl.iv-baseline').each((_,el)=>{
    const facts=$(el);
    if (facts.closest(excluded).length) return;
    const lines=rows(facts);
    slot(lines.children('dt'),'item-title',title+' basis-20 self-start text-muted-foreground');
    lines.children('dd').addClass('m-0 min-w-0 grow basis-32 wrap-anywhere leading-relaxed');
    if (facts.hasClass('iv-baseline')) {
      lines.children('dd').removeClass('basis-32').addClass('basis-16 text-end tabular-nums font-medium');
    }
  });
  entry.find('ul.atlas-notes').each((_,el)=>{
    const lines=rows($(el));
    slot(lines.children('a'),'item-title',title);
    slot(lines.children('small'),'badge',badge);
    slot(lines.children('span'),'item-description',description+' basis-full');
  });
  // Media comparison discovers neighbouring links around each cost. Preserve
  // the native order and never insert nodes between an edge and its endpoints.
  const stages=entry.children('#evolution').next('.stages');
  stages.addClass('not-prose my-4');
  stages.children('.atlas-cost').addClass('flex flex-wrap items-center gap-1 text-sm font-medium');
  stages.children('.atlas-cost').children('span').addClass('wrap-anywhere');
  entry.children('a[href]').addClass('inline-flex items-center gap-2 me-3 my-1 max-w-full wrap-anywhere');
  entry.children('p').each((_,el)=>{
    const line=$(el), links=line.children('a');
    if (links.length<2 || links.length!==line.children().length ||
      line.contents().toArray().some(child=>child.type==='text' && /[^\s·]/u.test(child.data))) return;
    slot(line,'item-group',group);
    line.contents().filter((_,node)=>node.type==='text').remove();
    slot(links,'item',item+' border-b-border wrap-anywhere');
  });
  entry.children('.source-jump').addClass('flex flex-col gap-1 text-sm wrap-anywhere');
  entry.find('.atlas-skill p>.source-credit,.reading-compare dd>.source-credit').addClass('block text-xs text-muted-foreground');
}

export function content($,root,path,lang) {
  if (!root.length || root.attr('data-daily')!==path) return;
  if (path==='/atlas') {
    atlas($,root);
    calculator($,root);
    return;
  }
  if (!['/wild','/hatch','/draws','/memory'].includes(path)) return;
  const t=(cn,tw,ja)=>lang==='ja-JP'?ja:lang==='zh-TW'?tw:cn;
  const scope=root.children('section.panel,div.pair');
  scope.find('.panel-title>h2').filter((_,el)=>!$(el).closest(excluded).length)
    .removeClass('flex-1').addClass('grow');
  placeholders($,scope);
  records($,scope);
  if (path==='/wild' || path==='/hatch') {
    const grade=slot(root.children('a.grade-link').removeClass('du-btn du-btn-sm h-auto py-1'),'item',item+' px-3 my-3 bg-brand-soft');
    grade.children('strong').addClass('basis-full');
    talents($,root,t);
    rainbow($,root);
    distributions($,root,t);
    if (path==='/hatch') eggs($,root);
  }
}
