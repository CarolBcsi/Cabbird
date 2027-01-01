import {link000} from '../vendor/skiper/links.mjs';
import {shell,regionalNavigation} from '../render.mjs';
import {redeem} from '../.cache/table-ssr.mjs';
import {matrix} from '../matrix.mjs';
import {validRegion,check} from './receipts.mjs';
import {publicScope,standings} from './public.mjs';
import {directory,kindOf} from './handbook.mjs';
import {codes,t,languages,groups,paths,regionText,label,scoreText,scopeText,encounterLink,encounterName,low,adjusted,pct} from './catalog.mjs';

export function rankScope(search){
  for(const k of search.keys())check(['region','lang','code','group','cohort','offset'].includes(k)&&search.getAll(k).length===1,400);
  const {region='jp',lang='zh-CN',group='',code='',cohort='',offset='0'}=Object.fromEntries(search);
  check(validRegion(region)&&languages.includes(lang)&&(!code||codes.includes(code)),400);
  check(!group||Object.hasOwn(groups,group)&&(!code||code[0]===group),400);
  check(/^\d{1,5}$/.test(offset)&&Number(offset)<=20000&&Number(offset)%40===0,400);
  check(!cohort||code&&/^[a-z0-9./-]{1,179}$/.test(cohort),400);
  return {region,lang,group:group||code[0]||'',code,cohort:publicScope(code,cohort),offset:Number(offset)};
}

export const route=(data,params={},hash='view')=>{
  const q=new URLSearchParams();
  for(const [key,val] of Object.entries({...data,...params}))
    if(['region','lang','group','code','cohort','offset'].includes(key)&&val)q.set(key,val);
  return '/rank?'+q.toString()+'#'+hash;
};

function actions($,node,tr) {
  const section=$('<section data-mine id="mine" class="not-prose space-y-3 scroll-mt-28" data-pagefind-ignore></section>');
  section.append($('<h2 class="text-xl font-bold"></h2>').text(tr('我的成绩|我的成績|自分の記録')));
  const msg=tr('在蓝源日报插件中同步成绩，生成一次性查榜码。10 分钟内使用，登录后可查看 30 分钟。|在藍源日報外掛中同步成績，產生一次性查榜碼。10 分鐘內使用，登入後可查看 30 分鐘。|プラグインで記録を同期し、ワンタイムコードを発行してください。発行後10分以内に入力すると30分間閲覧できます。');
  const hint=$('<p id="private-hint"></p>').text(msg);
  // No input has a name. Without the active handler a submit can never
  // append a code to a URL, a form replay, an archive or a search index.
  const form=$('<form hidden autocomplete="off" data-proof class="flex flex-wrap items-end gap-2"></form>');
  const field=$('<label class="du-fieldset min-w-0 grow"></label>');
  field.append($('<span class="du-fieldset-legend"></span>').text(tr('一次性查榜码|一次性查榜碼|ワンタイムコード')),
    $('<input class="du-input w-full font-mono" type="password" maxlength="48" autocomplete="off" spellcheck="false" autocorrect="off" required aria-describedby="private-hint" />'));
  const button=(key,text)=>$('<button type="button" class="du-btn du-btn-soft"></button>').attr('data-'+key,'').text(tr(text));
  form.append(field,$(redeem(tr('查看名次|查看名次|順位を見る'))));
  const enabled=$('<div hidden data-signed class="flex flex-wrap gap-2"></div>');
  enabled.append(button('update','刷新|重新整理|更新'),button('leave','退出并清空此页|登出並清除此頁|ログアウト'));
  const work=$('<div hidden data-personal class="space-y-3"></div>');
  const controls=$('<div class="flex flex-wrap gap-2"></div>');
  controls.append(button('back','上一页|上一頁|前へ'),button('more','下一页|下一頁|次へ'));
  work.append($('<div data-receipts></div>'),$('<div data-panels></div>'),$('<div data-targets class="space-y-2"></div>'),$('<div data-choice class="flex gap-2 flex-wrap"></div>'),$('<div data-sheet></div>'),controls,$('<div data-observations></div>'));
  const notice=$('<p role="status" aria-live="polite" data-rank-status></p>');
  notice.text(tr('个人查询需要启用 JavaScript，公开排名可直接浏览。|個人查詢需要啟用 JavaScript，公開排名可直接瀏覽。|個人記録の照会には JavaScript が必要です。公開順位はそのまま読めます。'));
  section.append(hint,form,enabled,notice,work);
  node.append(section);
}

export async function rankPage(template,scope,pool,calendar,labels={},recipes={},encounters={}) {
  const {region,lang,group,code,cohort,offset}=scope;
  const tr=v=>t(lang,v);
  const title=tr('欧非榜|歐非榜|運ランキング');
  const {out:$,body}=shell(template,title,'/rank');
  const pools=Object.fromEntries((calendar?.events||[]).filter(v=>v.id&&v.occurrence)
    .map(v=>[v.occurrence,[v.name,v.start?.slice(0,10)].filter(Boolean).join(' · ')]));
  const context={lang,region,pools,labels,encounters};
  const page=(title,href,current=false)=>$('<a></a>').attr({href,...(current?{'aria-current':'page'}:{})}).text(title);
  const newBar=(text)=>$('<nav class="not-prose flex flex-wrap items-center gap-2"></nav>').attr('aria-label',tr(text));
  const controls=newBar('切换服务器|切換伺服器|サーバー切替').attr('id','view').addClass('scroll-mt-28');
  for(const r of ['cn','jp','global']) controls.append(page(regionText(lang,r),route(scope,{region:r,cohort:'',offset:0}),region===r)
    .addClass(r===region?'du-btn du-btn-sm du-btn-soft font-bold':'du-btn du-btn-sm du-btn-ghost'));
  const choose=newBar('语言|語言|言語');
  languages.forEach((l,i)=>choose.append(page(['简体中文','繁體中文','日本語'][i],route(scope,{lang:l}),lang===l)
    .addClass(l===lang?'du-btn du-btn-sm du-btn-soft':'du-btn du-btn-sm du-btn-ghost')));
  const menu=newBar('排行分类|排行分類|ランキングの分類').addClass('du-tabs du-tabs-border');
  for(const [key,name] of Object.entries({'':tr('全部|全部|すべて'),...groups})) {
    menu.append(page(tr(name),route({lang,region,group:key}),group===key)
      .addClass(group===key?'du-tab du-tab-active':'du-tab'));
  }
  const sections=new Map();
  for(const path of ['/','/wild','/hatch','/draws','/memory','/atlas','/notices','/news','/rank'])
    sections.set(path,path+'?'+new URLSearchParams({region,lang})+'#view');
  regionalNavigation(null,$,sections);
  body.attr({lang,'data-rank':JSON.stringify({region,lang,pools,recipes}), 'data-pagefind-ignore':''});
  body.append($('<div class="flex flex-wrap items-center justify-between gap-2"></div>').append(controls,choose));
  body.append($('<p></p>').append(tr('同服、同条件比较。每人每组保留一项成绩，分数相同并列。|同服、同條件比較。每人每組保留一項成績，分數相同並列。|同じサーバー・条件で比較します。各グループで1人1記録、同点は同順位です。'),
    ' ',page(tr('查我的名次|查我的名次|自分の順位を見る'),'#mine')));
  body.append(menu);
  const head=code?label(lang,code):group?tr(groups[group]):tr('可比较的项目|可比較的項目|比較できる項目');
  const h=$('<h2 id="boards" class="scroll-mt-44"></h2>').text(head);
  body.append(h);
  if(group==='E'){
    const actor=Number(cohort.split('/')[0]);
    const hero=actor>0&&labels[actor]?actor:0;
    body.append($('<div id="try-build" class="scroll-mt-28"></div>').attr('data-try-build',JSON.stringify({lang,region,hero})));
  }
  const info=pool?await standings(pool,{region,code,cohort,group,offset}):null;
  if(!code)body.append(directory($,scope,route,!!info?.items.length));
  if(!code&&info?.items.length)body.append($('<p class="text-sm"></p>').text(tr('右侧是组内最佳成绩和参与人数。只有一人时仅展示记录。命中率以 95% 置信区间下限排名，点击项目了解算法。|右側是組內最佳成績和參與人數。只有一人時僅展示紀錄。命中率以 95% 信賴區間下限排名，點選項目了解算法。|右側は最高記録と人数です。1人の場合は記録のみを表示します。獲得率は95%信頼区間の下限で比較します。項目を選ぶと計算方法が表示されます。')));
  if(group){
    const links=newBar('相关记录|相關記錄|関連記録');
    const path=new URL(paths[group],'http://localhost');
    path.searchParams.set('region',region);path.searchParams.set('lang',lang);
    if(group==='E'&&cohort&&labels[cohort.split('/')[0]]){
      path.searchParams.set('book','hero');path.searchParams.set('entry',cohort.split('/')[0]);
      path.searchParams.set('edition',lang);
    }
    if(group==='A'&&cohort){
      const [type,id]=cohort.split('/');
      if(/^[1-9]\d*$/.test(type)&&/^\d+$/.test(id)){
        path.searchParams.set('type',type);path.searchParams.set('pool',id);path.searchParams.set('source','12');
      }
    }
    if(['B','C','D'].includes(group)&&/^\d{4}-\d\d-\d\d(\/|$)/.test(cohort)){
      path.searchParams.set('day',cohort.slice(0,10));path.searchParams.set('period','1');
    }
    links.append(page(tr(groups[group])+' · '+tr('查看明细|查看明細|詳細を見る'),path.pathname+path.search+'#view').addClass('du-btn du-btn-soft du-btn-sm'));
    if(cohort)links.append(page(tr('返回全部分组|返回全部分組|条件の一覧へ'),route({region,lang,code},{} ,'boards')));
    if(code)links.append(page(tr('同类排行|同類排行|同じカテゴリ'),route({region,lang,group})));
    const pet=group==='B'||group==='C'?cohort.split('/').find(u=>/^5\d{5}$/.test(u)):null;
    if(pet&&labels[pet])links.append(page(labels[pet]+' · '+tr('图鉴|圖鑑|図鑑'),'/atlas?book=kibo&entry='+pet+'&region='+region+'&lang='+lang+'#view'));
    if(code==='E10'&&cohort){
      const dungeon=cohort.split('/')[6],href=encounterLink(context,dungeon);
      if(href)links.append(page(encounterName(context,'stage',dungeon)+' · '+tr('关卡攻略|關卡攻略|ステージ攻略'),href).addClass('du-btn du-btn-soft du-btn-sm'));
    }
    if(group==='D'&&Object.keys(recipes).length){
      const pool=cohort.split('/')[1];
      if(Object.hasOwn(recipes,pool)){
        path.searchParams.set('type','32765');path.searchParams.set('source','13');path.searchParams.set('pool',pool);
        links.find('a').first().attr('href',path.pathname+path.search+'#draws');
      }
      links.append(page(tr('试算制作材料|試算製作材料|必要素材を計算'),path.pathname+path.search+'#materials').addClass('du-btn du-btn-soft du-btn-sm'));
    }
    body.append(links);
  }
  if(cohort)body.append($('<h3></h3>').text(scopeText(context,code,cohort)));
  if(code)body.append(directory($,scope,route,!!info?.items.length));
  if(group==='E'&&(!code||code==='E02'))body.append($('<p class="text-sm"></p>').text(tr(code==='E02'?
    '进度按图鉴已收录的技能等级计算，实际可升等级受版本与突破限制。|進度按圖鑑已收錄的技能等級計算，實際可升等級受版本與突破限制。|図鑑に収録されたレベルが基準です。育成上限はバージョン・突破で変わります。':
    '只比同角色、同版本和相同养成阶段。单项高低不代表整套配装强弱。|只比同角色、同版本和相同養成階段。單項高低不代表整套配裝強弱。|同一キャラ・同一バージョン・同じ育成段階での比較です。個別の数値だけで強さは決まりません。')));
  if(code&&kindOf(code)==='board'&&!(info?.items.length&&info.items.every(row=>row.limited)))body.append($('<p></p>').text(adjusted.has(code)?
    tr('先看实际命中数与尝试数。排名取 95% 威尔逊区间下限，样本少时更保守。并列者合计展示。|先看實際命中數與嘗試數。排名取 95% 威爾遜區間下限，樣本少時更保守。並列者合計展示。|実測の割合を表示し、95% Wilson 区間の下限で順位を決めます。同順位の実績は合計して表示します。'):
    low.has(code)?tr('数值越小越靠前。|數值越小越靠前。|小さい順です。'):tr('数值越大越靠前。|數值越大越靠前。|大きい順です。')));
  if(!info?.items.length) {
    if(!code||kindOf(code)==='board'||!info)body.append($('<p role="status"></p>').text(!info?tr('服务暂不可用，稍后再试。|服務暫不可用，稍後再試。|時間をおいて再度お試しください。'):
      tr('这组还没有满足比较条件的记录。个人成绩需先在插件中单独开启同步。|這組還沒有滿足比較條件的記錄。個人成績需先在外掛中單獨開啟同步。|この条件に合う記録はまだありません。プラグインで個人記録の同期を有効にしてください。')));
  }else if(cohort&&info.items[0].limited){
    body.append($('<p></p>').append($('<strong class="tabular-nums"></strong>').text(info.items[0].n+tr(' 人参与| 人參與| 人が参加')),
      ' · ',tr('仅计人数|僅計人數|人数のみ')));
    body.append($('<p></p>').text(tr('用插件查榜码查看自己的配装和同条件名次。|用外掛查榜碼查看自己的配裝和同條件名次。|プラグインの照会コードで自分の装備と同条件の順位を確認できます。')));
  }else{
    if(info.items.some(row=>row.limited))body.append($('<p></p>').text(tr(
      '配装细节和个人名次仅本人可查。装备组合或人数不足三人的角色组只公开参与人数。|配裝細節和個人名次僅本人可查。裝備組合或人數不足三人的角色組只公開參與人數。|装備の詳細と個人順位は本人のみ確認できます。装備構成別と3人未満のキャラグループは人数のみ公開します。')));
    const performance=row=>{
      if(row.limited)return $('<span></span>').text(tr('仅计人数|僅計人數|人数のみ'));
      const key=row.code||code,value=row.value??row.best,e=row.evidence;
      const score=scoreText(lang,key,value,row.cohort||cohort);
      const rate=adjusted.has(key)&&e?.trials>0;
      const main=rate?pct(lang,e.hits/e.trials):score;
      const out=$('<div class="tabular-nums"></div>').append($('<strong></strong>').text(main));
      const detail=text=>out.append($('<div class="text-sm"></div>').text(text));
      if(rate){
        detail((row.tied>1?tr('合计 |合計 |合計 '):'')+e.hits+' / '+e.trials);
        if(cohort)detail(tr('下限 |下限 |下限 ')+score);
      }
      if(e?.item&&key!=='A02')detail(labels[e.item]||tr('获得 |獲得 |獲得 ')+e.item);
      if(key==='A09'&&e?.awards?.length)detail(e.awards.map(id=>labels[id]||String(id)).join('、'));
      return out;
    };
    const cols=(cohort?['名次|名次|順位','成绩|成績|記録','同分人数|同分人數|同点人数','参与人数|參與人數|人数']:
      ['项目|項目|項目','比较条件|比較條件|比較条件','组内最佳|組內最佳|最高記録','人数|人數|人数']).map(tr);
    const same=row=>code==='E03'&&row.n===row.tied;
    const single=tr('仅记录|僅紀錄|記録のみ');
    const values=info.items.map(row=>cohort?[row.n===1?single:same(row)?tr('达成|達成|達成'):String(row.rank),performance(row),String(row.tied),String(row.n)]:
      [page(label(lang,row.code),route({region,lang,code:row.code},{},'boards')),
       page(scopeText(context,row.code,row.cohort),route({region,lang,code:row.code,cohort:row.cohort},{},'boards')),
       performance(row),String(row.n)]);
    const mobile=$('<ul class="du-list sm:hidden not-prose" role="list"></ul>').attr('aria-label',head);
    for(const row of info.items){
      const entry=$('<li class="du-list-row items-center"></li>');
      const copy=$('<div class="du-list-col-grow col-span-2 min-w-0 break-words"></div>');
      if(cohort){
        copy.append($('<strong></strong>').text(row.n===1?single:same(row)?tr('达成|達成|達成'):tr('第 |第 |第 ')+row.rank+tr(' 名| 名| 位')),
          $('<div class="text-sm"></div>').text((row.tied>1?row.tied+tr(' 人同分，共 | 人同分，共 | 人同点、計 '):tr('共 |共 |計 '))+row.n+tr(' 人')));
        entry.append(copy,performance(row).addClass('text-end'));
      }else{
        copy.append(page(label(lang,row.code),route({region,lang,code:row.code},{},'boards')),
          $('<div class="text-sm break-words"></div>').append(page(scopeText(context,row.code,row.cohort),
          route({region,lang,code:row.code,cohort:row.cohort},{},'boards'))));
        entry.append(copy,$('<div class="text-end"></div>').append(performance(row),
          $('<div class="text-sm"></div>').text(row.n+tr(' 人'))));
      }
      mobile.append(entry);
    }
    body.append(mobile,$('<div class="hidden sm:block"></div>').append(matrix($,head,cols,values)));
  }
  if(info){
    const pager=newBar('翻页|翻頁|ページ');
    if(offset)pager.append(page(tr('上一页|上一頁|前へ'),route(scope,{offset:offset-40},'boards')).addClass('du-btn du-btn-sm'));
    if(info.more)pager.append(page(tr('下一页|下一頁|次へ'),route(scope,{offset:offset+40},'boards')).addClass('du-btn du-btn-sm'));
    if(pager.children().length)body.append(pager);
    body.append($('<p class="text-sm"></p>').text(tr('仅包含主动参与的账号，工作量与概率分开统计。规则版本 |僅包含主動參與的帳號，工作量與機率分開統計。規則版本 |参加を選んだ記録だけを集計します。件数と確率は別集計です。ルール ')+info.rule));
    actions($,body,tr);
  }
  body.find('a[href]:not(.du-btn,.du-tab)').addClass(link000+' w-fit max-w-full break-words');
  return $.html();
}
