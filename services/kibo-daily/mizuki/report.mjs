// The service supplies the units, localized labels, raw figures and deep links.
// Keep the source rows available even before the chart library has loaded.
import {columnsFor,matrix} from './matrix.mjs';

function firstNumber(text) {
  const match=text.replaceAll(',','').match(/[\d.]+/);
  const value=match?Number(match[0]):NaN;
  return Number.isFinite(value)?value:null;
}

function quantity($, panel, graph) {
  const rows=panel.children('.q-detail'), labels=panel.children('label');
  if (!rows.length || labels.length!==rows.length) return;
  const caption=panel.find('figcaption b').text();
  const strip=$('<div class="du-tabs du-tabs-box gap-2 not-prose" data-switches></div>');
  const records=[];
  let peak=0;
  rows.each((i,el)=>{
    const part=$(el), label=labels.eq(i), id=label.attr('for');
    const points=[];
    part.find('dl>div').each((_,d)=>{
      const left=$(d).children('dt').text(),count=$(d).find('dd b').text(),rate=$(d).find('dd span').text();
      const x=firstNumber(left),y=firstNumber(count);
      if (x==null || y==null) return;
      peak=Math.max(peak,y);
      points.push({x,y,detail:[left,count,rate].join(' · ')});
    });
    if (!points.length || !id) return;
    records.push({id,points,part,label:label.find('span').first().text(),count:label.find('b').text()});
  });
  if(records.length!==rows.length) return;
  const data=records.map(({label,points},i)=>({
    label,data:points.map(p=>({...p,r:Math.max(4,14*Math.sqrt(p.y/Math.max(peak,1)))}))
  }));
  panel.children('input,label,.q-axes').remove();
  panel.attr('data-quantity','');
  const fig=panel.children('figcaption');
  fig.addClass('flex items-center flex-wrap gap-2 mb-2');
  fig.after(graph($,{kind:'bubble',datasets:data},caption),strip);
  for(const [index,{id,part,label,count}] of records.entries()) {
    strip.append($('<button type="button" class="du-tab"></button>')
      .attr({'aria-controls':id,'data-series':index,'aria-pressed':String(!index)})
      .text(label+' · '+count));
    part.attr({id,'data-frequency':''});
    part.find('.q-title,dl>div,dd').addClass('flex items-center flex-wrap gap-2');
    part.find('dl').addClass('du-list not-prose max-h-80 overflow-auto');
    part.find('dl>div').addClass('du-list-row justify-between');
  }
}

function ledger($, panel, graph) {
  const head=panel.find('thead tr').first(), rows=panel.find('tbody tr');
  if(!rows.length) return;
  panel.find('.plot').remove();
  panel.find('.book-tabs').addClass('flex gap-2 items-center flex-wrap not-prose my-4');
  panel.find('.book-tabs input').each((i,input)=>{
    const src=$(input), label=src.next('label');
    if (label.length) label.addClass('flex items-center gap-2 cursor-pointer').prepend(src);
  });
  const axis=[];
  rows.each((i,r)=>axis.push($(r).find('time').attr('datetime')||$(r).find('th a').text()));
  const labels=axis.reverse(), datasets=[];
  head.children('.amount,.category,.base').each((i,h)=>{
    const field=$(h), col=field.index();
    const mode=field.hasClass('base')?'sampling':field.hasClass('category')?'composition':'volume';
    const data=rows.get().map(tr=>firstNumber($(tr).children().eq(col).text())).reverse();
    datasets.push({label:field.text(),data,mode,hidden:mode!=='volume'});
  });
  if (datasets.length>0) panel.find('.book-tabs').after(graph($,{labels,datasets},panel.find('.ledger-scroll').attr('aria-label')||head.text()));
  panel.find('th time,.amount,.change').addClass('whitespace-nowrap');
}

function job($, entry, graph) {
  const label=entry.find('.job-caption b').text(), data=[];
  const list=entry.find('.job-exact li');
  list.each((_,node)=>{
    const item=$(node), x=firstNumber(item.find('b').text()), y=firstNumber(item.find('small').text());
    if (x!=null && y!=null)
      data.push({x,y,r:Math.max(3,Math.sqrt(y)*1.5),detail:item.children().map((_,c)=>$(c).text()).get().join(' · ')});
  });
  if (data.length && data.length===list.length) {
    entry.find('.job-points').remove();
    entry.find('.job-exact').before(graph($,{kind:'bubble',datasets:[{label,data}]},label));
  }
  entry.find('.job-caption,.job-mean,.job-exact li').addClass('flex flex-wrap gap-2 items-center');
  entry.find('.job-mean').addClass('ml-auto');
  entry.find('.job-exact').addClass('not-prose du-list max-h-64 overflow-auto');
  list.addClass('du-list-row');
}

export function report($,root,graph) {
  root.find('.quantity').each((_,p)=>quantity($,$(p),graph));
  root.find('.ledger').each((_,p)=>ledger($,$(p),graph));
  root.find('.job-result').each((_,p)=>job($,$(p),graph));
  root.find('.frequency-guide>div:first-child').addClass('grid grid-cols-[repeat(auto-fit,minmax(min(100%,10.5rem),1fr))] gap-2 my-4 not-prose');
  root.find('.frequency-guide>div:first-child>div').addClass('du-stat min-w-0 p-3');
  root.find('.frequency-guide>div:first-child>div>strong').addClass('du-stat-title whitespace-normal');
  root.find('.frequency-guide>div:first-child>div>span').addClass('du-stat-desc whitespace-normal');
  root.find('.frequency-guide>div:first-child>div>b').addClass('du-stat-value text-2xl');
  root.find('.frequency-guide>div:first-child>div>small').addClass('du-stat-desc whitespace-normal');
  root.find('.frequency-guide small b').addClass('whitespace-nowrap');
  root.find('.banner-grid').addClass('grid grid-cols-1 md:grid-cols-2 gap-4 my-4 not-prose');
  root.find('.banner-grid>article').addClass('du-card bg-base-200 p-4 gap-2');
  root.find('.banner-grid>article>a').addClass('flex flex-col gap-1 no-styling');
  root.find('.banner-grid>article>a strong').addClass('du-card-title text-foreground');
  root.find('.draw-metrics>div,.study-numbers>div').addClass('du-stat min-w-0');
  root.find('.draw-metrics>div>span').addClass('du-stat-title whitespace-normal');
  root.find('.draw-metrics>div>strong,.study-numbers>div>strong').addClass('du-stat-value text-2xl');
  root.find('.draw-metrics>div>small,.study-numbers>div>small').addClass('du-stat-desc whitespace-normal');
  root.find('.draw-lists,.study-numbers,.draw-atlas').addClass('grid grid-cols-1 md:grid-cols-2 gap-2 not-prose my-3');
  root.find('.atlas-draw-row,.atlas-draw-row>a:first-child,.draw-lists li,.tiers>div,.draw-items h3,.outcome-row,.outcome-row>div,.egg-row,.egg-head,.readings>div,.egg-results li,.tier-caption').addClass('flex items-center flex-wrap gap-2');
  root.find('.atlas-draw-row>a:first-child').addClass('flex-1 min-w-0 no-styling');
  root.find('.atlas-draw-row>a strong,.atlas-draw-row>a small').addClass('block');
  root.find('.outcome-row,.tiers>div,.draw-lists li,.egg-row').addClass('py-2 not-prose');
  root.find('.outcome-row>div,.tiers>div>span:last-child,.atlas-draw-row b,.draw-lists li b').addClass('ml-auto');
  root.find('.locator:empty,.locator:not(:has(a,button,input))').filter((_,x)=>!$(x).text().trim()).remove();
  root.find('.egg-row [data-head]').each((_,n)=>{
    const name=n.attribs['data-head'];
    if (name) $(n).prepend($('<small class="mr-1"></small>').text(name));
  });
  root.find('.egg-head').filter((_,n)=>!$(n).find('a,input,button,select').length).remove();
  root.find('.heat').each((_,h)=>{
    const panel=$(h), rows=panel.children('.row');
    if (!rows.length) return;
    const first=rows.first().children('.level');
    if (!first.length || rows.toArray().some(n=>$(n).children('.level').length!==first.length || $(n).find('input,button,a').length)) return;
    const cols=[columnsFor($,'category'),...first.toArray().map(el=>$(el).children('b').text())];
    const data=rows.toArray().map(row=>[$(row).children('b').text(),...$(row).children('.level').toArray().map(item=>{
      const value=$(item).children('span').text();
      return $(item).hasClass('peak')?$('<strong></strong>').text(value):value;
    })]);
    rows.remove();
    // Lucian #151. Map only the measured percentages, not the ordinal of the
    // grade. The service supplies mode flags even when two modes tie.
    const grid=matrix($,panel.closest('section').find('h2,h3').first().text(),cols,data);
    grid.find('tbody tr').each((_,row)=>{
      const cells=$(row).children().slice(1);
      const values=cells.toArray().map(cell=>firstNumber($(cell).text()));
      const peak=Math.max(0,...values.filter(Number.isFinite));
      cells.each((i,cell)=>{
        if(values[i]===null)return;
        $(cell).attr('data-heat',peak?Math.ceil(values[i]/peak*8):0);
        if($(cell).children('strong').length)$(cell).addClass('chosen');
      });
    });
    panel.addClass('u151').prepend(grid);
    const hints=panel.siblings('.readings').addClass('flex flex-wrap gap-x-4 gap-y-1 text-sm');
    const label={'ja-JP':'行ごとに割合が高いほど濃く表示','zh-TW':'同一列中，顏色越深占比越高'};
    hints.children('span').eq(-2).text(label[$('html').attr('lang')]||'同一行内，颜色越深占比越高');
  });
}
