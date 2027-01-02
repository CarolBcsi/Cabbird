// Offline share layouts B1–B4. Both renderers consume the local native
// constants from rank_templates.hpp and the same whitelisted ticket fields.
// No external fonts, scripts, styles or account identifiers in exports.
import {ticket,sheetRows,siteName} from './share-data.mjs';
import {profileArt,profileLines,profileFor} from './profile-sheet.mjs';
import {node} from './private-tools.mjs';
import {t,regionText,statFormat,statLabel} from './catalog.mjs';
const layouts=typeof __SCORE_TEMPLATES__==='undefined'?null:__SCORE_TEMPLATES__;
const images=new WeakMap();
const imageID=id=>Number.isSafeInteger(id)&&id>0&&id<100000000;
async function artFor(items,format,labels){
  const art=new Map();
  for(const row of items){
    const model=(format==='B2'||format==='B4')?row.profile:null;
    const trusted=new Set(profileArt(model));
    const ids=model?[...trusted]:[row.art||row.cover];
    if(format==='B1')ids.push(row.strip[0]?.[2]);
    if(format==='B3')ids.push(...row.prizes.map(v=>v[0]));
    if(!model&&(format==='B2'||format==='B4'))ids.push(...row.strip.map(v=>v[2]));
    for(const id of ids){
      if(!imageID(id)||art.has(id))continue;
      // Unknown IDs may be from a new release. Keep the text and avoid
      // requesting a guessed path or showing a different character.
      if(labels && id!==row.cover && !labels[id] && !trusted.has(id))continue;
      const image=new Image();
      image.decoding='async';
      image.referrerPolicy='no-referrer';
      image.src='/game/portraits/'+id+(id>8100000&&id<8101000?'.png':'.webp');
      art.set(id,image);
    }
  }
  await Promise.all([...art].map(async([id,im])=>{try{await im.decode();}catch{art.delete(id);}}));
  return art;
}
const css=hex=>'#'+hex;
function canvasPage(canvas,mode,items,art){
  const row=items[0];
  const sheet=(mode==='B2'||mode==='B4')&&row.profile;
  let style=layouts[mode];
  if(sheet){
    const [,top,end,pane,edge,accent,faint,ink]=layouts.tones[sheet.tone]||layouts.tones[0];
    style={...style,...layouts[mode==='B2'?'P2':'P4'],top,end,pane,edge,accent,faint,ink};
    const extension=Math.max(0,sheet.effects.length-(mode==='B2'?2:3))*(mode==='B2'?23:28);
    style.page=[style.page[0],style.page[1]+extension];
    style.effects=style.effects.slice();style.effects[3]+=extension;
    style.footer=style.footer.slice();style.footer[1]+=extension;
  }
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
    const digits=sheet&&/^[0-9Lv. /+#,%×★–—-]+$/u.test(content);
    const font=s=>(bold?'700 ':'400 ')+s+'px '+(digits?'"Segoe UI",':'')+'"Microsoft YaHei UI","PingFang SC","Noto Sans CJK SC",sans-serif';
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

  if(sheet){
    paintProfile({g,text,rect,image,gradient,edge,art,radar,style,row,ink,faint,accent,width,height,mode});
    return;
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

// Two player-selected reference sheets. The same positions, material ramps
// and slot order are compiled into the offline writer (rank_painter.hpp).
function paintProfile({g,text,rect,image,gradient,edge,art,radar,style:s,row:r,ink,faint,accent,width,height,mode}){
  const m=r.profile,wide=mode==='B2',hero=m.hero;
  const [,,sceneW,sceneH]=s.scene,base=s.deck[1];
  const round=(id,x,y,d,selected=true)=>{
    g.save();
    rect([x,y,d,d],s.pane+'d9',selected?s.edge:s.edge+'66',d/2);
    g.clip();
    if(id)image(id,[x+1,y+1,d-2,d-2],false,selected?1:.42);
    g.restore();
  };
  const chip=(x,y,w,h,label,active)=>{
    rect([x,y,w,h],active?s.pane+'f2':s.top+'b8',active?s.edge:'',h/2);
    text(label,[x+2,y,w-4,h,14,1],active?ink:faint,active);
  };
  // A continuous backdrop, never a replacement character when art is absent.
  if(hero)image(m.back,[0,0,width,wide?620:960],true,.215);
  else image(m.art,[-width*.07,-height*.35,width*1.25,height*1.6],true,.10);
  gradient([0,0,width,base],s.top+'08',s.top+'66');
  gradient([0,0,sceneW,sceneH],s.accent+'38',s.top+'00');
  const splash=hero?s.portrait:[47,wide?55:110,sceneW-70,wide?272:334];
  image(m.art,splash);
  gradient([sceneW-88,0,107,base],s.top+'00',s.top+'bf');
  gradient([sceneW+19,0,75,base],s.top+'bf',s.top+'00');
  gradient([0,0,sceneW,100],s.top+'df',s.top+'00',true);
  gradient([0,0,136,base],s.top+'95',s.top+'00');
  gradient([0,base-120,sceneW+20,120],s.top+'00',s.top+'f1',true);
  const typeW=m.type.length*32,offset=typeW+3;
  for(const [i,[key,,id]] of m.type.entries()){
    const x=s.name[0]+i*32,y=s.name[1]+s.name[3]/2-15;
    if(!image(id,[x,y,31,31]))text(key,[x,y,30,30,18,1],accent);
  }
  const [nx,ny,nw,nh,sz]=s.name;
  text(m.unit,[nx+offset,ny,nw-offset,nh,sz]);
  text(m.level,s.level);text(m.kind,s.kind,accent);
  if(m.note)text(m.note,s.identity,faint,false);
  if(hero&&m.steps.length){
    const [tx,ty,tw]=s.tuning;
    if(m.emblem)image(m.emblem,s.medal);
    m.steps.forEach((_,i)=>{
      const active=i<m.stage,y=ty+i*s.tuneGap;
      round(0,tx,y,tw,active);
      text(['I','II','III','IV','V','VI'][i],[tx,y,tw,tw,16,1],active?accent:faint+'94',active);
    });
  }
  const [sx,sy,diam]=s.skills;
  const step=Math.min(s.abilityGap,(s.level[1]-sy-7)/Math.max(m.skills.length,1));
  const size=Math.min(diam,step-8);
  m.skills.forEach(([name,level,id],i)=>{
    const y=sy+step*i;
    round(id,sx,y,size);
    if(!id)text(name,[sx+3,y,size-6,size,13,1]);
    chip(sx+size-19,y+size-15,48,21,level,true);
  });
  // Weapon first, then permanent character values. Dynamic bonuses never
  // enter a displayed stat a second time.
  const [wx,wy,ww,wh]=s.arm;
  if(m.weapon.length){
    const [label,detail,id,fields]=m.weapon;
    const dx=id?wh+4:0,w=ww-dx;
    if(id)image(id,[wx,wy,wh,wh]);
    text(label,[wx+dx,wy,w*.55,33,24]);
    text(detail,[wx+dx+w*.55,wy,w*.45,33,16,2],accent);
    if(!fields.length)text(m.subtitle,[wx+dx,wy+37,w,35,19],faint);
    const divide=fields.findIndex(([,value])=>value.startsWith('Lv.'));
    const lines=divide>0?[fields.slice(0,divide),fields.slice(divide)]:[fields.slice(0,3),fields.slice(3)];
    const two=lines[1].length>0;
    for(let j=0;j<(two?2:1);j++){
      const a=lines[j];
      if(a.length)text(a.map(([k,v])=>k+' '+v).join('    '),[wx+dx,wy+33+j*25,w,25,two?16:18],j?faint:ink,j===0);
    }
  }else{
    text(hero?m.kind:m.subtitle,[wx+4,wy+7,ww-8,36,22]);
    text(hero?m.subtitle:m.extra,[wx+4,wy+43,ww-8,38,23],accent);
  }
  const [fx,fy,fw,fh]=s.metrics;
  const n=m.stats.length,cols=n>8||hero&&!wide&&n>=5&&m.skills.length?2:1,rows=Math.ceil(n/cols),col=fw/cols;
  const h=Math.min(fh/Math.max(rows,1),wide?43:41);
  for(const [i,[key,value,icon]] of m.stats.entries()){
    const x=fx+Math.floor(i/rows)*col,y=fy+(i%rows)*h,w=col-(cols===1?0:11);
    const focus=key===r.caption;
    if(i%rows%2===0)rect([x,y,w,h-1],s.top+'49','',3);
    const d=Math.min(h-5,cols===1?25:19);
    const inset=image(icon,[x+8,y+(h-d)/2,d,d])?d+15:9;
    const split=w*(cols===1?.50:.59);
    text(key,[x+inset,y,split-inset,h,cols===1?19:wide?15:17],focus?accent:faint,focus);
    text(value,[x+split,y,w-split-8,h,cols===1?23:wide?18:20,2],focus?accent:ink);
  }
  if(hero&&!wide&&n>=5&&n<=8&&r.axes.length>=3){
    const top=fy+h*rows+5,hh=(fh-h*rows-6)/Math.max(1,Math.ceil(m.skills.length/2));
    for(const [i,[key,value,id]] of m.skills.entries()){
      const x=fx+(i%2)*fw/2,y=top+Math.floor(i/2)*hh,d=Math.min(hh-3,35);
      const dx=image(id,[x+7,y+(hh-d)/2,d,d])?d+14:9;
      text(key,[x+dx,y,fw/2-dx-70,hh,17],faint,false);
      text(value,[x+fw/2-70,y,52,hh,18,2],accent);
    }
  }
  if(!n&&m.skills.length){
    const hh=Math.min(44,fh/m.skills.length);
    for(const [i,[key,value]] of m.skills.entries()){
      text(key,[fx,fy+i*hh,fw*.68,hh,19]);text(value,[fx+fw*.68,fy+i*hh,fw*.32,hh,22,2],accent);
    }
  }
  const [rx,ry,rw,rh]=s.record;
  if(r.axes.length>=3)radar(g,r.axes,s,text);
  else {
    const [x,y,w,h]=s.radar;
    const slots=m.skills.filter(v=>v[2]);
    if(slots.length){
      const k=Math.min(49,(h-8)/slots.length);
      slots.forEach(([v,value,id],i)=>{
        image(id,[x+14,y+4+i*k,k-3,k-3]);
        text(v,[x+k+16,y+4+i*k,w-k-88,k,16]);
        text(value,[x+w-72,y+4+i*k,62,k,17,2],accent);
      });
    }else image(m.emblem||m.art,[x+26,y+15,w-52,h-30]);
  }
  const upper=m.partner.length?m.partner[0]+'  '+m.partner[1]:hero?m.subtitle:(m.weapon.length?m.extra:'');
  const partnerGap=m.partner[2]?rh*.26:0;
  if(partnerGap)image(m.partner[2],[rx+8,ry-3,partnerGap,partnerGap]);
  text(upper,[rx+15+partnerGap,ry,rw-30-partnerGap,rh*.23,17,1],accent);
  text(r.title,[rx+6,ry+rh*.26,rw-12,rh*.21,15,1],faint,false);
  text([hero?r.caption:'',r.score,r.place].filter(Boolean).join('    '),[rx+8,ry+rh*.47,rw-16,rh*.27,19,1]);
  text([r.tag,r.axes.length>=3&&hero?r.note:r.mark].filter(Boolean).join('  ·  '),
    [rx+6,ry+rh*.76,rw-12,rh*.2,14,1],faint,false);
  const [bx,by,bw,bh]=s.deck;
  const gap=8,cells=m.gear,box=(bw-gap*(cells.length-1))/Math.max(1,cells.length);
  const thin=!hero&&!m.gear.some(x=>x[3].length)&&m.effects.length>0;
  const dh=thin?bh*(wide?.53:.55):bh;
  for(const [i,[label,detail,id,fields]] of cells.entries()){
    const x=bx+(box+gap)*i,side=wide?55:82;
    rect([x,by,box,dh],s.pane+'cf',s.edge+'da',8);
    if(!hero){
      const stat=fields.length?dh*(fields.length>2?.40:.52):dh;
      text(label,[x+4,by+1,box-8,stat*.38,wide?16:18,1],faint,false);
      text(detail,[x+5,by+stat*.35,box-10,stat*.59,wide?30:38,1],accent);
      fields.forEach(([k,v],j)=>{
        const step=(dh-stat-5)/fields.length;
        text(k,[x+8,by+stat+j*step,box*.42,step,15],faint,false);
        text(v,[x+box*.45,by+stat+j*step,box*.55-9,step,16,2]);
      });
      continue;
    }
    const dx=wide?side+10:6,y=by+(wide?4:side+2);
    image(id,[wide?x+4:x+(box-side)/2,by+2,side,side]);
    text(label,[x+dx,y,box-dx-6,wide?26:25,wide?18:17,wide?0:1]);
    text(detail,[x+dx,y+25,box-dx-6,wide?23:24,15,wide?0:1],accent);
    const start=wide?59:137;
    const step=Math.min(wide?22:25,(dh-start-6)/Math.max(1,fields.length));
    fields.forEach(([k,v],j)=>{
      text(k,[x+9,by+start+j*step,box*.62-10,step,15],faint,false);
      text(v,[x+box*.62,by+start+j*step,box*.38-9,step,16,2]);
    });
  }
  let [ex,ey,ew,eh]=s.effects;
  if(thin||!m.gear.length){
    const from=by+(m.gear.length?dh+5:0);
    eh+=ey-from;ey=from;
  }
  const dy=Math.min(wide?25:36,eh/Math.max(1,m.effects.length));
  m.effects.forEach(([k,v],j)=>{
    const lw=wide?183:178,y=ey+j*dy;
    text(k,[ex+6,y,lw-8,dy,wide?15:17],accent);
    text(v,[ex+lw,y,ew-lw-6,dy,wide?16:18],ink,false);
  });
  const foot=[r.header,m.base,r.meta].filter(Boolean).join('    /    ');
  text(foot,s.footer,faint,false);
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
    ...profileLines(r.profile),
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
  if(first.comparison&&first.profile&&['B2','B4'].includes(mode))
    first.profile.effects.push(first.comparison);
  // A collection only exports the summaries it displays, including its alternative text.
  if(mode==='B1'||mode==='B3')for(const row of list)delete row.profile;
  if(mode==='B3'){
    first.title=first.pullTitle;first.legend=first.pullNote;
    first.sub=first.pullCount.replace('{n}',String(list.length));
  }
  return renderTicket(data,list,mode);
}

function renderTicket(data,list,mode){
  const first=list[0];
  const root=node('article','not-prose w-full min-w-0 max-w-full');
  if(data.published)root.dataset.publishedCard='';else root.dataset.privateCard='';
  root.dataset.layout=mode;
  const caption=list.map(readable).join('\n\n');
  const canvas=node('canvas','w-full h-auto rounded-xl');
  canvas.setAttribute('role','img');
  canvas.setAttribute('aria-label',[first.profile?.unit,first.title,first.place].filter(Boolean).join(' · '));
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
// A selected build or individual is shareable without entering any
// leaderboard. The read-only receipt for the account is still rechecked on
// export. Never invent a rank, population, or percentile for a private row.
function selected(data,p,includePartner){
  const hero=!!p.hero,tr=x=>t(data.lang,x);
  const [weapon,...gear]=p.gear||[];
  const summary=hero?{hero:p.hero,level:p.level,rank:p.rank,star:p.star,grade:p.grade,weapon,gear,soul:p.soul}:
    {species:p.species,day:p.day,egg:p.egg,affix:p.affix,form:p.form};
  const code=hero?'E01':p.origin===6?'C05':'B11';
  const profile={...p,work:p.work||p.jobs?.map(j=>[j.job,j.grade]),stats:p.stats?.map(([k,v])=>[k,k===6?v:v/10000])};
  if(p.positions?.length===6&&p.positions.every(x=>x?.n>=3&&x.tied)){
    profile.individuals=p.positions[0].n;
    profile.axesReference=p.positions.map(x=>[x.below,x.tied,x.median]);
  }
  const buddy=includePartner&&p.pet&&p.companion?.species===p.pet&&p.companion.patch===p.patch?p.companion:null;
  profile.partner=buddy?.species;
  const header=siteName(data.lang)+'  /  '+regionText(data.lang,data.region);
  const title=hero?tr('角色面板|角色面板|キャラ情報'):p.current?tr('奇波现状|奇波現況|現在のキボ'):
    tr('获得时记录|獲得時記錄|入手時の記録');
  const meta=[p.patch?'v'+p.patch:'',p.day||data.asOf?.slice(0,10)].filter(Boolean).join('   ·   ');
  const entry={header,title,meta,axes:[],rows:[],strip:[],prizes:[],art:p.hero||p.species};
  const sheet=profileFor(data,{summary,code,profile},entry);
  if(!sheet)return;
  entry.profile=sheet;
  if(hero){
    const lead=profile.stats?.find(([k])=>k===5)||profile.stats?.[0];
    if(lead){
      entry.caption=statLabel(data.lang,lead[0]);
      entry.score=statFormat(data.lang,lead[0],lead[1]);
    }
    entry.tag=sheet.kind;
  }else{
    entry.score=sheet.level;
    entry.tag=sheet.kind;
  }
  if(buddy){
    const mate=selected(data,{...buddy,current:true},false)?.profile;
    if(mate){
      sheet.partner=[sheet.partner[0]||tr('同行奇波|同行奇波|パートナー'),mate.unit,mate.art];
      const text=[mate.unit,mate.level,mate.kind,mate.extra].filter(Boolean).join('   ');
      sheet.effects.push([sheet.partner[0],text,0]);
      const groups=(key,items)=>{
        for(let i=0;i<items.length;i+=3)sheet.effects.push([i?'':key,items.slice(i,i+3).join('    '),0]);
      };
      groups(mate.subtitle,mate.stats.map(([k,v])=>k+' '+v));
      groups(tr('搭档资质|搭檔資質|パートナーの素質'),mate.gear.map(([k,v,,details])=>
        k+' '+v+(details[0]?' ('+details[0][1]+')':'')));
      sheet.effects.push(...mate.effects);
    }
  }
  return entry;
}

export function profilePreview(data,p,include){
  if(!layouts||!data.sheetBook||!p)return;
  if(!selected(data,p,false))return;
  const host=node('div','not-prose w-full min-w-0 space-y-2');
  host.dataset.profilePreview='';
  const frame=node('div','w-full min-w-0');
  const check=include||node('input','du-checkbox');
  const controls=sheetSelector(data.lang,[{code:''}],0,check,mode=>paint(mode),true);
  const select=controls.querySelector('select');
  let current;
  const paint=mode=>{
    current=renderTicket(data,[selected(data,p,!!include?.checked)],mode);
    delete current.dataset.privateCard;current.dataset.profileCard='';
    frame.replaceChildren(current);
  };
  host.append(controls,frame);select.value='B4';paint('B4');
  return {host,current:()=>current,reset:()=>{if(include?.checked){include.checked=false;paint(select.value);}}};
}

export async function rendered(root,ext){
  const image=images.get(root);
  if(!image)return;
  await image.ready;
  const canvas=root.querySelector('canvas');
  if(!canvas||canvas.width<=300)throw Error('Failed to render');
  return {png:ext==='txt'?'':canvas.toDataURL('image/png'),text:image.caption};
}

export function sheetSelector(lang,page,index,check,onChange,profileOnly=false){
  const tr=s=>t(lang,s);
  const box=node('div','not-prose flex flex-wrap items-center gap-2 my-3');
  const select=node('select','du-select w-full max-w-full');
  if(profileOnly)select.dataset.profileMode='';else select.dataset.sheetMode='';
  const group=node('label','du-fieldset grow min-w-0 basis-64');
  group.append(node('span','du-fieldset-legend',tr('分享版式|分享版式|共有レイアウト')),select);
  const choices=profileOnly?[['B2','横版面板|橫式面板|横型パネル'],['B4','方版面板|方形面板|正方形パネル']]:[['B2','横版 · 单项成绩|橫式 · 單項成績|横型 · 単項目'],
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
