// Data binding for two legacy tools. Chart.js owns both rendering and hit testing.
function market($,panel,graph,lang) {
  const plane=panel.find('.market-plane'),source=plane.find('canvas');
  const x=source.attr('data-x'),y=source.attr('data-y');
  if(!x||!y) return;
  const families=new Map(panel.find('.market-key span[data-family]').toArray().map(
    n=>[$(n).attr('data-family'),$(n).text()]));
  const rows=panel.find('.market-lines li[data-x]');
  const groups=new Map();
  rows.each((index,el)=>{
    const row=$(el), family=row.attr('data-family'),set=row.attr('data-set');
    const key=family+'/'+(set||'');
    const point={x:Number(row.attr('data-x')),y:Number(row.attr('data-y')),grade:Number(row.attr('data-grade')||0),
      detail:row.children().toArray().map(el=>$(el).text()).join(' · '),entry:index};
    if(!Number.isFinite(point.x)||!Number.isFinite(point.y))return;
    if(!groups.has(key))groups.set(key,{label:families.get(family),family,
      tone:[...families.keys()].indexOf(family),showLine:!!set,data:[],pointRadius:4,pointHoverRadius:7});
    groups.get(key).data.push(point);
  });
  const datasets=[...groups.values()];
  if(!datasets.length)return;
  for(const group of datasets)group.data.sort((a,b)=>a.grade-b.grade);
  plane.empty().append(graph($,{kind:'scatter',control:'market',x,y,datasets},x+' × '+y));
  const info=panel.find('.market-key').addClass('not-prose flex flex-wrap items-center gap-2 my-2').empty();
  for(const [family,name] of families)
    info.append($('<button type="button" class="du-btn du-btn-sm du-btn-active" aria-pressed="true"></button>')
      .attr('data-market-family',family).text(name));
  info.next('p').text(x+' × '+y+' · '+lang(
    '选点看明细，点品名核算。折线按同种商品的星级依次连接。',
    '選點看明細，點品名試算。折線依同種商品的星級依序連接。',
    '点を選ぶと内訳を表示。品名から試算できます。同じ品の点は星の数の順に結びます。'));
  plane.append('<div class="not-prose my-2" data-point-info></div>');
  rows.parent().addClass('not-prose du-list max-h-96 overflow-auto');
  rows.addClass('du-list-row items-center');
  rows.children('a').addClass('du-list-col-grow');
}

function rotation($,node,graph) {
  const data=node.find('canvas');
  const samples=(data.attr('data-points')||'').split(';').map(p=>p.split(',').map(Number));
  const captions=node.find('figcaption span').toArray().map(e=>$(e).text());
  const stance=Number(data.attr('data-stance'));
  if(samples.length<2||captions.length!==3||!samples.every(p=>p.length===5&&p.every(Number.isFinite)))return;
  const datasets=captions.map((label,i)=>({
    label,pointRadius:samples.length<=30?3:0,pointHoverRadius:5,
    stepped:i<2?'before':false,yAxisID:['y','gauge','energy'][i],
    data:samples.map(point=>({
      x:point[0],y:point[i+1],slot:point[4],
      detail:label+(i===2?' #'+point[4]:'')+' '+point[i+1].toLocaleString('en')
    }))
  }));
  const plot=graph($,{control:'rotation',datasets,stance,x:'s'},captions.join(' · '));
  node.removeAttr('hidden').empty().append(plot,'<output class="block text-sm my-2" data-point-info></output>');
}

// The planner supplies its own per-pull cumulative series. Keep bounds such
// as ">99.99%" in the readout and use the bound only to position the point.
function probability($,figure,graph,lang) {
  const caption=figure.children('figcaption').text().trim();
  const entries=figure.find('.wish-grid i[title]').map((_,n)=>$(n).attr('title')).get();
  const rows=entries.map(text=>text.match(/^(.+?)\s*·\s*((?:[<>≤≥])?([0-9]+(?:\.[0-9]+)?)%)$/u));
  if(!rows.length||!rows.every(row=>row&&Number(row[3])<=100))return;
  const data={labels:rows.map(r=>r[1]),y:'%',scale:'percent',
    datasets:[{label:caption,pointRadius:0,pointHoverRadius:4,
      data:rows.map((r,i)=>({x:i,y:Number(r[3]),detail:r[2]}))}]};
  const source=$('<details class="daily"><summary></summary><dl class="wish-points"></dl></details>');
  source.children('summary').text(lang('逐抽查看达成率','逐抽查看達成率','回数別の達成率'));
  const list=source.children('dl');
  for(const row of rows)list.append($('<div></div>').append($('<dt></dt>').text(row[1]),$('<dd></dd>').text(row[2])));
  figure.find('.wish-grid,.wish-axis').remove();
  figure.addClass('not-prose my-4 mx-0').append(graph($,data,caption),source);
}

export function bindTools($,root,graph) {
  const locale=$('html').attr('lang');
  const lang=(cn,tw,jp)=>locale==='ja-JP'?jp:locale==='zh-TW'?tw:cn;
  root.find('#board:has(.market-plane)').each((_,n)=>market($,$(n),graph,lang));
  root.find('.wish-curve').each((_,n)=>probability($,$(n),graph,lang));
  root.find('#rot-trace').each((_,n)=>rotation($,$(n),graph));
}
