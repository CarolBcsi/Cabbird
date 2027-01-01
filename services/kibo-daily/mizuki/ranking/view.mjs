import {recipeReference} from '../memory-plan.mjs';
import {shell,regionalNavigation} from '../render.mjs';
import {present} from '../sections.mjs';
import {redeem} from '../.cache/table-ssr.mjs';
import {matrix} from '../matrix.mjs';
import {validRegion,check} from './receipts.mjs';
import {publicScope,standings} from './public.mjs';
import {filterKeys,filtersOf,carry,optionsFor,controls as filters} from './filters.mjs';
import {revision} from './measure.mjs';
import {directory,kindOf,eventFace} from './handbook.mjs';
import {editionText,codes,t,languages,groups,paths,regionText,label,scoreText,scopeText,encounterLink,encounterName,low,adjusted,pct} from './catalog.mjs';

export function rankScope(search){
  for(const k of search.keys())check(['region','lang','code','group','cohort','offset',...filterKeys].includes(k)&&search.getAll(k).length===1,400);
  const {region='jp',lang='zh-CN',group='',code='',cohort='',offset='0'}=Object.fromEntries(search);
  check(validRegion(region)&&languages.includes(lang)&&(!code||codes.includes(code)),400);
  check(!group||Object.hasOwn(groups,group)&&(!code||code[0]===group),400);
  check(/^\d{1,5}$/.test(offset)&&Number(offset)<=20000&&Number(offset)%40===0,400);
  check(!cohort||code&&/^[a-z0-9./-]{1,179}$/.test(cohort),400);
  const ref=filtersOf(Object.fromEntries(search),group||code[0],code);
  return {region,lang,...ref,group:group||code[0]||'',code,cohort:publicScope(code,cohort),offset:Number(offset)};
}

export const route=(data,params={},hash='view')=>{
  const q=new URLSearchParams();
  for(const [key,val] of Object.entries({...data,...params}))
    if(['region','lang','group','code','cohort','offset',...filterKeys].includes(key)&&val)q.set(key,val);
  return '/rank?'+q.toString()+'#'+hash;
};

function actions($,node,tr) {
  const section=$('<section data-mine id="mine" class="not-prose space-y-3 scroll-mt-28" data-pagefind-ignore></section>');
  section.append($('<h2 class="text-xl font-bold"></h2>').text(tr('我的成绩|我的成績|自分の記録')));
  const msg=tr('在蓝源日报插件中同步成绩，生成查榜码。请在 10 分钟内输入，回到原插件核对六位数字并批准，之后可查看 30 分钟。|在藍源日報外掛中同步成績，產生查榜碼。請在 10 分鐘內輸入，回到原外掛核對六位數字並核准，之後可查看 30 分鐘。|プラグインで記録を同期し、発行したコードを10分以内に入力します。発行元で6桁の数字を照合して許可すると30分間閲覧できます。');
  const hint=$('<p id="private-hint"></p>').text(msg);
  // No input has a name. Without the active handler a submit can never
  // append a code to a URL, a form replay, an archive or a search index.
  const form=$('<form hidden autocomplete="off" data-proof class="flex flex-wrap items-end gap-2"></form>');
  const field=$('<label class="du-fieldset min-w-0 grow"></label>');
  field.append($('<span class="du-fieldset-legend"></span>').text(tr('一次性查榜码|一次性查榜碼|ワンタイムコード')),
    $('<input class="du-input w-full font-mono" type="password" maxlength="48" autocomplete="off" spellcheck="false" autocorrect="off" required aria-describedby="private-hint" />'));
  const button=(key,text)=>$('<button type="button" class="du-btn du-btn-soft"></button>').attr('data-'+key,'').text(tr(text));
  form.append(field,$(redeem(tr('申请查榜|申請查榜|閲覧を申請'))));
  const enabled=$('<div hidden data-signed class="flex flex-wrap gap-2"></div>');
  enabled.append(button('update','刷新|重新整理|更新'),button('leave','退出并清空此页|登出並清除此頁|ログアウト'));
  const waiting=$('<div hidden data-review class="flex flex-wrap gap-2"></div>');
  waiting.append(button('check','我已在插件确认，查看成绩|我已在外掛確認，查看成績|プラグインで許可済み・記録を見る'),
    button('cancel','取消申请|取消申請|申請を取り消す'));
  const work=$('<div hidden data-personal class="space-y-3"></div>');
  const controls=$('<div class="flex flex-wrap gap-2"></div>');
  controls.append(button('back','上一页|上一頁|前へ'),button('more','下一页|下一頁|次へ'));
  work.append($('<div data-receipts></div>'),$('<div data-panels></div>'),$('<div data-targets class="space-y-2"></div>'),$('<div data-choice class="flex gap-2 flex-wrap"></div>'),$('<div data-sheet></div>'),controls,$('<div data-observations></div>'));
  const notice=$('<p role="status" aria-live="polite" data-rank-status></p>');
  notice.text(tr('个人查询需要启用 JavaScript，公开排名可直接浏览。|個人查詢需要啟用 JavaScript，公開排名可直接瀏覽。|個人記録の照会には JavaScript が必要です。公開順位はそのまま読めます。'));
  const policy=$('<details data-access-help class="du-collapse du-collapse-arrow bg-brand-soft"></details>');
  policy.append($('<summary class="du-collapse-title font-medium"></summary>').text(tr('换电脑、暂停分享或删除成绩|換電腦、暫停分享或刪除成績|端末変更・共有の停止・記録の削除')));
  const content=$('<div class="du-collapse-content space-y-2 text-sm"></div>');
  for(const [heading,detail] of [
    ['换电脑|換電腦|端末変更','在原电脑的日报排名页打开「关联设备」。用 10 分钟内有效的一次性设备码，在同服、同角色的新电脑上确认。设备码只在插件中使用，不能在这里查榜。|在原電腦的日報排名頁開啟「關聯裝置」。用 10 分鐘內有效的一次性裝置碼，在同服、同角色的新電腦上確認。裝置碼只在外掛中使用，不能在這裡查榜。|元の端末の日報で端末コードを発行し、同じサーバー・キャラの新しい端末で10分以内に入力します。1回限りの端末コードはこのページでは使用できません。'],
    ['已有档案|已有檔案|既存の記録','关联设备共享一个名次。已有档案不会自动合并，名称、截图和 UID 不能用于找回。人数按参与档案统计。|關聯裝置共用一個名次。已有檔案不會自動合併，名稱、截圖和 UID 不能用於找回。人數按參與檔案統計。|連携した端末の順位は1件です。既存記録の統合や名前・画像・UIDによる復旧はできません。人数は参加プロフィール数です。'],
    ['暂停分享|暫停分享|共有の停止','关闭插件里的分享会停止新上传。退出本页只结束本次网页访问。原电脑能解除其他设备，解除后仍可能有离线副本。|關閉外掛的分享會停止新上傳。登出本頁只結束本次網頁存取。原電腦能解除其他裝置，解除後仍可能有離線副本。|共有をオフにすると新規送信を停止します。ログアウトはこのセッションだけを終了します。元の端末で他の端末を解除できますが、オフラインのコピーは残る場合があります。'],
    ['公开统计|公開統計|公開集計','日报按服区和日期汇总。结算并结束修订后，匿名明细会被去重回执替代。汇总和回执长期保留，不能从历史汇总恢复个人成绩。|日報分伺服器和日期彙整。結算並結束修訂後，匿名明細會由去重回執取代。彙整和回執長期保留，無法從歷史彙整恢復個人成績。|日報はサーバー・日付ごとに集計します。集計と修正期間の終了後、匿名明細は重複防止用の受領記録に置き換わります。集計と受領記録を長期保存します。集計から個人成績は復元できません。'],
    ['个人成绩|個人成績|個人記録','参榜用的单体、批次和面板数据随个人排名档案保存，按实际提交的日期比较。缺少的日期不计为零。查榜码 10 分钟内限用一次，登录后网页授权 30 分钟。|參榜的個體、批次及面板資料隨個人排名檔案保存，按實際提交日期比較。缺少的日期不計為零。查榜碼 10 分鐘內限用一次，登入後網頁授權 30 分鐘。|個体・バッチ・ステータスの情報は個人ランキングの記録と一緒に保存し、提出された日だけを比較します。欠測日はゼロ扱いしません。照会コードは 10 分間に 1 回限り、閲覧は認証後 30 分間です。'],
    ['刷新与缓存|重新整理與快取|更新とキャッシュ','个人查榜回复禁止缓存。公开列表在服务器缓存 15 秒，浏览器可复用 20 秒。已打开的页面需刷新才能看到变化。|個人查榜回覆不允許快取。公開清單在伺服器快取 15 秒，瀏覽器可重用 20 秒。已開啟的頁面請重新整理。|個人成績の応答はキャッシュ禁止です。公開一覧はサーバーで 15 秒、ブラウザーで 20 秒再利用します。開いているページは更新してご確認ください。'],
    ['删除成绩|刪除成績|記録の削除','个人参榜资料保留至主动删除。在原电脑删除后，查榜授权失效，公榜随后更新。本地日报、已保存的图片和已汇总的匿名统计不变。服务仅保留阻止旧凭据重传所需的摘要。|個人參榜資料保留至主動刪除。在原電腦刪除後，查榜授權失效，公榜隨後更新。本機日報、已儲存圖片和已彙總的匿名統計不變。服務僅保留阻止舊憑證重傳所需的摘要。|個人の参加記録は元の端末で削除するまで保持します。削除すると照会権限が失効し、公開順位は順次更新されます。ローカル日報・保存済み画像・匿名集計は残ります。古い認証情報の再利用防止には要約値のみを保持します。']
  ]){
    const line=$('<p></p>');
    line.append($('<strong class="block"></strong>').text(tr(heading)),$('<span></span>').text(tr(detail)));
    content.append(line);
  }
  policy.append(content);
  section.append(hint,form,enabled,notice,waiting,policy,work);
  node.append(section);
}

export async function rankPage(template,scope,pool,calendar,labels={},recipes={},encounters={},hidden=[],rotations) {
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
  for(const r of ['cn','jp','global']) controls.append(page(regionText(lang,r),route({region:r,group,code,lang}),region===r)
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
  body.attr({lang,'data-rank':JSON.stringify({region,lang,pools,recipes,group,code,
    ...(group==='E'&&/^[1]\d{5}$/.test(scope.hero)?{hero:Number(scope.hero),actor:labels[scope.hero]}:{})}), 'data-pagefind-ignore':''});
  body.append($('<div class="flex flex-wrap items-center justify-between gap-2"></div>').append(controls,choose));
  body.append($('<p></p>').append(tr('同服、同条件比较。每人每组保留一项成绩，分数相同并列。|同服、同條件比較。每人每組保留一項成績，分數相同並列。|同じサーバー・条件で比較します。各グループで1人1記録、同点は同順位です。'),
    ' ',page(tr('玩家作品|玩家作品|公開作品'),'#showcase'),' ',page(tr('查我的名次|查我的名次|自分の順位を見る'),'#mine')));
  body.append(menu);
  const head=code?label(lang,code):group?tr(groups[group]):tr('可比较的项目|可比較的項目|比較できる項目');
  const h=$('<h2 id="boards" class="scroll-mt-44"></h2>').text(head);
  body.append(h);
  if(group==='E'){
    const actor=Number(cohort.split('/')[0]||scope.hero);
    const hero=actor>0&&labels[actor]?actor:0;
    body.append($('<div id="try-build" class="scroll-mt-28"></div>').attr('data-try-build',JSON.stringify({lang,region,hero})));
  }
  const info=pool?await standings(pool,scope,hidden):null;
  if(info?.batchRef)body.append($('<p class="text-sm break-words"></p>').attr('data-edition',info.batchRef)
    .text(editionText(lang,info)));
  if(pool&&group&&!cohort){
    const form=filters($,scope,context,await optionsFor(pool,scope),route);
    if(form)body.append(form);
  }
  const selected=(id,part='')=>route({region,lang,code:id,cohort:part,...carry(scope,id[0],id)},{},'boards');
  if(!code)body.append(directory($,scope,route,info?.items,revision,selected));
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
    const day=/^\d{4}-\d\d-\d\d(\/|$)/.test(cohort)?cohort.slice(0,10):scope.day;
    if(['B','C','D'].includes(group)&&day){
      path.searchParams.set('day',day);path.searchParams.set('period','1');
    }
    const egg=group==='C'&&code!=='C11'&&code!=='C12'&&(cohort.split('/')[1]||scope.egg);
    if(egg&&/^[1-9]\d{4,8}$/.test(egg))path.searchParams.set('egg',egg);
    links.append(page(tr(groups[group])+' · '+tr('查看明细|查看明細|詳細を見る'),path.pathname+path.search+'#view').addClass('du-btn du-btn-soft du-btn-sm'));
    if(cohort)links.append(page(tr('返回全部分组|返回全部分組|条件の一覧へ'),selected(code)));
    if(code)links.append(page(tr('同类排行|同類排行|同じカテゴリ'),route({region,lang,group,...carry(scope,group)},{},'boards')));
    if(egg&&labels[egg])links.append(page(labels[egg]+' · '+tr('原蛋图鉴|原蛋圖鑑|卵図鑑'),'/atlas?book=egg&entry='+egg+'&region='+region+'&lang='+lang+'#view'));
    const pet=group==='B'||group==='C'?cohort.split('/').find(u=>/^5\d{5}$/.test(u))||scope.species:null;
    if(pet&&labels[pet])links.append(page(labels[pet]+' · '+tr('图鉴|圖鑑|図鑑'),'/atlas?book=kibo&entry='+pet+'&region='+region+'&lang='+lang+'#view'));
    if(['E06','E07','E08','E10'].includes(code)&&cohort){
      const dungeon=cohort.split('/')[code==='E10'?6:7],href=encounterLink(context,dungeon);
      if(href)links.append(page(encounterName(context,'stage',dungeon)+' · '+tr('关卡攻略|關卡攻略|ステージ攻略'),href).addClass('du-btn du-btn-soft du-btn-sm'));
    }
    if(group==='D'&&Object.keys(recipes).length){
      const pool=cohort.split('/')[1]||scope.box;
      if(Object.hasOwn(recipes,pool)){
        path.searchParams.set('type','32765');path.searchParams.set('source','13');path.searchParams.set('pool',pool);
        links.find('a').first().attr('href',path.pathname+path.search+'#draws');
      }
      links.append(page(tr('试算制作材料|試算製作材料|必要素材を計算'),path.pathname+path.search+'#materials').addClass('du-btn du-btn-soft du-btn-sm'));
    }
    body.append(links);
  }
  if(cohort)body.append($('<h3></h3>').text(scopeText(context,code,cohort)));
  if(code)body.append(directory($,scope,route,info?.items,revision));
  if(code&&kindOf(code)==='rule'){
    const approved=(calendar?.events||[]).filter(e=>e.guaranteed&&e.targets&&e.market===region&&(!scope.pool||e.occurrence===scope.pool));
    if(approved.length){
      const list=$('<ul class="not-prose du-list" data-guaranteed></ul>');
      for(const e of approved.sort((a,b)=>b.start.localeCompare(a.start))){
        const id=e.targets.high;
        const row=$('<li class="du-list-row items-center"></li>');
        const group=$('<div class="min-w-0 col-span-full space-y-1"></div>');
        const href='/draws?'+new URLSearchParams({region,lang,type:e.kind,pool:e.id,source:12})+'#view';
        group.append(page(e.name+' · '+e.start.slice(0,10),href).addClass('du-link du-link-hover'));
        group.append($('<p class="text-sm"></p>').text('5★ '+(labels[id]||e.target||'#'+id)+' · '+
          tr('出金必得目标，随机判定 0 次|出金必得目標，隨機判定 0 次|★5は対象確定、すり抜け判定なし')));
        list.append(row.append(group));
      }
      body.append(list);
    }else body.append($('<p role="status"></p>').text(tr(
      '所选范围暂无已核对的限定池，其他服区的规则不会代入。|所選範圍暫無已核對的限定池，其他服區的規則不會代入。|この範囲の期間限定ガチャは確認中です。他のサーバーのルールは使用しません。')));
    const comparable=newBar('可比较的抽卡记录|可比較的抽卡紀錄|比較できるガチャ記録');
    for(const id of ['A01','A03','A05','A10'])comparable.append(page(label(lang,id),selected(id)).addClass('du-btn du-btn-soft du-btn-sm'));
    comparable.append(page(tr('查看我的目标命中|查看我的目標命中|自分の獲得内訳を見る'),'#mine').addClass('du-link'));
    body.append(comparable);
  }
  if(['E06','E08'].includes(code)&&!info?.paused){
    const hero=cohort.split('/')[0]||scope.hero;
    const list=Object.entries(rotations?.templates||{}).filter(([id])=>!hero||id===String(hero));
    if(list.length){
      const item=$('<details class="du-collapse du-collapse-arrow bg-brand-soft my-3" data-rotation></details>');
      const title=tr('可用角色与循环|可用角色與循環|対応キャラとローテーション')+' · '+list.length+' · v'+rotations.version;
      item.append($('<summary class="du-collapse-title font-semibold"></summary>').text(title));
      const content=$('<div class="du-collapse-content space-y-2 min-w-0"></div>');
      const stage=encounterLink(context,rotations.stage);
      const description=[tr('统一试算 · 角色|統一試算 · 角色|共通試算 · キャラ')+' Lv.'+rotations.actorLevel,tr('技能 |技能 |スキル ')+rotations.skill,
        (encounterName(context,'enemy',rotations.enemy)||'#'+rotations.enemy)+' Lv.'+rotations.level].join(' · ');
      content.append(stage?page(description,stage).addClass('du-link du-link-hover'):$('<p></p>').text(description));
      for(const [actor,sets] of list){
        const lines=[];
        for(const [key,caption] of [['steady','持续|持續|継続'],['burst','爆发|爆發|瞬間']]){
          const part=sets[key];if(!part)continue;
          lines.push(tr(caption)+' '+part.seconds.toFixed(2)+' s · '+tr('能量缺口 |能量缺口 |不足エネルギー ')+(100-part.end).toFixed(1));
        }
        const link=page(labels[actor]||'#'+actor,'/atlas?'+new URLSearchParams({region,lang,edition:lang,book:'hero',entry:actor})+'#entries');
        content.append($('<div class="text-sm"></div>').append(link.addClass('du-link du-link-hover'),' · '+lines.join(' / ')));
      }
      body.append(item.append(content));
    }else body.append($('<p role="status"></p>').text(tr(
      '暂缺能核对的完整技能时序，可先查常驻面板。|暫缺能核對的完整技能時序，可先查常駐面板。|スキル時間の照合待ちです。常時ステータスを確認できます。'))
      .append(' ',page(label(lang,'E01'),selected('E01'))));
  }
  if(['D08','D09'].includes(code)){
    body.append(recipeReference($,{lang,region,recipes,labels,pool:scope.box}));
    const related=newBar('拆封实绩|拆封實績|開封実績');
    for(const id of ['D01','D02','D07'])related.append(page(label(lang,id),selected(id)).addClass('du-btn du-btn-soft du-btn-sm'));
    body.append(related);
  }
  if(group==='E'&&(!code||code==='E02'))body.append($('<p class="text-sm"></p>').text(tr(code==='E02'?
    '进度按图鉴已收录的技能等级计算，实际可升等级受版本与突破限制。|進度按圖鑑已收錄的技能等級計算，實際可升等級受版本與突破限制。|図鑑に収録されたレベルが基準です。育成上限はバージョン・突破で変わります。':
    '只比同角色、同版本和相同养成阶段。单项高低不代表整套配装强弱。|只比同角色、同版本和相同養成階段。單項高低不代表整套配裝強弱。|同一キャラ・同一バージョン・同じ育成段階での比較です。個別の数値だけで強さは決まりません。')));
  if(code&&kindOf(code)==='board'&&!(info?.items.length&&info.items.every(row=>row.limited)))body.append($('<p></p>').text(adjusted.has(code)?
    tr('先看实际命中数与尝试数。排名取 95% 威尔逊区间下限，样本少时更保守。并列者合计展示。|先看實際命中數與嘗試數。排名取 95% 威爾遜區間下限，樣本少時更保守。並列者合計展示。|実測の割合を表示し、95% Wilson 区間の下限で順位を決めます。同順位の実績は合計して表示します。'):
    low.has(code)?tr('数值越小越靠前。|數值越小越靠前。|小さい順です。'):tr('数值越大越靠前。|數值越大越靠前。|大きい順です。')));
  if(cohort&&info?.items[0]?.n===1)body.append($('<p role="status"></p>').text(
    tr('本组只有 1 份可比记录，暂不判断名次。|本組只有 1 份可比紀錄，暫不判斷名次。|条件が一致する記録は1件のみのため、順位を表示しません。')));
  if(group==='B'&&scope.world&&scope.species&&!code){
    const other=newBar('分别查看|分別查看|条件別に表示');
    other.append($('<span class="text-sm"></span>').text(tr('地图统计只记录首轮和再刷，捕捉按物种统计。|地圖統計只記錄首輪和再刷，捕捉按物種統計。|マップ別は初回と再出現、捕獲は種類別に集計します。')),
      page(tr('只看地图|只看地圖|マップのみ'),route(scope,{species:'',offset:0},'boards')),
      page(tr('只看物种|只看物種|種類のみ'),route(scope,{world:'',offset:0},'boards')));
    body.append(other);
  }else if(info?.paused){
    body.append($('<p role="status"></p>').text(tr('本榜正在核对数据，其他榜单仍可查看。|本榜正在核對資料，其他榜單仍可查看。|この順位はデータを確認中です。ほかの順位を表示できます。')));
  }else if(!info?.items.length) {
    if(!code||kindOf(code)==='board'||!info)body.append($('<p role="status"></p>').text(!info?tr('服务暂不可用，稍后再试。|服務暫不可用，稍後再試。|時間をおいて再度お試しください。'):
      tr('这组还没有满足比较条件的记录。个人成绩需先在插件中单独开启同步。|這組還沒有滿足比較條件的記錄。個人成績需先在外掛中單獨開啟同步。|この条件に合う記録はまだありません。プラグインで個人記録の同期を有効にしてください。')));
  }else if(cohort&&info.items[0].limited){
    body.append($('<p></p>').append($('<strong class="tabular-nums"></strong>').text(info.items[0].n+tr(' 人参与| 人參與| 人が参加')),
      ' · ',tr('仅计人数|僅計人數|人数のみ')));
    body.append($('<p></p>').text(tr('用插件查榜码查看自己的成绩和比较条件。|用外掛查榜碼查看自己的成績和比較條件。|プラグインの照会コードで自分の記録と条件を確認できます。')));
  }else{
    if(info.items.some(row=>row.limited))body.append($('<p></p>').text(tr(
      '配装、整组孵化和实战只公开大类人数。角色、奇波细分组不足三人时也只显示人数。|配裝、整組孵化和實戰只公開大類人數。角色、奇波細分組不足三人時也只顯示人數。|装備・卵の組み合わせ・実戦は大分類の人数のみ公開します。キャラ・キボの詳細区分も3人未満なら人数だけの表示です。')));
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
      [page(label(lang,row.code),selected(row.code)),
       page(scopeText(context,row.code,row.cohort),selected(row.code,row.cohort)),
       performance(row),String(row.n)]);
    const mobile=$('<ul class="entries" role="list"></ul>').attr('aria-label',head);
    for(const row of info.items){
      const entry=$('<li></li>').append(eventFace($,(row.code||code)[0]));
      const copy=$('<div class="who break-words"></div>');
      if(cohort){
        copy.append($('<strong></strong>').text(row.n===1?single:same(row)?tr('达成|達成|達成'):tr('第 |第 |第 ')+row.rank+tr(' 名| 名| 位')),
          $('<div class="text-sm"></div>').text((row.tied>1?row.tied+tr(' 人同分，共 | 人同分，共 | 人同点、計 '):tr('共 |共 |計 '))+row.n+tr(' 人')));
        entry.append(copy,performance(row).addClass('text-end'));
      }else{
        copy.append(page(label(lang,row.code),selected(row.code)),
          $('<div class="text-sm break-words"></div>').append(page(scopeText(context,row.code,row.cohort),
          selected(row.code,row.cohort))));
        entry.append(copy,$('<div class="text-end"></div>').append(performance(row),
          $('<div class="text-sm"></div>').text(row.n+tr(' 人'))));
      }
      copy.children('strong,a').first().wrap('<b></b>');
      copy.children('div').addClass('text-sm');
      entry.children().last().addClass('time');
      mobile.append(entry);
    }
    const stage=$('<section class="miao-stage not-prose sm:hidden"></section>').attr('data-group',group||'all');
    body.append(stage.append(mobile),$('<div class="hidden sm:block"></div>').append(matrix($,head,cols,values)));
  }
  if(info){
    const pager=newBar('翻页|翻頁|ページ');
    if(offset)pager.append(page(tr('上一页|上一頁|前へ'),route(scope,{offset:offset-40},'boards')).addClass('du-btn du-btn-sm'));
    if(info.more)pager.append(page(tr('下一页|下一頁|次へ'),route(scope,{offset:offset+40},'boards')).addClass('du-btn du-btn-sm'));
    if(pager.children().length)body.append(pager);
    body.append($('<p class="text-sm"></p>').text(tr('仅包含主动参与的账号，工作量与概率分开统计。规则版本 |僅包含主動參與的帳號，工作量與機率分開統計。規則版本 |参加を選んだ記録だけを集計します。件数と確率は別集計です。ルール ')+info.rule));
    body.append($('<section class="not-prose space-y-3 scroll-mt-28" id="showcase" data-showcase data-pagefind-ignore></section>'));
    actions($,body,tr);
  }
  body.find('a[href]:not(.du-btn,.du-tab)').addClass('ux u373-a u373-1 w-fit max-w-full break-words');
  present($,body,'/rank');
  return $.html();
}
