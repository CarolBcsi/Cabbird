// Bind Chart.js to values supplied by the report. A missing time bucket is
// not a zero. Keep the original accessible values alongside the chart.
import {report} from './report.mjs';
import {bindTools} from './tool-charts.mjs';
import {columnsFor,matrix} from './matrix.mjs';

function number(s) {
  const text = s.replaceAll(',', '').trim();
  return /^\d+(\.\d+)?$/.test(text) ? Number(text) : null;
}

// Retain missing calendar dates as gaps. A line must not imply that two
// non-consecutive observations were adjacent days.
export function civilAxis(data) {
  const stamps=data.labels?.map(s=>/^\d{4}-\d\d-\d\d$/.test(s)?Date.parse(s):NaN);
  if(!stamps?.length||!stamps.every((stamp,i)=>Number.isFinite(stamp)&&(!i||stamp>stamps[i-1]))) return data;
  const span=(stamps.at(-1)-stamps[0])/86400000+1;
  if(span===stamps.length) return data;
  const keys=new Map(stamps.map((v,i)=>[v,i]));
  const full=span<=366?Array.from({length:span},(_,j)=>stamps[0]+j*86400000):
    stamps.flatMap((t,i)=>i&&t-stamps[i-1]>86400000?[t-86400000,t]:[t]);
  return {...data,labels:full.map(t=>new Date(t).toISOString().slice(0,10)),
    datasets:data.datasets.map(d=>({...d,data:full.map(t=>d.data[keys.get(t)]??null)}))};
}

function graph($, source, caption) {
  const data=civilAxis(source);
  const node = $('<div class="relative h-60 min-w-0 w-full not-prose my-4"></div>');
  node.append($('<canvas class="block max-w-full" role="img" tabindex="0" aria-keyshortcuts="ArrowLeft ArrowRight ArrowUp ArrowDown Home End"></canvas>').attr('aria-label', caption)
    .attr('data-line', JSON.stringify(data)).text(caption));
  node.append('<output class="sr-only" aria-live="polite" aria-atomic="true"></output>');
  return node;
}

export function charts($, root) {
  report($,root,graph);
  bindTools($,root,graph);
  root.find('.hour-plot').each((_, e) => {
    const plot = $(e), chart = plot.find('.hour-chart').first();
    const labels = [], data = [];
    chart.children('span').each((_, point) => {
      const p = $(point), full = p.attr('data-point') || '';
      const [,label, count] = /^(.*?)\s*·\s*([\d,.]+)/.exec(full) || [];
      labels.push(label || p.find('small').text());
      data.push(count ? number(count) : null);
    });
    const label = plot.find('.hour-key strong').first().text();
    if (data.some(x => x != null)) {
      chart.replaceWith(graph($, { labels, datasets:[{ label, data }] }, label));
    }
    plot.find('.hour-key').addClass('flex flex-wrap items-center gap-3');
    plot.find('.hour-mix').addClass('flex flex-wrap gap-3');
    plot.find('.hour-table li').addClass('flex flex-wrap gap-3');
  });
  root.find('.orbit').each((_, el) => {
    const chart = $(el);
    const rows=[];
    const labels = [], data = [];
    chart.find('.orbit-part').each((_, p) => {
      const part=$(p), label=part.find('.key-row label'), name=label.find('span').text();
      const amount = label.find('small').text(), share = label.find('b').text();
      const value=number(share.replace('%',''));
      if (!name || value==null) return;
      const jump = part.find('.key-row a').first();
      const item=part.find('.specimen').first();
      rows.push([jump.length ? jump.text(name) : name,amount,share,
        item.length?item.addClass('flex items-center gap-2'):'']);
      labels.push(name);
      data.push(value);
    });
    if (labels.length && labels.length === chart.find('.orbit-part').length) {
      chart.find('.pick-note').remove();
      const label = chart.find('figcaption').text().trim();
      if (labels.length > 1)
        chart.find('figcaption').after(graph($,{ labels, datasets:[{label:label+' (%)',data,showLine:false}] },label));
      const cols=columnsFor($,'shares');
      const related=$('<ul class="du-list not-prose"></ul>').attr('aria-label',cols.pop());
      rows.forEach((row,i)=>{
        const item=row.pop();
        if(item) related.append($('<li class="du-list-row items-center"></li>').append(
          $('<strong></strong>').text(labels[i]),item.addClass('du-list-col-grow flex-wrap')));
      });
      const map=chart.find('.sky-map');
      if (related.children().length) map.after(related);
      map.replaceWith(matrix($,label,cols,rows));
    }
  });
  root.find('.replay').each((_, el) => {
    const replay=$(el), moments=replay.find('.moment');
    if (!moments.length) return;
    const labels=[], byName=new Map();
    const archive=$('<div class="flex flex-wrap gap-2 not-prose my-2"></div>');
    const index=$('<div class="flex flex-wrap gap-2 not-prose my-2"></div>');
    const pages=$('<div></div>');
    const auto=replay.find('.filmstrip button').text().trim();
    const pause=replay.find('.filmstrip label[for=hold] span').first().text().trim();
    if (moments.length>1 && auto && pause)
      archive.append($('<button type="button" class="du-btn du-btn-sm" data-play></button>')
        .attr({'data-auto':auto,'data-pause':pause}).text(auto));
    moments.each((i,m)=>{
      const day=$(m), stamp=day.find('time').first().text();
      labels.push(stamp);
      const list=$('<ul class="du-list not-prose"></ul>');
      const title=[stamp,day.find('.dateline strong').text(),day.find('.dateline small').text()].join(' · ');
      list.attr('aria-label',title);
      day.find('.lane').each((_,l)=>{
        const lane=$(l), name=lane.find('span').first().text(), value=lane.find('b').text();
        if (!byName.has(name)) byName.set(name,Array(moments.length).fill(null));
        byName.get(name)[i]=number(value);
        list.append($('<li class="du-list-row items-center"></li>').append(
          $('<span class="du-list-col-grow"></span>').text(name),$('<strong></strong>').text(value),
          $('<span></span>').text(lane.find('small').text())));
      });
      index.append($('<button type="button" class="du-btn du-btn-sm" data-day></button>').attr({'aria-label':title,'data-day':stamp}).text(stamp.slice(5)));
      pages.append($('<div data-step></div>').append($('<h4></h4>').text(title),list));
    });
    if (!byName.size) return;
    const plot=graph($,{labels,datasets:[...byName].map(([label,data])=>({label,data}))},replay.find('figcaption strong').text());
    replay.attr('data-replay','').find('figcaption span').remove();
    replay.find('.playback').replaceWith($('<div class="min-w-0"></div>').append(plot,archive,index,pages));
  });
}
