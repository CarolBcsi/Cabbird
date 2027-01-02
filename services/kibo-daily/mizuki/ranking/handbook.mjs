// A comparison is only listed as a leaderboard when it has a score path.
// Tools and rule gaps remain discoverable without inventing a placing.
import {reasoning,state,unit} from './criteria.mjs';
import {artwork,codes,groups,label,t,regionText} from './catalog.mjs';

const conditions=[
  ['A01','同池期、同继承抽数。只比首次五星前实际花的抽数，记录中断时不推算。|同池期、同繼承抽數。只比首次五星前實際花的抽數，紀錄中斷時不推算。|同じ開催期間と引継ぎ回数で初めて★5が出るまでの回数を比較。欠けた履歴は除外します。'],
  ['A02','首次五星须是同一个目标 UP，并能核实保底起点。|首次五星須是同一個目標 UP，並能核實保底起點。|最初の★5が同じピックアップ対象で、天井の起点が確認できる場合です。'],
  ['A03 A04','完整间隔的抽数合计除以次数。UP 成本只取已核实的必得目标。|完整間隔的抽數合計除以次數。UP 成本只取已核實的必得目標。|完了した区間の合計回数を区間数で割ります。ピックアップは確定対象のみです。'],
  ['A05','五星次数除以有效抽数。赠品和兑换不计入抽数。|五星次數除以有效抽數。贈品和兌換不計入抽數。|★5の回数を有効なガチャ回数で割ります。特典と交換分は含みません。'],
  ['A06 A07 A08 A12','仅适用于可能抽到非目标五星的卡池。必得池不统计小保底、连中和歪池。|僅適用於可能抽到非目標五星的卡池。必得池不統計小保底、連中和歪池。|ピックアップ以外の★5も出る場合のみ。確定ガチャでは連続当選やすり抜けを集計しません。'],
  ['A09','比较相同十连批次数内的单批最高五星数。零散单抽不会拼成十连。|比較相同十連批次數內的單批最高五星數。零散單抽不會拼成十連。|10連の実行数が同じ場合に、1回の10連で出た★5の最多数を比較。単発は含みません。'],
  ['A10','按已核实的保底曲线和继承抽数，计算在这个位置或更早出金的概率。|按已核實的保底曲線和繼承抽數，計算在這個位置或更早出金的機率。|確認済みの提供割合と引継ぎ回数から、その回までに★5が出る確率を計算します。'],
  ['A11','最长完整出金间隔减去最后命中的一抽，正在等待的区间另计。|最長完整出金間隔減去最後命中的一抽，正在等待的區間另計。|完了した最長区間から★5が出た最後の1回を引きます。進行中の区間は除きます。'],
  ['A13 A14','用实际抽数和保底规则换算出金表现。跨池按 90 天分期，至少两个规则完整的池，短记录权重较低。|用實際抽數和保底規則換算出金表現。跨池按 90 天分期，至少兩個規則完整的池，短紀錄權重較低。|回数と天井から★5の出やすさを評価。複数ガチャは90日ごとに2種類以上で比較し、短い記録の重みを下げます。'],
  ['B01 B03 B04 B05 B06 B07','同服同日按捕捉结果计数。异色闪光、星彩闪光各自独立，不重复计入单一类型。|同服同日按捕捉結果計數。異色閃光、星彩閃光各自獨立，不重複計入單一類型。|同日・同一サーバーの捕獲数。複合形態は単一形態に重複計上しません。'],
  ['B02','同日同地图，比较首次扫描记录到的特殊数量，击败后再刷另算。|同日同地圖，比較首次掃描記錄到的特殊數量，擊敗後再刷另算。|同日・同マップの初回探索で見つかった特殊個体の数。再出現は別集計です。'],
  ['B08','当天捕捉总量相同，比较特殊奇波的不同物种数。|當天捕捉總量相同，比較特殊奇波的不同物種數。|同日の捕獲数が同じ場合に、特殊個体の種類数を比較します。'],
  ['B09','比较同日同种奇波中该形态有多少见。样本只有一种形态时不排。|比較同日同種奇波中該形態有多少見。樣本只有一種形態時不排。|同日に同種の中でどれほど珍しい形態かを比較。1形態だけなら対象外です。'],
  ['B10 C05','同种、同获取方式，孵化还须同蛋同词缀。逐维比较档位，低于该档的只数加一半同档数，再除以完整样本数。六项分位取平均，每人只取最佳一只。|同種、同取得方式，孵化還須同蛋同詞綴。逐項計算低於該級的隻數加一半同級數，再除以完整樣本數。六項平均，每人只取最佳一隻。|同種・同じ入手方法、孵化は卵と特性も同条件。各能力で下位数と同ランク数の半分を足して完全な個体数で割ります。6項目を平均し、各人の最高の1体を比較します。'],
  ['B11 C06','记录获得时六维中达到最高档的项数，最多六项。|記錄獲得時六維中達到最高檔的項數，最多六項。|獲得時の6能力のうち最高ランクの項目数です。'],
  ['B12','同种同形态，按图鉴推荐属性的平均分位比较。没有可靠推荐时不排。|同種同形態，按圖鑑推薦屬性的平均百分位比較。沒有可靠推薦時不排。|同種・同形態で、図鑑の推奨能力の平均百分位を比較。根拠がない場合は集計しません。'],
  ['B13 C07','同种、同形态、同可替换槽位数。只数读全的非固定彩色词条。孵化另按原蛋和词缀分组。|同種、同形態、同可替換欄位數。只計完整讀取的非固定彩色詞條。孵化另按原蛋和詞綴分組。|同種・同じ姿・同じ交換枠数。固定を除く確認済みの虹特性数。孵化は卵・特性別。'],
  ['B14 C08','按该种奇波的推荐词条与负面效果计分，只比较相同形态和槽位数。|按該種奇波的推薦詞條與負面效果計分，只比較相同形態和欄位數。|推奨特性とマイナス効果を評価。同じ形態と枠数で比較します。'],
  ['B15 C09','同种、同形态、同工种，比较获取时的家园资质。匹配天赋单列，升级和临时状态不计入。|同種、同形態、同工種，比較取得時的家園資質。適用天賦另列，升級和暫時狀態不計入。|同種・同形態・同じ仕事で獲得時の適性を比較。対象の才能は別記し、育成後や一時的な変化は含めません。'],
  ['B16 C10','等权合并六维、词条适配和形态稀有度。孵化另分原蛋与词缀。|等權合併六維、詞條適配和形態稀有度。孵化另分原蛋與詞綴。|6能力・特性の相性・形態の希少度を等しく評価。孵化は卵や特性も区別します。'],
  ['B17','比较当天所有捕捉的平均相对名次，捕捉数量相同且每只资料齐全才入榜。|比較當天所有捕捉的平均相對名次，捕捉數量相同且每隻資料齊全才入榜。|全個体の相対順位の平均。同日に同数を捕獲し、全記録が揃った場合です。'],
  ['B18','只看参与玩家的偏好投票与当天捕捉的匹配度。|只看參與玩家的偏好投票與當天捕捉的匹配度。|参加者の人気投票とその日の捕獲結果の一致度です。'],
  ['B19','首轮扫描后，击败多少只奇波才第一次刷出特殊奇波？只比同一天、同一地图、星彩数量相同的记录。|首輪掃描後，擊敗多少隻奇波才第一次刷出特殊奇波？只比同一天、同一地圖、星彩數量相同的紀錄。|初回探索後、特殊キボが初めて再出現するまでに倒した数です。同日・同マップ・同じ星彩数の記録を比較します。'],
  ['B20','每击败 100 只奇波，平均刷出几只特殊奇波？只看完整记录，按天、地图、星彩数量和观察时长分组，时长每 30 分钟一档。|每擊敗 100 隻奇波，平均刷出幾隻特殊奇波？只看完整紀錄，按天、地圖、星彩數量和觀察時長分組，時長每 30 分鐘一檔。|キボを100体倒すごとの特殊キボ再出現数です。記録が揃った場合のみ、日付・マップ・星彩数・30分刻みの観測時間で比較します。'],
  ['C01','同原蛋同词缀，优先按已核实的物种权重比较。缺权重时只用当天同服样本。|同原蛋同詞綴，優先按已核實的物種權重比較。缺權重時只用當天同服樣本。|同じ卵と特性で、確認済みの種類別の重みを優先。不明時は当日の同サーバーの記録で比較します。'],
  ['C02 C03','只用事先设好的目标。相同原蛋、词缀与目标，按实际孵化数比较。首次命中还需能确定先后。|只用事先設好的目標。相同原蛋、詞綴與目標，按實際孵化數比較。首次命中還需能確定先後。|事前に設定した目標で、同じ卵と特性からの獲得を比較。初回の順位には孵化順の確認も必要です。'],
  ['C04','同一天、原蛋和词缀内，该形态的数量除以孵化总数。|同一天、原蛋和詞綴內，該形態的數量除以孵化總數。|同日の同じ卵と特性で、対象形態の数を孵化総数で割ります。'],
  ['C11','同日、相同蛋种组合与数量，比较各自同组内前四分之一的个体数。|同日、相同蛋種組合與數量，比較各自同組內前四分之一的個體數。|同日・同じ卵の内訳と個数で、各グループ上位25%に入った個体数を比較します。'],
  ['C12','同服同日、总数相同且原蛋和词缀种类一致。按组内各类蛋合计占比给所有人相同权重。少于两类或记录不全时只看分项。|同服同日、總數相同且原蛋和詞綴種類一致。按組內各類蛋合計占比給所有人相同權重。少於兩類或紀錄不全時只看分項。|同じサーバー・日・合計数・卵と特性の種類で比較。各種類の合計数の比率を全員に共通で適用します。2種類未満または欠測日は個別表示のみです。'],
  ['D01 D02','同日同箱，比较高稀有件数或预先指定的目标件数占全部产物的比例。混箱或无法配对的批次不进榜。|同日同箱，比較高稀有件數或預先指定的目標件數佔全部產物的比例。混箱或無法配對的批次不進榜。|同日・同じ箱で高レアや事前に指定した対象の個数が全報酬に占める割合です。種類混在・対応不明の開封は除外。'],
  ['D03 D05','公榜只比较高稀有产物。首次获得所用箱数越少越好，最长未出只计已结束的间隔。预选目标另见我的原始统计。|公榜僅比較高稀有產物。首次獲得所用箱數越少越好，最長未出只計已結束的間隔。預選目標另見我的原始統計。|公開順位は高レアのみ。初回獲得までの箱数は少ない順で、連続未獲得は確定した区間だけを比較します。事前目標は集計元の記録で確認できます。'],
  ['D04','同箱、同批次大小和次数，取单批高稀有件数最多的一次。|同箱、同批次大小和次數，取單批高稀有件數最多的一次。|同じ箱を同数ずつ同回数開封した中で最も多く高レアを得た1回を比較します。'],
  ['D06 D07','开箱数相同，分别比较不同种类数和符合角色攻略推荐的件数。同一件被多名角色推荐也只计一次。|開箱數相同，分別比較不同種類數和符合角色攻略推薦的件數。同一件符合多名角色推薦也只計一次。|同じ開封数で種類数と推奨品の個数を別々に集計。複数キャラの推奨品も1点ずつ数えます。'],
  ['D08','同配方每次产量相同。按下方比例备料，按库存最先用完的材料算可制作量。拆封数不能证明本人花了多少材料。|同配方每次產量相同。按下方比例備料，按庫存最先用完的材料算可製作量。拆封數不能證明本人花了多少材料。|製作数は同じレシピなら一定です。最初に不足する素材から製作可能数を計算します。開封数から実際の消費量は判定できません。'],
  ['D09','制作得到固定的记忆箱，拆封时才随机获得灵子。可按箱型查看高稀有、目标和角色推荐产物。|製作得到固定的記憶箱，拆封時才隨機獲得靈子。可按箱型查看高稀有、目標和角色推薦產物。|製作で手に入る記憶箱は固定です。開封時にランダムな霊子を入手します。箱ごとに高レア・目標・推奨品を確認できます。'],
  ['D10','同日、同箱、同开箱数，按高稀有件数比较在社区样本中的相对位置。|同日、同箱、同開箱數，按高稀有件數比較在社群樣本中的相對位置。|同日・同じ箱と開封数で、高レア獲得数の相対順位を比較します。'],
  ['E01 E11','同服、同角色、同版本、同等级、同突破、同星级和同定弦下，比较一项实测常驻属性。当前面板榜不限装备，同投入对照还要求装备和技能养成档位相同。|比較同角色、版本和養成階段的一項常駐屬性。同投入對照還要求裝備和技能檔位一致。|同キャラ・同バージョン・同育成段階の常時能力を比較。育成条件を揃える場合は装備とスキル段階も一致させます。'],
  ['E02','同角色同技能，按图鉴收录上限计算等级进度。|同角色同技能，按圖鑑收錄上限計算等級進度。|同じキャラとスキルで、図鑑の上限に対する進捗を比較します。'],
  ['E03','限定角色、等级、星级、突破、定弦、武器、灵子、搭档种类与技能等级。比较剩余装备下的常驻属性，不单独推算套装收益。|固定角色、武器、靈子、搭檔和技能等級，再比較面板屬性。|キャラ・武器・霊子・パートナー・スキルレベルを揃えて能力を比較します。'],
  ['E04 E05 E09 E12','在个人面板选择两份自己的配装，查看武器、灵子、搭档和各属性的变化。多项同时变化时不归因给某一件装备。|在個人面板選擇兩份自己的配裝，查看武器、靈子、搭檔和各屬性的變化。多項同時變化時不歸因給某一件裝備。|自分の装備を2組選んで、武器・霊子・パートナー・能力の差を確認できます。複数変更時は単一装備の効果と見なしません。'],
  ['E06','固定敌人未破韧，单人满能量起手。只代入常驻攻防、生命和双暴，在统一技能等级下逐段算期望伤害，再除以用时。爆发和持续分开，爆发不保证能连放。|固定敵人未破韌，單人滿能量起手。只代入常駐攻防、生命和雙暴，在統一技能等級下逐段算期望傷害，再除以用時。爆發和持續分開，爆發不保證能連放。|同じ敵のブレイク前に単独・エネルギー満タンで開始。常時の攻防・HP・会心率と会心ダメージを使い、統一したスキルレベルの期待ダメージを秒数で割ります。瞬間火力と継続火力は別集計です。'],
  ['E07','同角色、同版本、同养成阶段下，分别比较常驻治疗加成和受治疗加成。|同角色、同版本、同養成階段下，分別比較常駐治療加成和受治療加成。|同じキャラ・バージョン・育成段階で与回復と被回復の常時補正を別々に比較します。'],
  ['E08','按本人常驻破韧值、技能段数及目标抗性，比较敌人未破韧时每秒可削减的韧性。控制时间、队友贡献和破韧后的伤害不计。|按本人常駐破韌值、技能段數及目標抗性，比較敵人未破韌時每秒可削減的韌性。控制時間、隊友貢獻和破韌後的傷害不計。|本人の常時ブレイク値・各段の倍率・敵の耐性から、ブレイク前の毎秒の靭性削りを比較します。拘束時間・味方の貢献・ブレイク後のダメージは除外します。']
];
const descriptions=new Map(conditions.flatMap(([keys,text])=>keys.split(' ').map(code=>[code,text])));
const sources={
  rule:new Set(['A06','A07','A08','A12']),
  recipe:new Set(['D08','D09']),
  private:new Set(['E04','E05','E09','E12'])
};
export function kindOf(code) {
  for(const [kind,set] of Object.entries(sources))if(set.has(code))return kind;
  return 'board';
}
export function requirement(lang,code) {
  return t(lang,descriptions.get(code)||'');
}
const reasons={
  rule:'必得池不计胜负|必得池不計勝負|確定ガチャは対象外',
  recipe:'制作配方与拆封结果|製作配方與拆封結果|製作レシピと開封結果',
  inputs:'缺少可核实的数据|缺少可核實的資料|照合データ不足',
  private:'仅自己可见|僅自己可見|本人のみ'
};


// An empty leaderboard still answers "what can I compare here?". The
// index is rendered without JS, uses the same links as the results table
// and does not issue a database request for every option.
// MIT · YSER14/astrbot_plugin_miao, hard-rank.html (9617c739ea).
// Family artwork identifies the activity only. Never turn a receipt,
// a character name or a filtered cohort into an avatar of another person.
// Existing official inventory and activity icons from the daily game index.
function topicIcon(id){
  if(['B10','B11','B12','B13','B14','B16','C05','C06','C07','C08','C10'].includes(id))return 'ui-tex_pet_icon_dna';
  if(['B15','C09'].includes(id))return 'ui-tex_mainui_icon_home';
  if(['A02','A04','A06','A13','A14','E01','E11'].includes(id))return 'ui-tex_mainui_icon_herolist';
  if(['B02','B19','B20'].includes(id))return 'ui-tex_mainui_icon_map';
  if(['E07'].includes(id))return 'ui-tex_icon_item_hp_01';
  if(['E02','E03'].includes(id))return 'ui-tex_icon_item_expitemhero04';
  if(['A09','D04','D06','D10'].includes(id))return 'ui-tex_mainui_icon_bag';
  return {A:'ui-tex_icon_item_gift_4_100',B:'pet',C:'ui-tex_icon_petegg_feng03',
    D:'ui-tex_mainui_icon_soulessence',E:'ui-tex_icon_equipment_item_weapon_4_1'}[id[0]];
}
export function eventFace($,key){
  return $('<div class="face" aria-hidden="true"></div>').append(
    $('<img width="108" height="108" class="no-lightbox" alt="">')
      .attr('src','/game/portraits/'+artwork[key]+'.webp'));
}
function eventHeader($,scope,mode,rows) {
  const {lang,code,region}=scope,key=code[0],tr=s=>t(lang,s);
  const panel=$('<section class="hall-report not-prose"><div class="summary"><div class="board-context"></div><div class="summary-body"><div class="min-w-0"><div class="season"></div></div></div></div></section>').attr({'data-group':key,'data-family':key});
  panel.find('.board-context').text([regionText(lang,region),tr(groups[key])].join(' · '));
  panel.find('.summary-body').prepend(eventFace($,key));
  const title=mode==='board'?unit(lang,code):tr(reasons[mode]);
  panel.find('.season').append($('<strong></strong>').text(title),
    $('<span class="du-badge pill"></span>').text(state(lang,mode,rows)));
  panel.find('.season').after($('<p class="meta"></p>').text(requirement(lang,code)));
  return panel;
}

export function directory($,scope,route,rows=[],revision='',selected) {
  const {region,lang,group,code}=scope,tr=v=>t(lang,v);
  if(code){
    const mode=kindOf(code);
    const note=$('<div class="not-prose my-3 space-y-2" data-comparison></div>');
    note.append(eventHeader($,scope,mode,rows));
    if(mode==='board'){
      const more=$('<details class="du-collapse du-collapse-arrow bg-brand-soft"></details>');
      more.append($('<summary class="du-collapse-title font-medium"></summary>').text(tr('比较说明与算例|比較說明與算例|集計方法・計算例')));
      const lines=$('<div class="du-collapse-content space-y-2"></div>');
      for(const s of reasoning(lang,code,revision))lines.append($('<p></p>').text(s));
      note.append(more.append(lines));
    }
    return note;
  }
  const nav=$('<nav class="not-prose space-y-2 my-3" data-program></nav>')
    .attr('aria-label',tr('比较项目|比較項目|比較項目'));
  const linkFor=selected||(id=>route({region,lang,code:id},{},'boards'));
  const sections=Object.keys(groups).filter(k=>!group||k===group);
  for(const key of sections){
    const list=codes.filter(id=>id[0]===key);
    const open=list.filter(id=>kindOf(id)==='board');
    const details=$('<details class="du-collapse du-collapse-arrow bg-brand-soft"></details>');
    if(group&&!rows.length)details.attr('open','');
    const summary=$('<summary class="du-collapse-title font-semibold cursor-pointer"></summary>');
    summary.append(tr(groups[key]),' · ',open.length+' '+tr('项排行|項排行|項目'));
    const choices=$('<div class="du-collapse-content min-w-0 space-y-3"></div>');
    const boards=$('<div class="hall-choices ux"></div>');
    for(const id of open){
      const link=$('<a class="u228-c no-styling"></a>')
        .attr({href:linkFor(id),'data-comparison':id});
      const icon=topicIcon(id);
      link.append($('<div class="u228-in"></div>').append(
        $('<img alt="" class="no-lightbox" loading="lazy" width="38" height="38">').attr('src','/game/'+icon+'.webp'),
        $('<span></span>').text(label(lang,id))));
      boards.append(link);
    }
    choices.append(boards);
    for(const [mode,set] of Object.entries(sources)){
      const keys=list.filter(id=>set.has(id));
      if(!keys.length)continue;
      const row=$('<div class="text-sm space-y-1"></div>');
      row.append($('<strong></strong>').text(tr(reasons[mode])));
      const extra=$('<div class="flex flex-wrap gap-2"></div>');
      for(const id of keys)extra.append($('<a class="du-link du-link-hover"></a>').attr({
        href:linkFor(id),'data-explanation':id
      }).text(label(lang,id)));
      row.attr('data-kind',mode).append(extra);
      row.append($('<p></p>').text(requirement(lang,keys[0])));
      if(mode==='private')row.append($('<a href="#mine" class="du-btn du-btn-sm no-styling"></a>')
        .text(tr('查看个人面板|查看個人面板|自分のステータスを見る')));
      choices.append(row);
    }
    nav.append(details.append(summary,choices));
  }
  return nav;
}
