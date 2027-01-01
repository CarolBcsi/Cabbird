import {load} from 'cheerio';
import {snapshot,slots} from './.cache/table-ssr.mjs';

export function columnsFor($,kind) {
  const languages={'zh-CN':0,'zh-TW':1,'ja-JP':2};
  const idx=languages[$('html').attr('lang')]??0;
  return {
    shares:[['类别','数量','占比','相关记录'],['類別','數量','占比','相關記錄'],['区分','数','割合','関連記録']],
    category:['分类','分類','区分']
  }[kind][idx];
}

const parts=load(slots,null,false);
const wrapper=parts('[data-slot=table-container]').clone().empty();
const template=Object.fromEntries(parts('[data-slot]').toArray().map(el=>[el.name,el.attribs]));

function scroller(el) {
  return el.addClass('not-prose max-w-full my-4 rounded-xl border border-border')
    .attr('tabindex','0');
}

// atlas_heroes_view.hpp emits a paragraph per skill level. Feed the
// verified rows to shadcn Table. Never derive a cost for a missing field.
export function skillLevels($,root) {
  const language=root.find('input[name="edition"]').first().val()||$('html').attr('lang');
  const label=({'zh-TW':'技能參數','ja-JP':'スキルの値','en-US':'Skill values'})[language]||'技能参数';
  root.find('#entries details.atlas-skill').each((_,node)=>{
    const block=$(node), lines=block.children('p').filter((_,p)=>/^Lv\. \d+ · /.test($(p).text()));
    if(!lines.length||lines.children().length)return;
    const levels=lines.toArray().map((p,i)=>{
      const [level,...fields]=$(p).text().split(' · ');
      if(level!=='Lv. '+(i+1)||!fields[0])return null;
      const value=[fields.shift()],attrs=new Map();
      for(const piece of fields){
        const match=/^(冷却|冷卻|クールタイム|Cooldown|SP|升级消耗|升級消耗|強化費用|Upgrade cost) (\d+(?: ms)?)$/.exec(piece);
        if(match&&!attrs.has(match[1]))attrs.set(match[1],match[2]);
        else value.push(piece);
      }
      return {level:String(i+1),value:value.join(' · '),attrs};
    });
    if(levels.includes(null))return;
    const traits=[...new Set(levels.flatMap(v=>[...v.attrs.keys()]))];
    const title=block.children('summary').text().trim();
    const table=matrix($,title,['Lv.',label,...traits],levels.map(v=>[
      v.level,v.value,...traits.map(k=>v.attrs.get(k)??'—')
    ]));
    table.find('table').addClass('tabular-nums w-full!');
    table.find('td,th').addClass('p-1.5! min-w-0!');
    table.find('td:nth-child(2)').removeClass('whitespace-nowrap').addClass('whitespace-normal wrap-anywhere').each((_,td)=>{
      const value=$(td).text();
      if(!/^[+%％\d./-]+$/.test(value)||!value.includes('/'))return;
      // Preserve the original text and keep each multiplier with its unit.
      $(td).empty();
      for(const part of value.split(/(?<=\/)/)) {
        $(td).append($('<span class="whitespace-nowrap"></span>').text(part),'<wbr>');
      }
    });
    lines.first().before(table);
    lines.remove();
  });
}

// Use the slots rendered by the actual shadcn components for existing rich
// markup as well. Keep every native field, href, colspan and aria attribute.
export function tables($,root) {
  root.find('table:not([data-slot])').each((_,el)=>{
    const table=$(el);
    table.wrap(scroller(wrapper.clone()));
    for(const part of [el,...table.find('caption,thead,tbody,tfoot,tr,th,td')]){
      const attrib=template[part.name];
      if(!attrib||part.attribs['data-slot'])continue;
      $(part).addClass(attrib.class).attr('data-slot',attrib['data-slot']);
      // Avoid turning a long label or a list of location names into a
      // one-character-wide column in the horizontal table viewport.
      if(part.name==='td'&&$(part).text().trim().length>18)$(part).addClass('min-w-48!');
    }
    const label=table.children('caption').first().text().trim()||
      table.closest('details').children('summary').first().text().trim()||
      table.closest('section').find('h2,h3,h4').first().text().trim();
    if(label&&!el.attribs['aria-label']&&!el.attribs['aria-labelledby'])table.attr('aria-label',label);
  });
}

export function matrix($,title,cols,values) {
  const strings=values.map(row=>row.map(cell=>typeof cell==='string'?cell:cell.text()));
  const result=scroller($(snapshot(title||cols.join(' · '),cols,strings)));
  result.find('tbody tr').each((i,row)=>$(row).children().each((j,cell)=>{
    const value=values[i][j];
    if(typeof value!=='string') $(cell).empty().append(value);
  }));
  return result;
}
