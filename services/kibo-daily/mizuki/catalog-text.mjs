// Translations for the existing Mizuki feature pages. The 44 tool titles
// follow web/atlas_* and page.cpp, the descriptions follow catalog_pages.py.
// Post bodies, official headlines and game names are never machine translated.
import {themeTerm} from './theme-text.mjs';

const terms=new Map(`全部|全部|すべて
装备|裝備|装備
武器|武器|武器
上衣|上衣|上着
下装|下裝|ボトムス
耳饰|耳飾|耳飾り
戒指|戒指|指輪
选择装备，查看属性与资料|選擇裝備，查看屬性與資料|装備を選んで性能と詳細を見る
查看详情|查看詳情|詳細を見る
按玩法筛选，进入对应的试算、地图或清单|依玩法篩選，開啟試算、地圖或清單|遊び方で絞り込み、計算・地図・リストを開く
探索与家园|探索與家園|探索とホーム
战斗与养成|戰鬥與養成|戦闘と育成
观测与资料|觀測與資料|ガチャと資料
可使用|可使用|利用可能
打开工具|開啟工具|ツールを開く
没有符合条件的工具|沒有符合條件的工具|該当するツールはありません
观测|觀測|ガチャ
资料|資料|資料
探索|探索|探索
家园|家園|ホーム
战斗|戰鬥|戦闘
养成|養成|育成
培养|培養|育成
按主题查找资料和工具|依主題查找資料和工具|テーマ別に資料とツールを探す
搜索名称或用途|搜尋名稱或用途|名前や用途で検索
已复制|已複製|コピーしました
复制链接|複製連結|リンクをコピー
图鉴|圖鑑|図鑑
角色|角色|キャラ
属性、技能与突破|屬性、技能與突破|ステータス・スキル・突破
奇波|奇波|キボ
分布、成长与工种|分布、成長與工種|分布・成長・作業の種類
灵子|靈子|アニマ
效果与养成素材|效果與養成素材|効果と育成素材
属性与配装|屬性與配裝|ステータスと装備構成
队伍|隊伍|チーム
队员与奇波搭配|隊員與奇波搭配|メンバーとキボの組み合わせ
装备选择与培养|裝備選擇與培養|装備の選択と強化
各阶段玩法与机制|各階段玩法與機制|進行度別の遊び方と仕組み
分组查找与完成标记|分組查找與完成標記|分類別の検索と達成チェック
分服核对与复制|分服核對與複製|サーバー別の確認とコピー
区域筛选与点位标记|區域篩選與點位標記|地域での絞り込みとピン留め
按工种选择伙伴|依工種選擇夥伴|作業に合う仲間を選択
分服行情与买卖|分服行情與買賣|サーバー別の相場と売買
没有找到对应的资料|沒有找到對應的資料|該当する資料はありません
查阅|查閱|詳しく見る
浏览全部资料|瀏覽全部資料|資料をすべて見る
角色、奇波、灵子与装备|角色、奇波、靈子與裝備|キャラ・キボ・アニマ・装備
返回相册|返回相簿|アルバムに戻る
没有匹配的相册|沒有符合條件的相簿|該当するアルバムはありません
角色图集|角色圖集|キャラギャラリー
奇波图集|奇波圖集|キボギャラリー
灵子图集|靈子圖集|アニマギャラリー
装备图集|裝備圖集|装備ギャラリー
公告|公告|お知らせ
影像|影片|動画
查看影像|觀看影片|動画を見る
当期归档|當期歸檔|同じ時期の記事
阅读当期资讯|閱讀當期資訊|関連情報を読む
按发布日和服区查看归档，活动时间请看各服公告|依發布日與伺服器查看歸檔，活動時間請看各服公告|公開日・サーバー別の履歴です。開催期間は各公式告知をご確認ください
各服一周内的公开观测记录，按最后记录日期排列|各服一週內的公開觀測記錄，依最後記錄日期排列|各サーバーで公開された1週間のガチャ記録を最終記録日順に表示
条日记|則日記|件の記録
台服|台服|台湾
韩服|韓服|韓国
新闻|新聞|ニュース
活动|活動|イベント
版本维护|版本維護|メンテナンス
专题与报告|專題與報告|特集とレポート
抽卡周报|抽卡週報|ガチャ週報
没有匹配的日记|沒有符合條件的日記|該当する記録はありません
官方资讯与影像|官方資訊與影片|公式情報と動画
三服抽卡周报|三服抽卡週報|全サーバーのガチャ週報
日课与体力|日課與體力|日課と原初の潮
计算恢复时间，安排今天的体力消耗。|計算恢復時間，安排今天的體力消耗。|回復する時刻を確認して、今日の消費量を決めます。
探索手册|探索手冊|探索手帳
按地区查找探索目标与相关资料。|按地區查找探索目標與相關資料。|地域ごとに探索目標と関連資料を探します。
互动地图|互動地圖|マップ
筛选地图点位，保留已经完成的标记。|篩選地圖點位，保留已經完成的標記。|地図上の場所を絞り込み、訪問済みの印を残せます。
捡蛋路线|撿蛋路線|タマゴ回収
挑选蛋与区域，安排一趟收集路线。|挑選蛋與區域，安排一趟收集路線。|タマゴと地域を選んで回収ルートを決めます。
灵粹与体力|靈粹與體力|霊精と周回数
从目标掉落量反算周回次数和体力。|從目標掉落量反算周回次數和體力。|欲しい数から周回数と必要なスタミナを逆算します。
骑乘比较|騎乘比較|騎乗比較
比较不同坐骑的移动能力。|比較不同坐騎的移動能力。|乗り物ごとに移動性能を比べます。
六维试算与反查|六維試算與反查|ステータス試算・逆算
用已知的属性或资质推算另一项。|用已知的屬性或資質推算另一項。|ステータスから資質を、資質からステータスを逆算します。
孵化试算|孵化試算|孵化の試算
选蛋，查看孵出目标奇波的机会。|選蛋，查看孵出目標奇波的機會。|タマゴを選ぶと、目当てのキボが生まれる確率を確認できます。
捕获试算|捕獲試算|捕獲の試算
改变捕获条件，比较成功的机会。|改變捕獲條件，比較成功的機會。|捕獲条件を変えて成功率を比べます。
概率手册|機率手冊|確率早見表
查阅概率条件与计算依据。|查閱機率條件與計算依據。|確率の条件と計算方法を確認できます。
奇波养成|奇波養成|キボ育成
整理奇波成长所需的资源。|整理奇波成長所需的資源。|キボの育成に必要な素材をまとめます。
繁育与因子|繁育與因子|孵化と因子
比较双亲与因子，规划繁育目标。|比較雙親與因子，規劃繁育目標。|親と因子を比べ、育てたいキボの組み合わせを考えます。
奇波对决|奇波對決|キボファイト
选择出战奇波，比较对手与克制关系。|選擇出戰奇波，比較對手與剋制關係。|出場させるキボを選び、相手との相性を比べます。
对决手册|對決手冊|対戦ガイド
查看对决中的能力与搭配。|查看對決中的能力與搭配。|対戦での能力と組み合わせを確認できます。
自由配队|自由組隊|編成シミュレーター
搭配三名角色和各自携带的奇波。|搭配三名角色和各自攜帶的奇波。|キャラ3人と、それぞれが連れていくキボを選びます。
印记与克制|印記與克制|刻印と相性
查找属性相克与印记组合。|查找屬性相剋與印記組合。|属性の相性と刻印の組み合わせを調べます。
治疗量对比|治療量比較|回復量の比較
比较不同属性和技能下的治疗效果。|比較不同屬性和技能下的治療效果。|ステータスやスキルを変えて回復量を比べます。
伤害试算|傷害試算|ダメージ試算
调整攻击、暴击与敌方条件，计算伤害。|調整攻擊、暴擊與敵方條件，計算傷害。|攻撃力、会心、敵の条件を設定してダメージを計算します。
连招模拟|連招模擬|コンボ試算
按先后顺序放入动作，核对命中和总伤害。|按先後順序放入動作，核對命中和總傷害。|行動を順に並べてヒット数と総ダメージを確認します。
实测对照|實測對照|実測値の検算
对照实测值，查找试算偏差。|對照實測值，查找試算偏差。|実測値と比べて計算のずれを調べます。
养成清单|養成清單|育成リスト
选择养成目标，核对材料还差多少。|選擇養成目標，核對材料還差多少。|育成目標を選ぶと、不足している素材の数が分かります。
经验结晶|經驗結晶|経験値結晶
估算升到目标等级要用的结晶。|估算升到目標等級要用的結晶。|目標レベルに必要な結晶の数を見積もります。
灵子对比|靈子比較|アニマ比較
比较灵子属性和突破效果。|比較靈子屬性和突破效果。|アニマのステータスと突破効果を比べます。
自动配装|自動配裝|装備の組み合わせ
按目标属性挑选可用的装备组合。|按目標屬性挑選可用的裝備組合。|目標のステータスに合う装備を組み合わせます。
锻造品级|鍛造品級|鍛造の品質
按锻造次数查看目标品级的获取机会。|按鍛造次數查看目標品級的取得機會。|鍛造回数から、目当ての品質になる確率を調べます。
微粒换算|微粒換算|微粒子の変換
扣除预留量后，换算可用的微粒。|扣除預留量後，換算可用的微粒。|残しておく分を差し引いて、使える微粒子の量を計算します。
升级|升級|経験値
查找各阶段升级的条件和消耗。|查找各階段升級的條件和消耗。|段階ごとのレベルアップ条件と消費量を調べます。
农园名册|農園名冊|農園キボ一覧
按工种和家园资质筛选适合的奇波。|按工種和家園資質篩選適合的奇波。|作業の種類と適性から農園に合うキボを選びます。
家园排班|家園排班|農園の配置
把奇波分到工位，检查空缺和重复。|將奇波分到工位，檢查空缺和重複。|担当を決め、空きと重複がないか確認します。
派驻|派駐|配置
按工种查找适合当前岗位的伙伴。|按工種查找適合目前崗位的夥伴。|作業に向いている仲間を探します。
家园交易|家園交易|ホームの売却
核对本服行情，比较出售收益。|核對本服行情，比較出售收益。|このサーバーの相場を確認し、売却益を比べます。
商店限购|商店限購|購入制限
查看限购数量，规划购买顺序。|查看限購數量，規劃購買順序。|購入上限を確認して買う順番を決めます。
制作备料|製作備料|製作材料
从成品反查每种原料要准备多少。|從成品反查每種原料要準備多少。|完成品から必要な原料の数を逆算します。
多单备料|多單備料|まとめて納品
合并多份订单，列出共用材料。|合併多份訂單，列出共用材料。|複数の注文をまとめて共通の材料を確認します。
科技路线|科技路線|技術ルート
从目标科技查看前置条件。|從目標科技查看前置條件。|目当ての技術に必要な前提条件を確認します。
观测预算|觀測預算|観測の計画
从已有资源估算还能观测多少次。|從已有資源估算還能觀測多少次。|手持ちの資源から、あと何回引けるか計算します。
观测模拟|觀測模擬|ガチャシミュレーター
调整起始抽数和预算，比较不同目标。|調整起始抽數和預算，比較不同目標。|開始時の回数と予算を調整し、目標ごとに比較します。
抽卡复盘|抽卡回顧|ガチャ履歴の集計
查看个人观测记录和五星间隔。|查看個人觀測記錄和五星間隔。|自分のガチャ履歴と星5の獲得間隔を確認できます。
开局取舍|開局取捨|序盤の進め方
按已有角色和目标比较开局选择。|按已有角色和目標比較開局選擇。|手持ちのキャラと目標に合わせて序盤の選択肢を比べます。
多语名称|多語名稱|多言語名検索
查找角色、奇波等条目的多语名称。|查找角色、奇波等條目的多語名稱。|キャラやキボの名前を言語別に調べます。
角色分榜|角色分榜|評価の比較
按场景比较不同资料中的角色评价。|按場景比較不同資料中的角色評價。|場面ごとに各攻略のキャラ評価を見比べます。
自定义排行|自訂排行|ティア表作成
按自己的偏好排列角色。|按自己的偏好排列角色。|好きな順にキャラを並べます。
港澳台手册|港澳台手冊|台湾・香港・マカオ版
核对该地区版本的名称和活动资料。|核對該地區版本的名稱和活動資料。|現地版の名称やイベント情報を確認できます。
开服与设备|開服與裝置|配信地域と動作環境
查看开服信息和运行设备要求。|查看開服資訊和執行遊戲的裝置需求。|配信情報とプレイに必要な動作環境を確認できます。`.split('\n').map(line=>line.split('|')).map(
  ([original,tw,ja])=>[original,{'zh-TW':tw,'ja-JP':ja}]
));

function translator(lang){
  const ja=lang==='ja-JP';
  const word=k=>terms.get(k)?.[lang]??themeTerm(k,lang);
  return raw=>{
    const v=raw.trim();
    if(!v||lang==='zh-CN')return raw;
    let next=word(v);
    // Only the counters and report phrasing emitted by our projection.
    // Keep the observed numbers, units, dates and banner name intact.
    if(next===v){
      next=v.replace(/^(\d+)\s*张照片$/,ja?'$1 枚':'$1 張相片')
        .replace(/^(\d+)\s*张游戏图像$/,ja?'ゲーム画像 $1 枚':'$1 張遊戲圖片')
        .replace(/^(\d+)\s*篇文章$/,ja?'$1 件の記事':'$1 篇文章')
        .replace(/^(\d+)天前$/,ja?'$1 日前':'$1 天前')
        .replace(/^只展示最近(\d+)条日记$/,ja?'最新の $1 件のみ表示':'只顯示最近 $1 則日記')
        .replace(/^(活动|日服|新闻|版本维护|台服|韩服|专题与报告|公告) · (TapTap|Yostar|YouTube)$/,(_,category,source)=>word(category)+' · '+source)
        .replace(/^(国服|日服|国际服) · (\d{4}-\d\d-\d\d )?(抽卡周报|官方资讯)$/,(_,server,date,label)=>word(server)+' · '+(date||'')+word(label))
        .replace(/^(.+) · (国服|日服|国际服)$/,(_,pool,server)=>pool+' · '+word(server))
        .replace(/#(国服|日服|国际服|三服|官方资讯|抽卡|卡池明细)(?=\s|$)/g,(_,tag)=>'#'+word(tag))
        .replace(/^(国服|日服|国际服) · (\d{4}-\d\d-\d\d) 至 (\d{4}-\d\d-\d\d)，(\d+) 份日报记录了 (\d+) 抽，其中五星 (\d+) 次。$/,
          (_,region,a,b,n,t,r)=>word(region)+' · '+a+(ja?' ～ ':' 至 ')+b+
            (ja?'、日報 '+n+' 件で '+t+' 回、うち星5は '+r+' 回。':'，'+n+' 份日報記錄了 '+t+' 抽，其中五星 '+r+' 次。'))
        .replace(/^(.+) · (\d+) 份日报，(\d+) 抽中四星 (\d+) 次、五星 (\d+) 次。$/,
          ja?'$1 · 日報 $2 件、計 $3 回のうち星4は $4 回、星5は $5 回。':'$1 · $2 份日報，$3 抽中四星 $4 次、五星 $5 次。');
    }
    return v===next?raw:raw.replace(v,()=>next);
  };
}

function labels(root,lang){
  const local=translator(lang);
  // Change only text nodes, never replace the cards or their animations.
  // Filter IDs remain the keys that Mizuki's filter scripts expect.
  const walk=document.createTreeWalker(root,NodeFilter.SHOW_TEXT);
  for(let node=walk.nextNode();node;node=walk.nextNode()){
    if(!node.data.trim()||node.parentElement.closest(
      'script,style,template,noscript,code,pre,svg,.gallery-photo-card,.device-card h3,.timeline-card h3'
    ))continue;
    const next=local(node.data);
    if(node.data!==next)node.data=next;
  }
  for(const el of root.querySelectorAll('[title],[aria-label],[alt],[placeholder],#page-overlay-data')){
    if(el.closest('.gallery-photo-card,.device-card img'))continue;
    for(const key of ['title','aria-label','alt','placeholder','data-title']){
      const from=el.getAttribute(key);
      if(!from)continue;
      const next=local(from);
      if(next!==from)el.setAttribute(key,next);
    }
  }
  for(const el of root.querySelectorAll('.device-card [data-ja],.device-card [data-tw]')){
    const family=lang==='ja-JP'?el.dataset.ja:el.dataset.tw;
    if(family)el.textContent=family;
  }
  // The theme matches data-title and data-desc, so keep both spellings searchable.
  for(const el of root.querySelectorAll('#friends-grid [data-title][data-desc]')){
    for(const key of ['title','desc']){
      const value=el.dataset[key],translated=local(value);
      if(value!==translated)el.dataset[key]=value+' '+translated;
    }
  }
  const title=root.querySelector('#page-overlay-data')?.dataset.title;
  if(title)document.title=title+' - '+local('蓝源日报');
}

async function portraits(root,lang,edition,signal){
  const cards=root.querySelectorAll('a.device-card,.gallery-photo-card');
  if(!cards.length)return;
  let names;
  if(edition!=='zh-CN'){
    // Same cache and ID dictionary as the atlas and loadout exporter.
    const result=await fetch('/game/names-'+edition+'.json',{signal,credentials:'omit'});
    if(result.ok)names=await result.json();
  }
  if(signal.aborted||!root.isConnected)return;
  for(const card of cards){
    const image=card.querySelector('img');
    const id=image?.getAttribute('src')?.match(/^\/game\/portraits\/(\d+)\.webp$/)?.[1];
    if(!id)continue;
    const link=card.matches('a')?card:card.querySelector('a[href^="/atlas?"]');
    if(!link||new URL(link.href).searchParams.get('entry')!==id)continue;
    const title=link===card?card.querySelector('h3'):link;
    const name=names?.[id];
    // Text and alt are plain strings. Only Fancybox consumes HTML.
    if(title&&typeof name==='string'&&name.trim()&&name.length<=100&&!/[\u0000-\u001f]/.test(name)){
      image.alt=name;
      title.lang=edition;
      title.textContent=name+(link===card?'':' ›');
    }
    const zoom=card.querySelector('button[data-fancybox]');
    if(zoom){
      zoom.setAttribute('aria-label',({'zh-CN':'放大','zh-TW':'放大','ja-JP':'拡大'})[lang]+' · '+image.alt);
      zoom.dataset.caption=image.alt.replaceAll('&','&amp;').replaceAll('<','&lt;').replaceAll('>','&gt;');
    }
  }
}

export async function localizeCatalog(root,preferences,signal){
  if(signal.aborted||!root?.isConnected)return;
  const lang=preferences.lang||'zh-CN';
  if(lang!=='zh-CN'){
    labels(root,lang);
    // The theme's Svelte archive populates after hydration, or after a
    // tag change. Match only that island, leaving the original links intact.
    const archive=root.querySelector('astro-island[component-url*="/ArchivePanel."]');
    if(archive){
      const observer=new MutationObserver(()=>labels(archive,lang));
      observer.observe(archive,{childList:true,subtree:true});
      signal.addEventListener('abort',()=>observer.disconnect(),{once:true});
    }
  }
  await portraits(root,lang,preferences.edition||lang,signal);
}
