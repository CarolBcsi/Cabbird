// Offline share layouts B1–B4. Both renderers consume the local native
// constants from rank_templates.hpp and the same whitelisted ticket fields.
// No external fonts, scripts, styles or account identifiers in exports.
import {ticket,sheetRows} from './share-data.mjs';
import {node} from './private-tools.mjs';
import {t} from './catalog.mjs';
const layouts=__SCORE_TEMPLATES__;
const images=new WeakMap();
const imageID=id=>Number.isSafeInteger(id)&&id>0&&id<100000000;
async function artFor(items,format,labels){
  const art=new Map();
  for(const row of items){
    const ids=[row.art||row.cover];
    if(format==='B1')ids.push(row.strip[0]?.[2]);
    if(format==='B3')ids.push(...row.prizes.map(v=>v[0]));
    if(format==='B2'||format==='B4')ids.push(...row.strip.map(v=>v[2]));
    for(const id of ids){
      if(!imageID(id)||art.has(id))continue;
      // Unknown IDs may be from a new release. Keep the text and avoid
      // requesting a guessed path or showing a different character.
      if(labels && id!==row.cover && !labels[id])continue;
      const image=new Image();
      image.decoding='async';
      image.referrerPolicy='no-referrer';
      image.src='/game/portraits/'+id+'.webp';
      art.set(id,image);
    }
  }
  await Promise.all([...art].map(async([id,im])=>{try{await im.decode();}catch{art.delete(id);}}));
  return art;
}
const css=hex=>'#'+hex;
function canvasPage(canvas,mode,items,art){
  const style=layouts[mode],row=items[0];
  const {ink,faint,accent}=style;
  const summary=mode==='B1',pulls=mode==='B3';
  const columns=Math.min(items.length,style.columns||1);
  const width=style.width||style.page[0],height=style.page?.[1]||
    style.topInset+style.bottomInset+(summary?Math.ceil(items.length/columns)*style.step[1]:items.length*style.step);
  canvas.width=width*layouts.scale;canvas.height=height*layouts.scale;
  const g=canvas.getContext('2d',{alpha:false});g.scale(layouts.scale,layouts.scale);
  const gradient=([x,y,w,h],first,last,vertical=false)=>{
    const fill=g.createLinearGradient(x,y,x+(vertical?0:w),y+(vertical?h:0));
    fill.addColorStop(0,css(first));fill.addColorStop(1,css(last));
    g.fillStyle=fill;g.fillRect(x,y,w,h);
  };
  const rect=([x,y,w,h],paint,line='',radius=7)=>{
    g.beginPath();g.roundRect(x,y,w,h,radius);
    g.fillStyle=css(paint);g.fill();
    if(line){g.lineWidth=1.5;g.strokeStyle=css(line);g.stroke();}
  };
  const image=(id,[x,y,w,h],crop=false,alpha=1)=>{
    const pic=art.get(id);
    if(!pic)return false;
    const zoom=(crop?Math.max:Math.min)(w/pic.naturalWidth,h/pic.naturalHeight);
    const iw=pic.naturalWidth*zoom,ih=pic.naturalHeight*zoom;
    g.save();g.beginPath();g.rect(x,y,w,h);g.clip();g.globalAlpha=alpha;
    g.drawImage(pic,x+(w-iw)/2,y+(h-ih)*(crop?.2:.5),iw,ih);
    g.restore();
    return true;
  };
  const text=(value,[x,y,w,h,size,align=0],color=ink,bold=true)=>{
    if(value==null||value==='')return;
    const content=String(value);
    const font=s=>(bold?'700 ':'400 ')+s+'px "Microsoft YaHei UI","PingFang SC","Noto Sans CJK SC",sans-serif';
    g.font=font(size);
    while(size>12&&g.measureText(content).width>w-4)g.font=font(--size);
    g.fillStyle=css(color);g.textAlign=['left','center','right'][align];g.textBaseline='middle';
    g.fillText(content,x+(align===1?w/2:align===2?w-1:1),y+h/2,w-2);
  };
  const edge=(x,y,w,h,color)=>{g.fillStyle=css(color);g.fillRect(x,y,w,h);};
  const appearance=r=>r.art||r.cover;
  gradient([0,0,width,height],style.top,style.end,true);
  function footer(){
    text([row.stamp,row.meta].filter(Boolean).join('    /    '),style.footer||
      [25,height-style.bottomInset+2,width-50,style.bottomInset-5,17,1],faint,false);
  }

  if(summary){
    text(row.header.split('  ·  ')[0],style.brand,accent);
    text(row.meta,style.pageLabel,faint,false);
    items.forEach((v,i)=>{
      const [,,w,h]=style.tile,[dx,dy]=style.step;
      const gridW=columns*dx-(dx-w);
      g.save();g.translate((width-gridW)/2+i%columns*dx,style.topInset+Math.floor(i/columns)*dy);
      rect([0,0,w,h],style.pane);
      g.clip();
      image(appearance(v),style.splash,true,.95);
      gradient([0,0,w,h],style.pane+'ff',style.pane+'00');
      gradient([0,0,230,h],style.pane+'ef',style.pane+'00');
      const color=layouts.accents[i%5];
      edge(0,0,w,4,color);
      text(v.title,style.title);text(v.sub,style.sub,faint,false);
      text(v.score||v.tag,style.score,color);text(v.place,style.place);
      if(v.badge){
        rect(style.chip,style.top+'db',color,5);
        text(v.badge,style.badgeText,color,false);
      }
      const badge=v.strip[0]?.[2];
      if(badge&&badge!==v.art&&art.has(badge)){
        rect(style.badge,style.top+'ee',color);image(badge,style.badge);
      }
      g.restore();
    });
    footer();return;
  }
  if(pulls){
    image(appearance(row),[430,-30,330,316],true,.48);
    gradient([373,0,387,280],style.top+'f0',style.top+'00');
    text(row.header,style.brand,faint);text(row.title,style.title,accent);
    text(row.score,style.score,accent);text(row.place,style.place);
    text(row.sub,style.sub,faint,false);
    text(row.legend,style.note,accent,false);
    items.forEach((v,i)=>{
      g.save();g.translate(style.tile[0],style.topInset+i*style.step);
      rect([0,0,style.tile[2],style.tile[3]],style.pane+'de',style.edge);
      text(v.pool,style.pool);text(v.record,style.status,faint,false);
      text(v.detail||v.sub,style.values,accent);
      const [x,y,w,h]=style.prize;
      for(const [j,[id,name,cost]] of v.prizes.entries()){
        const px=x+j*(w+style.gap);
        rect([px,y,w,h],'5d3c32',style.edge,4);
        const present=image(id,[px+1,y+1,w-2,h-31],true);
        if(!present)text(name,[px+2,y,w-4,h-32,15,1]);
        edge(px,y+h-30,w,30,'f7e9d6');
        text(cost,[px+1,y+h-30,w-2,30,18,1],'38231c');
      }
      if(v.prizes.length>0&&v.prizes.length<=3){
        text(v.score+'   '+v.place,style.result,accent);
        text(v.prizes.map(p=>p[1]).join('  ·  '),style.resultName,faint,false);
      }
      if(!v.prizes.length){
        text(v.caption,[20,121,394,41,20],faint,false);
        text(v.score,[20,159,393,55,33],accent);
        text(v.place,[416,144,277,73,30,2]);
      }
      g.restore();
    });
    footer();return;
  }

  const [ax,ay,aw,ah]=style.splash;
  const artId=appearance(row);
  const foreground=art.get(artId);
  if(foreground){
    image(artId,[0,0,width,style.strip[1]+40],true,.07);
    image(artId,[ax,ay,aw,ah],false,.99);
    const [x,,w]=style.veil;
    gradient([x,0,w/2,height],style.top+'00',style.top+'98');
    gradient([x+w/2,0,w/2,height],style.top+'98',style.top+'00');
    gradient([0,0,width,207],style.top+'ff',style.top+'00',true);
    gradient([0,0,aw*.75,height],style.top+'a5',style.top+'00');
    gradient([0,style.strip[1]-126,width,height-style.strip[1]+126],style.end+'00',style.end+'ff',true);
  }
  text(row.header,style.brand,accent);text(row.title,style.title);
  text(row.sub,style.sub,ink,false);text(row.art?row.name:'',style.caption);
  text(row.caption,style.scoreLabel,faint,false);text(row.score||row.tag,style.score,accent);
  const [fx,fy,fw]=style.fields;
  row.rows.forEach(([title,value],i)=>{
    const span=style.row,y=fy+i*span;
    text(title,[fx,y,fw*.47,span,style.size-1],faint,false);
    text(value,[fx+fw*.48,y,fw*.52,span,style.size,2]);
    edge(fx,y+span-1,fw,.85,style.edge+'70');
  });
  if(row.axes.length>=3)radar(g,row.axes,style,text);
  else {
    if(row.mark){
      text(row.legend,style.poster,faint);
      text(row.mark,style.percent,accent);
      text(row.note,style.ratio,ink,false);
    }
  }
  text(row.tag,style.rankTag,faint,false);text(row.place,style.place);
  if(row.axes.length>=3&&row.mark)text(row.note,style.tied,accent,false);
  const [x,y,sw,h]=style.strip,n=row.strip.length,gap=10,w=(sw-gap*(n-1))/n;
  for(const [i,[key,value,id]] of row.strip.entries()){
    const l=x+i*(w+gap),tone=layouts.accents[i%5];
    rect([l,y,w,h],style.pane+'ed',tone,9);
    const draw=art.has(id);
    if(draw){
      image(id,[l+6,y+3,w-12,h*.57]);
      text(key,[l+5,y+h*.57,w-10,h*.19,17,1],faint,false);
      text(value,[l+5,y+h*.76,w-10,h*.20,21,1],tone);
    }else{
      text(key,[l+6,y+h*.11,w-12,h*.3,20,1],faint,false);
      text(value,[l+6,y+h*.4,w-12,h*.45,36,1],tone);
    }
  }
  footer();
}

// Lucian #154 Overlapping skill radar. Same equiangular axes, axis labels,
// four quarter rings and normalized coordinates as vendor/lucian/insights.
function radar(g,axes,style,text){
  const [x,y,w,h]=style.radar,k=Math.min(w/300,h/224),cx=x+w/2,cy=y+h/2;
  const path=(v,fill)=>{
    g.beginPath();
    axes.forEach(([, ,grade],i)=>{
      const a=-Math.PI/2+i*2*Math.PI/axes.length,r=87*k*(fill?grade/10000:v);
      g.lineTo(cx+Math.cos(a)*r,cy+Math.sin(a)*r);
    });
    g.closePath();g.strokeStyle=css(style.accent+(fill?'ff':'66'));g.lineWidth=fill?2:1;
    if(fill){g.fillStyle=css(style.accent+'41');g.fill();}
    g.stroke();
  };
  layouts.rings.forEach(r=>path(r,false));path(1,true);
  axes.forEach(([label,grade],i)=>{
    const a=-Math.PI/2+i*2*Math.PI/axes.length;
    text(label+' '+grade,[cx+Math.cos(a)*105*k-42*k,cy+Math.sin(a)*97*k-13*k,84*k,26*k,15*k,1],style.ink);
  });
}

function readable(r){
  return [r.header,r.title,r.sub,r.caption,r.score,r.tag,r.place,r.note,
    r.mark?r.legend+' '+r.mark:'',r.detail,r.record,
    ...r.rows.map(([k,v])=>k+'  '+v),
    ...r.strip.map(([k,v])=>k+'  '+v),
    ...r.axes.map(([k,v])=>k+'  '+v),
    ...r.prizes.map(([,k,v])=>k+'  '+v),r.meta,r.stamp].filter(Boolean).join('\n');
}

export function card(data,item,include,mode='B2',page=[item],index=0){
  if(!include||data.published){
    if(mode==='B1'||mode==='B3')mode='B2';
    page=[item];index=0;
  }
  const list=sheetRows(page,index,mode).map(i=>ticket(data,page[i],include));
  const first=list[0];
  if(mode==='B3'){
    first.title=first.pullTitle;first.legend=first.pullNote;
    first.sub=first.pullCount.replace('{n}',String(list.length));
  }
  const root=node('article','not-prose w-full min-w-0 max-w-full');
  if(data.published)root.dataset.publishedCard='';else root.dataset.privateCard='';
  root.dataset.layout=mode;
  const caption=list.map(readable).join('\n\n');
  const canvas=node('canvas','w-full h-auto rounded-xl');
  canvas.setAttribute('role','img');
  canvas.setAttribute('aria-label',first.title+' · '+first.place);
  const desc=node('div','sr-only whitespace-pre-wrap',caption);
  root.append(canvas,desc);
  root.setAttribute('aria-busy','true');
  const ready=artFor(list,mode,data.labels).then(art=>{
    if(!root.isConnected)return;
    canvasPage(canvas,mode,list,art);root.removeAttribute('aria-busy');
  }).catch(()=>{
    canvas.remove();desc.classList.remove('sr-only');root.removeAttribute('aria-busy');
  });
  images.set(root,{ready,caption});
  return root;
}
export async function rendered(root,ext){
  const image=images.get(root);
  if(!image)return;
  await image.ready;
  const canvas=root.querySelector('canvas');
  if(!canvas||canvas.width<=300)throw Error('Failed to render');
  return {png:ext==='txt'?'':canvas.toDataURL('image/png'),text:image.caption};
}

export function sheetSelector(lang,page,index,check,onChange){
  const tr=s=>t(lang,s);
  const box=node('div','not-prose flex flex-wrap items-center gap-2 my-3');
  const select=node('select','du-select w-full max-w-full');
  select.dataset.sheetMode='';
  const group=node('label','du-fieldset grow min-w-0 basis-64');
  group.append(node('span','du-fieldset-legend',tr('分享版式|分享版式|共有レイアウト')),select);
  const choices=[['B2','横版 · 单项成绩|橫式 · 單項成績|横型 · 単項目'],
    ['B4','方版 · 单项成绩|方形 · 單項成績|正方形 · 単項目']];
  if(page.length>1)choices.push(['B1','多榜合辑|多榜合輯|複数の順位']);
  if(page[index].code==='A05')choices.push(['B3','抽卡战报|抽卡戰報|ガチャレポート']);
  for(const [key,label] of choices){
    const multi=key==='B1'||key==='B3';
    const title=tr(label)+(multi?' · '+sheetRows(page,index,key).length+tr(' 项| 項| 件'):'');
    select.append(new Option(title,key));
  }
  const current=()=>{
    for(const option of select.options)if(['B1','B3'].includes(option.value))option.disabled=!check.checked;
    if(select.selectedOptions[0].disabled)select.value='B2';
    return select.value;
  };
  select.onchange=check.onchange=()=>onChange(current());
  box.append(group);return box;
}
