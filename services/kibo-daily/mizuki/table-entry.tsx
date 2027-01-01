import {createRoot} from 'react-dom/client';
import {useLayoutEffect, useState, useMemo} from 'react';
import {Table,TableHeader,TableBody,Column,Row,Cell} from './vendor/miyuki/components/miyuki-ui/table';

// Only plain text matrices may be enhanced. Check-all controls, hyperlinks,
// row/column spans and hidden information must remain in their original DOM.
export function enhance(table: HTMLTableElement,signal:AbortSignal) {
  if (!table.isConnected || signal.aborted || table.tHead?.rows.length!==1 || table.tBodies.length!==1 ||
      table.querySelector('a,img,input,button,select,textarea,details,[colspan],[rowspan],time,canvas,[id]')) return;
  const cols=Array.from(table.tHead.rows[0].cells,cell=>cell.textContent.trim());
  const rows=Array.from(table.tBodies[0].rows,(tr,i)=>({id:i+1,values:Array.from(tr.cells,c=>c.textContent.trim())}));
  if(rows.length<2 || cols.length<2 || cols.some(s=>!s) || rows.some(r=>r.values.length!==cols.length)) return;
  const locale=table.closest('[lang]')?.getAttribute('lang')||'zh-CN';
  const compare=new Intl.Collator(locale,{numeric:true});
  const name=table.caption?.innerText||table.closest('details')?.querySelector('summary')?.innerText||
      table.closest('section')?.querySelector('h2,h3')?.textContent||cols.join(' · ');
  const host=document.createElement('div');
  host.classList.add('not-prose');
  table.after(host);
  function Matrix(){
    const [sort,setSort]=useState(undefined);
    const view=useMemo(()=>{
      if (!sort) return rows;
      const col=Number(sort.column);
      return [...rows].sort((a,b)=>{
        const l=a.values[col],r=b.values[col],num=(s:string)=>s.trim().replace(/[,，%％]/g,'');
        const x=num(l),y=num(r);
        const result=x && y && isFinite(Number(x)) && isFinite(Number(y))
          ? Number(x)-Number(y) : compare.compare(l,r);
        return (sort.direction==='ascending'?1:-1)*result;
      });
    },[sort]);
    useLayoutEffect(()=>{table.hidden=true;return ()=>{table.hidden=false;};},[]);
    return <Table aria-label={name} density="compact" sortDescriptor={sort} onSortChange={setSort} maxHeight={440}>
      <TableHeader>{cols.map((c,i)=><Column key={i} id={String(i)} allowsSorting isRowHeader={i===0}>{c}</Column>)}</TableHeader>
      <TableBody items={view}>{row=><Row id={row.id}>{row.values.map((value,i)=><Cell key={i}>{value}</Cell>)}</Row>}</TableBody>
    </Table>;
  }
  const react=createRoot(host,{onUncaughtError:()=>{table.hidden=false;host.hidden=true;}});
  react.render(<Matrix/>);
  signal.addEventListener('abort',()=>{react.unmount();host.remove();},{once:true});
}
