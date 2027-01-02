// Names of the sections configured in theme.py. The report, encyclopedia and
// original editorial headings have independent languages, so walk only the
// Mizuki chrome. The same adapter runs in the server and after Swup swaps.
const entries = `蓝源日报|藍源日報|藍源日報
首页|首頁|ホーム
主页|主頁|ホーム
资讯|資訊|お知らせ
日报|日報|日報
野外奇波|野外奇波|野外キボ
孵化|孵化|孵化
抽卡|抽卡|ガチャ
记忆拆封|記憶拆封|記憶開封
欧非榜|歐非榜|運ランキング
封禁观察|封禁觀察|利用停止の報告
观测日记|觀測日記|観測日記
攻略图鉴|攻略圖鑑|攻略・図鑑
攻略目录|攻略目錄|攻略一覧
奇波图鉴|奇波圖鑑|キボ図鑑
装备图鉴|裝備圖鑑|装備図鑑
角色图鉴|角色圖鑑|キャラ図鑑
配队|配隊|編成
配装|配裝|ビルド
攻略|攻略|攻略
成就|成就|実績
兑换码|兌換碼|交換コード
全部资料|全部資料|すべての資料
工具|工具|ツール
工具目录|工具目錄|ツール一覧
全部工具|全部工具|全ツール
互动地图|互動地圖|マップ
抽卡复盘|抽卡複盤|ガチャ履歴
家园派驻|家園派駐|ホーム配置
交易|交易|取引
全部归档|全部歸檔|全記事
公告时间线|公告時間軸|お知らせ履歴
游戏图集|遊戲圖集|ギャラリー
关于日报|關於日報|日報について
统计加载中...|統計載入中…|集計を読み込み中…
统计说明|統計說明|集計方法
日报按游戏服区分别统计。野外和孵化在本服凌晨四点结算，抽卡和记忆拆封按自然日统计。|日報依伺服器分開統計。野外和孵化在本服凌晨四點結算，抽卡和記憶拆封按日曆日統計。|サーバーごとに集計します。野外と孵化は各サーバーの午前4時、ガチャと記憶開封は午前0時に日付が変わります。
了解数据与隐私|瞭解資料與隱私|データとプライバシー
官方资讯|官方資訊|公式情報
国服|國服|中国
日服|日服|日本
国际服|國際服|グローバル
三服|三服|全サーバー
卡池明细|卡池明細|ガチャの詳細
蓝色星原：旅谣 · 玩家社区|藍色星原：旅謠 · 玩家社群|アズールプロミリア · プレイヤーコミュニティ
蓝源日报. All Rights Reserved. /|藍源日報. All Rights Reserved. /|藍源日報. All Rights Reserved. /
旅行者的奇波观察日记|旅行者的奇波觀察日記|旅人のキボ観察日記
野外发现、孵化与观测记录|野外發現、孵化與觀測記錄|野外・孵化・観測記録`.split('\n').map(v=>v.split('|'));
// Common UI terms from Mizuki's zh_CN, zh_TW and ja dictionaries.
entries.push(...[["归档","歸檔","アーカイブ"],["标签","標籤","タグ"],["分类","分類","カテゴリー"],
  ["搜索","搜尋","検索"],["目录","目錄","目次"],["当前页面没有目录","此頁無目錄","目次はありません"],
  ["公告","公告","お知らせ"],["关闭","關閉","閉じる"],["主题色","主題色","テーマの色"],
  ["亮色","亮色","ライト"],["暗色","暗色","ダーク"],["跟随系统","自動","システム"],
  ["返回首页","返回首頁","ホームに戻る"]]);
const index=new Map();
for(const row of entries)for(const value of row)if(!index.has(value))index.set(value,row);

export function themeTerm(word,lang){
  const row=index.get(word);
  return row?.[lang==='ja-JP'?2:lang==='zh-TW'?1:0]??word;
}

export function localizeShell(html,lang){
  if(!html)return;
  const browser=typeof html.getAttribute==='function';
  const read=(el,k)=>browser?el.getAttribute(k):el.attribs[k];
  const write=(el,k,t)=>{if(browser)el.setAttribute(k,t);else el.attribs[k]=t};
  const col=lang==='ja-JP'?2:lang==='zh-TW'?1:0;
  const apply=value=>{
    const v=value.trim();
    const row=index.get(v);
    if(row)return value.replace(v,row[col]);
    // The theme emits English accessibility text around the tag.
    const tag=v.match(/^(?:View all posts (?:with the (.+) tag|in the (.+) category)|查看[“「](.+)[”」]的全部文章|「(.+)」の記事をすべて見る)$/);
    if(tag){
      const key=tag[1]||tag[2]||tag[3]||tag[4];
      const word=index.get(key)?.[col]||key;
      return ['查看“'+word+'”的全部文章','查看「'+word+'」的全部文章','「'+word+'」の記事をすべて見る'][col];
    }
    return value;
  };
  function walk(el){
    if(el.nodeType===3){
      const s=el.data;
      const next=apply(s);
      if(next!==s)el.data=next;
    }else if(el.nodeType===1){
      const tag=el.tagName.toLowerCase();
      if(['script','style','noscript','template','main','svg','code','textarea','pre','video'].includes(tag))return;
      for(const key of ['aria-label','title','placeholder','alt']){
        const s=read(el,key);
        if(!s)continue;
        const next=apply(s);
        if(s!==next)write(el,key,next);
      }
      for(const child of el.childNodes)walk(child);
    }
  }
  write(html,'lang',['zh-CN','zh-TW','ja-JP'][col]);
  walk(html);
}
