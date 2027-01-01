import {renderToStaticMarkup} from 'react-dom/server';
import {Table,TableHeader,TableBody,Column,Row,Cell} from './vendor/miyuki/components/miyuki-ui/table';

import {InteractiveHoverButton} from './vendor/vengence/interactive-hover-button';

export function redeem(text:string) {
  return renderToStaticMarkup(
    <InteractiveHoverButton type="submit" data-redeem="" className="border-border min-h-11">
      {text}
    </InteractiveHoverButton>
  );
}

// Static read-only tables reuse the same component even before JS loads.
// Interactive controls and links are reattached as DOM nodes by the adapter,
// never interpolated into the HTML returned by React.
export function snapshot(title:string,columns:string[],values:string[][]) {
  return renderToStaticMarkup(
    <Table density="compact" aria-label={title} className="not-prose my-4">
      <TableHeader>{columns.map((name,index)=>
        <Column id={String(index)} key={index} isRowHeader={index===0}>{name}</Column>)}</TableHeader>
      <TableBody>{values.map((cells,index)=>
        <Row key={index} id={index+1}>{cells.map((text,i)=>
          <Cell key={i}>{text}</Cell>)}</Row>)}</TableBody>
    </Table>
  );
}
