import {renderToStaticMarkup} from 'react-dom/server';
import {Table,TableHeader,TableBody,TableRow,TableHead,TableCell,TableCaption,TableFooter} from './vendor/shadcn/table';

export function redeem(text:string) {
  return renderToStaticMarkup(
    <button type="submit" data-redeem="" className="du-btn du-btn-primary min-h-11">
      {text}
    </button>
  );
}

import {
  PawPrint,Egg,Layers,Trophy,BookOpen,Newspaper,ShieldAlert,MapPinned,CalendarDays,
  Sparkles,SlidersHorizontal,Tags,Library,ClipboardList,ShoppingBag,Users,Orbit,
  ChevronRight,ArrowUpRight,Star,ScrollText,Swords,Target,Coins,Heart,Boxes,
  Crown,Gem,Award,Route,Clock,Images,UserRound,AudioLines,Medal,ChartLine,Map,Compass,
  Dices,Globe,Languages,CalendarRange,Search,FlaskConical,Eye,Info,Send,
  ListFilter,ChartNoAxesCombined,LayoutGrid,Table2,BookMarked,Sun,Moon,
  Binoculars,Settings2,Gift,CalendarClock,MousePointerClick,PanelTop,Inbox
} from 'lucide-react';

const icons={
  PawPrint,Egg,Layers,Trophy,BookOpen,Newspaper,ShieldAlert,MapPinned,CalendarDays,
  Sparkles,SlidersHorizontal,Tags,Library,ClipboardList,ShoppingBag,Users,Orbit,
  ChevronRight,ArrowUpRight,Star,ScrollText,Swords,Target,Coins,Heart,Boxes,
  Crown,Gem,Award,Route,Clock,Images,UserRound,AudioLines,Medal,ChartLine,Map,Compass,
  Dices,Globe,Languages,CalendarRange,Search,FlaskConical,Eye,Info,Send,
  ListFilter,ChartNoAxesCombined,LayoutGrid,Table2,BookMarked,Sun,Moon,
  Binoculars,Settings2,Gift,CalendarClock,MousePointerClick,PanelTop,Inbox
};
export const glyphs=Object.fromEntries(Object.entries(icons).map(([name,Icon])=>
  [name,renderToStaticMarkup(<Icon aria-hidden="true" focusable="false" size={19} strokeWidth={1.85}/>)]));

// Compile a single shadcn template for the document adapter. The native cells
// can contain links, decimal inputs, rowspans and captions, including for SSR.
export const slots=renderToStaticMarkup(
  <Table>
    <TableCaption/>
    <TableHeader><TableRow><TableHead/></TableRow></TableHeader>
    <TableBody><TableRow><TableCell/></TableRow></TableBody>
    <TableFooter/>
  </Table>
);

export function snapshot(title:string,columns:string[],values:string[][]) {
  return renderToStaticMarkup(
    <Table aria-label={title}>
      <TableHeader><TableRow>{columns.map((name,i)=>
        <TableHead scope="col" key={i}>{name}</TableHead>)}</TableRow></TableHeader>
      <TableBody>{values.map((cells,index)=>
        <TableRow key={index}>{cells.map((text,i)=>
          <TableCell key={i}>{text}</TableCell>)}</TableRow>)}</TableBody>
    </Table>
  );
}
