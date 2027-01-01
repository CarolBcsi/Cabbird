import {snapshot} from './.cache/table-ssr.mjs';

export function columnsFor($,kind) {
  const languages={'zh-CN':0,'zh-TW':1,'ja-JP':2};
  const idx=languages[$('html').attr('lang')]??0;
  return {
    shares:[['类别','数量','占比','相关记录'],['類別','數量','佔比','相關記錄'],['区分','数','割合','関連記録']],
    category:['分类','分類','区分']
  }[kind][idx];
}

export function matrix($,title,cols,values) {
  const strings=values.map(row=>row.map(cell=>typeof cell==='string'?cell:cell.text()));
  const result=$(snapshot(title||cols.join(' · '),cols,strings));
  const table=result.find('table').attr({'role':'table','data-miyuki':''});
  // React Aria's live grid identifiers and key handlers do not apply to a
  // static snapshot. Keep the native tab stops and use a focusable scroller.
  result.find('template,[data-focus-scope-start],[data-focus-scope-end]').remove();
  result.find('table,thead,tbody,tr,th,td').removeAttr('id tabindex data-collection data-key aria-describedby aria-labelledby data-react-aria-pressable');
  table.find('[role=gridcell]').attr('role','cell');
  table.parent().attr('tabindex','0');
  table.find('tbody tr').each((i,row)=>$(row).children().each((j,cell)=>{
    const value=values[i][j];
    if(typeof value!=='string') $(cell).empty().append(value);
  }));
  return result;
}
