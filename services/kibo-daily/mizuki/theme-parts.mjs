// The live routes clone HTML rendered by Mizuki at build time, including the
// actual scoped CSS selectors. Do not reconstruct its card markup here.
export function dailyParts($) {
  const source=$('template#daily-components');
  if (!source.length) return; // older development worktrees
  const parts=source.contents();
  const tab=parts.find('.filter-tabs').first();
  const tag=parts.find('.btn-regular').first();
  const stat=parts.find('.stat-card').first();
  const posts=parts.find('.card-base').first();
  const list=posts.children().last();
  const album=parts.find('.album-card').first();
  const date=parts.find('.meta-icon').first().parent();
  const divider=list.children('div').first();
  if (![tab,tag,stat,posts,list.children('a'),divider,album,date].every(item=>item.length))
    throw new Error('Unexpected Mizuki components');
  // An Astro icon may use a symbol emitted for a different instance. Inline
  // the theme's own paths once per SVG without cloning ids across the page.
  const all=new Map();
  for(const sym of [...$('symbol[id]'),...parts.find('symbol[id]')])
    all.set('#'+sym.attribs.id,$(sym));
  parts.find('svg').each((_,el)=>{
    const svg=$(el), sym=all.get(svg.find('use').attr('href'));
    if(sym)svg.attr('viewBox',sym.attr('viewBox')).html(sym.html());
  });
  source.remove();
  return {tab,tag,stat,posts,list,album,date,divider};
}

function link($,template,anchor) {
  const next=template.clone();
  next[0].name='a';
  for (const [key,value] of Object.entries(anchor[0].attribs))
    if(key!=='class' && key!=='style')next.attr(key,value);
  return next.addClass('no-styling');
}

function filters($,body,parts) {
  const selector='.segment,.atlas-locale [role=group],.chapters,.local-edition nav,.atlas-path';
  body.find(selector).each((_,e)=>{
    const src=$(e);
    if(!src.children('a').length)return;
    const links=src.children('a');
    const tags=src.is('.chapters,.local-edition nav,.atlas-path');
    const base=parts.tab.clone().empty().addClass('not-prose');
    if (!tags) {
      for(const [key,val] of Object.entries(base[0].attribs))
        if(key!=='class')src.attr(key,val);
      src.addClass('filter-tabs not-prose').removeClass('flex flex-wrap gap-2 items-center');
    } else src.addClass('not-prose flex flex-wrap items-center gap-2');
    links.each((_,node)=>{
      const old=$(node);
      if(old.find('img,svg').length||!old.text().trim())return;
      if(tags){
        const next=link($,parts.tag,old);
        next.attr('aria-label',old.attr('aria-label')||old.text().trim());
        next.contents().filter((_,n)=>n.type==='text').remove();
        next.append(old.contents());
        old.replaceWith(next);
      }else{
        const next=link($,parts.tab.children().first(),old).removeAttr('data-filter-attr data-filter-value');
        next.find('span').first().empty().append(old.contents());
        next.toggleClass('active',old.is('[aria-current]:not([aria-current=false]),.active,.selected'));
        old.replaceWith(next);
      }
    });
  });
}

function numbers($,body,parts) {
  body.find('.overview,.draw-metrics').each((_,el)=>{
    const board=$(el), children=board.children();
    if(!children.length || children.toArray().some(n=>!$(n).is('.du-stat')||
       !$(n).children('.du-stat-value').length||!$(n).children('.du-stat-title').length))return;
    const next=parts.stat.parent().clone().empty().addClass('not-prose');
    next.addClass(board.hasClass('overview')?'overview':'draw-metrics');
    for (const key of ['id','role','aria-label','aria-labelledby'])
      if(board.attr(key))next.attr(key,board.attr(key));
    children.each((_,item)=>{
      const old=$(item),card=old.is('a')?link($,parts.stat,old):parts.stat.clone().removeClass('cursor-pointer');
      const [icon,value,title,caption]=card.children().first().children().toArray().map(n=>$(n));
      const image=old.children('img').first();
      if(image.length) icon.find('svg').replaceWith(image.removeClass('du-stat-figure w-14 h-14 shrink-0')
        .addClass('w-full h-full'));
      else icon.remove();
      if(old.is('.metric'))card.addClass('metric');
      value.text(old.children('.du-stat-value').text().trim()).attr('data-metric','');
      title.text(old.children('.du-stat-title').text().trim());
      const note=old.children('.du-stat-desc').text().trim();
      if(note)caption.text(note);else caption.remove();
      next.append(card);
    });
    board.replaceWith(next);
  });
}

function issueRow($,parts,old,i,title,category,stamp) {
  const row=link($,parts.list.children('a').first(),old);
  const label=title.text().trim(),copy=row.children('div').eq(1);
  row.children('div').first().text(i+1);
  row.attr('title',label).attr('aria-label',[label,category,stamp].filter(Boolean).join(' · '));
  // Use the theme's two-line description and wrapping metadata utilities
  // on narrow screens. A truncated release date can imply the wrong year.
  copy.children().first().removeClass('truncate').addClass('line-clamp-2').text(label);
  if(title.attr('lang'))copy.children().first().attr('lang',title.attr('lang'));
  const meta=copy.children().last().addClass('flex-wrap')
    .removeClass('text-black/30 dark:text-white/30').addClass('text-50');
  meta.children().first().text(category);
  meta.children().last().removeClass('truncate').text(stamp);
  return row;
}

function news($,body,parts) {
  body.find('.bulletin').each((_,el)=>{
    const head=$(el).children('.press-heading'), list=$(el).children('.press-list');
    const rows=list.children('a.headline');
    if(!rows.length||!head.length)return;
    const panel=parts.posts.clone().addClass('not-prose'),bar=panel.children().first();
    bar.find('span').first().text(head.find('h2').text().trim()).attr({role:'heading','aria-level':'2'});
    bar.find('span').last().text(head.find('.source-credit').text().trim());
    const tools=parts.tab.clone().empty().addClass('press-tabs').attr('role','group');
    const tray=panel.children().last().empty().addClass('press-list');
    const title=head.find('h2').text().trim();
    tools.attr('aria-label',title);
    list.find('.press-tabs input').each((_,input)=>{
      const which=$(input),value=which.attr('value');
      if(!/^-?\d+$/.test(value))return;
      const choice=parts.tab.children().first().clone().removeAttr('data-filter-attr data-filter-value');
      const active=which.is(':checked');
      choice.attr({type:'button','data-issue-kind':value,'aria-pressed':String(active)}).toggleClass('active',active);
      choice.children().first().text(which.next('label').text().trim());
      tools.append(choice);
    });
    // All headlines remain accessible if JavaScript is disabled.
    if(tools.children().length>1)tray.before(tools.attr('hidden',''));
    rows.each((index,entry)=>{
      const src=$(entry);
      const kind=src.attr('class').match(/\bkind(\d+)\b/)?.[1]||'';
      const copy=issueRow($,parts,src,index,src.children('b'),src.children('span').text().trim(),src.children('time').text().trim());
      if(index)tray.append(parts.divider.clone());
      tray.append(copy.addClass('headline').attr('data-issue',kind));
    });
    head.remove();
    list.replaceWith(panel);
  });
  body.find('.local-edition time[datetime]').each((_,node)=>{
    const old=$(node),stamp=parts.date.clone().addClass('not-prose');
    stamp.find('span').last().empty().append(old.clone());
    old.replaceWith(stamp);
  });
  body.find('.reels').each((_,el)=>{
    const shelf=$(el),cards=shelf.children('.reel');
    if (!cards.length) return;
    const list=parts.list.clone().empty().removeClass('-mx-1').addClass('not-prose reels');
    const covers=cards.toArray().every(node=>$(node).find('img[src]').length);
    cards.each((i,item)=>{
      const src=$(item),title=src.children('strong'),credit=src.find('.source-credit').text().trim();
      const stamp=src.children('.credits').text().match(/\d{4}-\d{2}-\d{2}/)?.[0]||'';
      if(!covers){
        if(i)list.append(parts.divider.clone());
        list.append(issueRow($,parts,src,i,title,credit,stamp).removeClass('-mx-1').addClass('reel'));
        return;
      }
      const card=link($,parts.album,src).addClass('reel'),name=title.text().trim();
      card.find('img').attr({src:src.find('img').attr('src'),referrerpolicy:'no-referrer',alt:''});
      card.attr({'title':name,'aria-label':[name,credit,stamp].join(' · ')});
      card.find('h3').text(name);
      if(title.attr('lang'))card.find('h3').attr('lang',title.attr('lang'));
      card.children().first().children('div.absolute').find('div').first().text(credit);
      card.find('p').remove();
      card.find('span').first().text(stamp);
      src.replaceWith(card);
    });
    if(!covers)shelf.replaceWith(list);
    else shelf.addClass('not-prose');
  });
}

export function mountParts($,body,parts) {
  if(!parts)return;
  // Use RelatedPosts for the cross-links at the end of a daily report.
  body.find('section.related').each((_,el)=>{
    const old=$(el),links=old.children('div').children('a');
    if(!links.length||links.toArray().some(a=>!$(a).children('strong').length))return;
    const panel=parts.posts.clone().addClass('related not-prose');
    const bar=panel.children().first();
    bar.find('span').first().text(old.children('h2').text()).attr({role:'heading','aria-level':'2'});
    bar.find('span').last().text(links.length);
    const tray=panel.children().last().empty();
    links.each((index,a)=>{
      const src=$(a);
      const row=issueRow($,parts,src,index,src.children('strong'),'',src.children('span').text());
      row.children('div').eq(1).children().last().children().first().remove();
      if(index)tray.append(parts.divider.clone());
      tray.append(row);
    });
    old.replaceWith(panel);
  });
  body.find('.gift-codes,.gift-code,.gift-codes details').addClass('min-w-0 max-w-full w-full');
  body.find('.gift-code h4').addClass('break-words');
  filters($,body,parts);
  numbers($,body,parts);
  news($,body,parts);
}
