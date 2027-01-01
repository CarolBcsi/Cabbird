import {link000} from './vendor/skiper/links.mjs';

// Retain every form name, value, action and stable anchor from the catalog.
// A daisyUI tab controls the same group of links as the original radio.
function tabs($, nav) {
  const groups=nav.find('.shelf,.kit-tray');
  if (!groups.length) return;
  const strip=$('<div class="du-tabs du-tabs-box not-prose gap-1" data-switches></div>');
  nav.children('input').each((_,field)=>{
    const button=$(field), id=button.attr('id');
    const label=nav.children('label').filter((_,l)=>l.attribs.for===id);
    const key=button.attr('aria-controls')||'all';
    const tab=$('<button type="button" class="du-tab" data-group></button>')
      .text(label.text()).attr({'id':label.attr('id')||id,'data-group':key,
        'aria-pressed':String(button.is(':checked'))});
    if (button.is(':checked')) tab.addClass('du-tab-active');
    if (key!=='all') tab.attr('aria-controls',key);
    strip.append(tab);
    button.remove();
    label.remove();
  });
  nav.addClass('mb-5').attr('data-groups','').prepend(strip);
  groups.attr('data-tray','').addClass('py-2');
}

function pct(text, key) {
  const match=new RegExp('(?:^|;)'+key+':(-?[0-9.]+)%').exec(text||'');
  return match ? Number(match[1]) : null;
}
function world($, scene) {
  const tiles=[], points=[];
  scene.children('img').each((_,img)=>{
    const {src,alt,style}=img.attribs;
    const width=pct(style,'width')??100;
    const height=pct(style,'height')??width;
    tiles.push({src,alt,x:pct(style,'left')??0,y:pct(style,'top')??0,width,height});
  });
  scene.children('[data-loc]').each((_,point)=>{
    const a=point.attribs;
    const x=pct(a.style,'--ux'), y=pct(a.style,'--uy');
    if (x==null || y==null) return;
    points.push({x,y,label:a['aria-label']||a.title||$(point).text(),key:a['data-loc'],href:a.href});
  });
  if (!tiles.length) return;
  const box=scene.parent();
  const map=$('<div class="w-full aspect-square relative z-0"></div>')
    .attr('data-map',JSON.stringify({points,tiles}));
  box.addClass('not-prose min-w-0').prepend(map);
  scene.addClass('hidden').attr('aria-hidden','true');
  box.closest('.map-deck').find('.map-opt').removeAttr('hidden').addClass('flex gap-2 flex-wrap my-2');
}

export function guide($, root) {
  root.find('.atlas-nav,.tool-nav').each((_,nav)=>tabs($,$(nav)));
  root.find('.map-scene').each((_,el)=>world($,$(el)));
  root.find('.map-list').addClass('max-h-96 overflow-auto');
  root.find('.map-list li>a').addClass('flex gap-4 items-center');
  root.find('.atlas-locale,.atlas-locale>div,.atlas-path,.finder-grid,.shelf,.atlas-links,.map-layers')
    .addClass('flex items-center flex-wrap gap-2 my-2 not-prose');
  root.find('.find-more').remove();
  root.find('.atlas-finder').each((_,node)=>{
    const panel=$(node), title=panel.find('header h2').text()||panel.attr('aria-label');
    panel.find('header').first().remove();
    panel.find('[autofocus]').removeAttr('autofocus');
    const search=$('<details id="atlas-finder"></details>').append($('<summary></summary>').text(title));
    panel.replaceWith(search.append(panel.contents()));
  });
  root.find('.atlas-card,.specimen,.pet').addClass('flex items-center gap-3 min-w-0');
  root.find('.atlas-card,.pet').addClass('du-card du-card-side p-3 hover:bg-base-200');
  root.find('.atlas-card small,.pet-name strong,.specimen small').addClass('block');
  root.find('.atlas-list,.tiles,.weekly-list,.stock-grid,.build-list,.egg-grid,.finder-grid')
    .addClass('grid grid-cols-1 sm:grid-cols-2 xl:grid-cols-3 gap-2 not-prose');
  root.find('.atlas-card img,.avatar img,.pet img,.specimen img').addClass('shrink-0 object-contain');
  root.find('.atlas-images,.atlas-thumbs').addClass('du-carousel gap-2 rounded-box');
  root.find('.atlas-images>*,.atlas-thumbs>*').addClass('du-carousel-item');
  root.find('.atlas-hero,.atlas-summary,.atlas-route,.atlas-entry header').addClass('flex gap-4 flex-wrap items-center');
  root.find('.tool-form fieldset>div,.tool-grid,.atlas-pairs,.stock-bin .stock-grid').addClass('grid grid-cols-1 sm:grid-cols-2 xl:grid-cols-3 gap-3');
  root.find('.atlas-index').addClass('mt-6');
  root.find('.atlas-entry header a,.atlas-heading a,.atlas-route a,.atlas-summary a')
    .not('.du-tab,.du-btn').addClass(link000+' w-fit max-w-full break-words');
  root.find('.atlas-heading small').addClass('du-badge');
  root.find('.map-log,.map-pane,.atlas-focus').addClass('min-w-0');
  root.find('.atlas-card p,.tile small,.source-credit').addClass('block');
  root.find('.element').addClass('inline-block align-middle');
  root.find('.clip-player template').each((_,t)=>{
    const frame=$(t).contents().find('iframe').first();
    const src=frame.attr('src')||'';
    if (!/^https:\/\/(?:www\.youtube-nocookie\.com\/embed\/[\w-]{11}\?|player\.bilibili\.com\/player\.html\?)/.test(src)) {
      $(t).remove();
      return;
    }
    frame.addClass('w-full aspect-video rounded-lg').attr('loading','lazy');
  });
  root.find('.spotlight').each((_,el)=>{
    const section=$(el), slides=section.children('.slides');
    section.children('input,label').remove();
    slides.addClass('du-carousel du-carousel-center gap-2 max-w-full');
    slides.children().addClass('du-carousel-item flex flex-col w-4/5');
    slides.find('img').addClass('w-full object-cover rounded-lg');
  });
  root.find('.cinema .reels,.cinema .film-list').addClass('grid grid-cols-1 gap-4 sm:grid-cols-2');
  root.find('.cinema .reel,.post-form>*,.tool-form>section').addClass('min-w-0 max-w-full');
  root.find('.post-form>section').addClass('w-full');
  root.find('.post-form section>div').addClass('max-w-full overflow-x-auto');
}
