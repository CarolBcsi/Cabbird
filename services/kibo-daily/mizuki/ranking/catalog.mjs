// The same names and units are used by public results, personal views and
// exports. The presence of a label never enables an unverified comparison.
export const artwork={A:104001,B:500020,C:500573,D:10014,E:101010};
const names={
 A:[
 '单池首次出金|單池首次出金|最初の最高レア',
 '首次获得目标 UP|首次獲得目標 UP|最初のピックアップ',
 '平均出金间隔|平均出金間隔|最高レアの平均間隔',
 '平均 UP 成本|平均 UP 成本|ピックアップ平均回数',
 '最高稀有度命中率|最高稀有度命中率|最高レアの獲得率',
 'UP 命中率|UP 命中率|ピックアップ率',
 '小保底胜率|小保底勝率|仮天井の的中率',
 '最长连中 UP|最長連中 UP|連続ピックアップ',
 '十连最多出金|十連最多出金|10連の最高レア数',
 '提前出金概率|提前出金機率|初回までの累積確率',
 '最长未出金|最長未出金|最高レアなしの最長回数',
 '连续歪池|連續歪池|連続すり抜け',
 '单池运气|單池運氣|ガチャ別の運',
 '跨池运气|跨池運氣|複数ガチャの運'],
 B:[
 '每日特殊捕捉|每日特殊捕捉|特殊キボの捕獲数',
 '首轮特殊发现|首輪特殊發現|初回探索の発見数',
 '异色捕捉|異色捕捉|異色の捕獲',
 '星彩捕捉|星彩捕捉|星彩の捕獲',
 '闪光捕捉|閃光捕捉|閃光の捕獲',
 '异色闪光捕捉|異色閃光捕捉|異色・閃光の捕獲',
 '星彩闪光捕捉|星彩閃光捕捉|星彩・閃光の捕獲',
 '捕捉物种数|捕捉物種數|捕獲した種類',
 '同种形态稀有度|同種形態稀有度|同種の希少度',
 '捕捉时六维|捕捉時六維|捕獲時の6能力',
 '捕捉时满资质|捕捉時滿資質|捕獲時の最大資質数',
 '核心属性|核心屬性|主要能力',
 '捕捉时彩色词条|捕捉時彩色詞條|捕獲時の虹特性',
 '词条适配|詞條適配|特性の相性',
 '捕捉时工种资质|捕捉時工種資質|捕獲時の仕事適性',
 '单只综合|單隻綜合|個体の総合評価',
 '全天捕捉质量|全天捕捉品質|一日の捕獲評価',
 '捕获人气偏好|捕獲人氣偏好|人気投票との一致度',
 '再刷前击败数|再刷前擊敗數|再出現までの討伐数',
 '每百次击败再刷数|每百次擊敗再刷數|討伐100回あたりの再出現'],
 C:[
 '原蛋出种|原蛋出種|卵ごとの種類',
 '目标奇波命中|目標奇波命中|目標のキボ',
 '首次孵出目标|首次孵出目標|初めて目標を獲得',
 '特殊形态孵出|特殊形態孵出|特殊な形態の孵化',
 '出壳时六维|出殼時六維|孵化時の6能力',
 '出壳时满资质|出殼時滿資質|孵化時の最大資質数',
 '出壳时彩色词条|出殼時彩色詞條|孵化時の虹特性',
 '孵化词条适配|孵化詞條適配|孵化特性の相性',
 '出壳时工种资质|出殼時工種資質|孵化時の仕事適性',
 '单蛋代表作|單蛋代表作|卵ごとの評価',
 '每日优质孵化|每日優質孵化|一日の孵化評価',
 '跨蛋综合|跨蛋綜合|孵化の総合評価'],
 D:[
 '高稀有产物占比|高稀有產物占比|高レアの個数割合',
 '目标产物占比|目標產物占比|目標品の個数割合',
 '首次拆出高稀有|首次拆出高稀有|高レア初回開封',
 '单批高稀有收获|單批高稀有收穫|一括開封の高レア数',
 '高稀有最长未出间隔（已结束）|高稀有最長未出間隔（已結束）|高レア未獲得の最長回数（確定）',
 '拆封收集种类|拆封收集種類|開封で得た種類',
 '符合角色推荐的产物|符合角色推薦的產物|キャラ推奨品の数',
 '材料投入效率|材料投入效率|素材の効率',
 '随机合成|隨機合成|ランダム合成',
 '拆封综合|拆封綜合|開封の総合評価'],
 E:[
 '同角色当前面板|同角色當前面板|同キャラの能力',
 '技能等级对照|技能等級對照|スキルレベル比較',
 '装备组合|裝備組合|装備構成',
 '更换武器|更換武器|武器の変更',
 '灵子适配|靈子適配|霊子の相性',
 '循环秒伤试算|循環秒傷試算|ローテーションDPS試算',
 '治疗与受治疗加成|治療與受治療加成|与回復・被回復補正',
 '每秒破韧试算|每秒破韌試算|毎秒の靭性削り試算',
 '奇波搭档|奇波搭檔|キボの相性',
 null, // Retired. Never reuse the numeric ID in challenges or saved links.
 '同养成阶段属性|同養成階段屬性|同じ育成段階の能力',
 '配装对比|配裝對比|装備の比較']
};
export const languages=['zh-CN','zh-TW','ja-JP'];
export const t=(lang,s)=>s.split('|')[languages.indexOf(lang)]||s.split('|')[0];
export const label=(lang,code)=>t(lang,names[code[0]]?.[Number(code.slice(1))-1]||'');
export const regionText=(lang,region)=>t(lang,({cn:'国服|陸服|中国',jp:'日服|日服|日本',global:'国际服|國際服|グローバル'})[region]);
export const groups={A:'抽卡|抽卡|ガチャ',B:'野外奇波|野外奇波|野生キボ',C:'孵化|孵化|孵化',D:'记忆拆封|記憶拆封|記憶開封',E:'角色面板|角色面板|キャラ'};
export const paths={A:'/draws',B:'/wild',C:'/hatch',D:'/memory',E:'/atlas?book=build'};
export const media={A:'/game/city.webp',B:'/game/field.webp',C:'/game/valley.webp',D:'/game/harbor.webp',E:'/game/hero.webp'};
export const codes=Object.entries(names).flatMap(([key,rows])=>rows.map((name,i)=>name&&key+String(i+1).padStart(2,'0')).filter(Boolean));
export const low=new Set(['A01','A02','A03','A04','A10','B19','C03','D03']);
export const adjusted=new Set(['A05','A06','A07','C02','C04','D01','D02']);
export const number=(lang,v)=>new Intl.NumberFormat(lang,{maximumFractionDigits:2}).format(v);
export const pct=(lang,v)=>new Intl.NumberFormat(lang,{style:'percent',maximumFractionDigits:v>0&&v<0.001?4:2}).format(v);
const forms=[
 '普通|普通|通常','异色|異色|色違い','闪光|閃光|閃光','异色闪光|異色閃光|色違い・閃光','星彩','星彩闪光|星彩閃光|星彩・閃光'];
export const formName=(lang,i)=>t(lang,forms[i]||'形态未知|形態未知|形態不明');
export const jobName=(lang,id)=>jobs[id]?t(lang,jobs[id]):t(lang,'工种|工種|仕事')+' '+id;
const jobs={1:'燃火|燃火|点火',2:'手工|手工|手作業',3:'伐木|伐木|伐採',4:'元素',5:'耕作|耕作|畑仕事',6:'浇水|澆水|水やり',
  7:'采矿|採礦|採鉱',9:'照料|照料|世話',11:'锻造|鍛造|鍛造'};
export const worlds={100:'新芽山谷|新芽山谷|新芽の谷',101:'弗利斯城邦|弗利斯城邦|フリス都市国家',200:'夏露露村|夏露露村|シャルル村'};
const affixes=['高资质概率提高|高資質機率提高|高素質の確率上昇','必出高资质|必出高資質|高素質確定',
  '异色概率提高|異色機率提高|色違いの確率上昇','必出异色|必出異色|色違い確定',
  '闪光概率提高|閃光機率提高|閃光の確率上昇','必出闪光|必出閃光|閃光確定',
  '星彩概率提高|星彩機率提高|星彩の確率上昇','必出星彩|必出星彩|星彩確定',
  '稀有异色概率提高|稀有異色機率提高|レア色違いの確率上昇','必出稀有异色|必出稀有異色|レア色違い確定',
  '稀有星彩概率提高|稀有星彩機率提高|レア星彩の確率上昇','必出稀有星彩|必出稀有星彩|レア星彩確定'];
export function affixName(lang,z){
  const mask=Number(z);
  if(!Number.isInteger(mask)||mask<0||mask>=4096)return t(lang,'词缀未知|詞綴未知|特性不明');
  return mask?affixes.filter((_,i)=>mask&(1<<i)).map(v=>t(lang,v)).join('＋'):t(lang,'无词缀|無詞綴|特性なし');
}
// The full equipment key may only be used inside the private result.
// Shared with the server so no browser request can expose those fields.
export const equipment=code=>code==='E03'||code==='E11';
// Aggregate sensitive cohorts before publication. The private ranking
// still compares exact rosters, equipment and encounter parameters.
export const groupDepth=Object.freeze({E03:7,E11:7,E06:11,E07:7,E08:11,C11:2,C12:2});
export const restricted=code=>Object.hasOwn(groupDepth,code);
export function publicScope(code,cohort){
  if(!restricted(code))return cohort;
  const parts=cohort.split('/'),visible=parts.slice(0,groupDepth[code]);
  return visible.join('/');
}
export function position({n,rank,tied}){
  if(![n,rank,tied].every(Number.isSafeInteger)||n<2||rank<1||tied<1||rank+tied>n+1)return null;
  const below=n-rank-tied+1;
  return {below,mid:(below+tied/2)/n};
}
export const grades=['','F','E','D','C','B','A','S','SS','SSS'];
export const axes=['生命|生命|HP','攻击|攻擊|攻撃','防御|防禦|防御','暴击率|暴擊率|会心率','破韧值|破韌值|靭性削り','超限强度|超限強度|超限強度'];
const scaled=new Set(['A13','A14','B09','B10','B12','B14','B16','B17','B18','C01','C05','C08','C10','C12','D10']);
const stats={
  31:'吸血系数|吸血係數|吸血係数',
  32:'反弹系数|反彈係數|反射係数',
  33:'冷却减少|冷卻減少|クールタイム短縮',
  51:'无属性伤害增幅|無屬性傷害增幅|無属性ダメージ増幅',
  52:'火属性伤害增幅|火屬性傷害增幅|火属性ダメージ増幅',
  53:'风属性伤害增幅|風屬性傷害增幅|風属性ダメージ増幅',
  54:'地属性伤害增幅|地屬性傷害增幅|地属性ダメージ増幅',
  55:'木属性伤害增幅|木屬性傷害增幅|木属性ダメージ増幅',
  56:'冰属性伤害增幅|冰屬性傷害增幅|氷属性ダメージ増幅',
  57:'水属性伤害增幅|水屬性傷害增幅|水属性ダメージ増幅',
  58:'雷属性伤害增幅|雷屬性傷害增幅|雷属性ダメージ増幅',
  59:'光属性伤害增幅|光屬性傷害增幅|光属性ダメージ増幅',
  60:'暗属性伤害增幅|暗屬性傷害增幅|闇属性ダメージ増幅',
  61:'无属性伤害减免|無屬性傷害減免|無属性ダメージ軽減',
  62:'火属性伤害减免|火屬性傷害減免|火属性ダメージ軽減',
  63:'风属性伤害减免|風屬性傷害減免|風属性ダメージ軽減',
  64:'地属性伤害减免|地屬性傷害減免|地属性ダメージ軽減',
  65:'木属性伤害减免|木屬性傷害減免|木属性ダメージ軽減',
  66:'冰属性伤害减免|冰屬性傷害減免|氷属性ダメージ軽減',
  67:'水属性伤害减免|水屬性傷害減免|水属性ダメージ軽減',
  68:'雷属性伤害减免|雷屬性傷害減免|雷属性ダメージ軽減',
  69:'光属性伤害减免|光屬性傷害減免|光属性ダメージ軽減',
  70:'暗属性伤害减免|暗屬性傷害減免|闇属性ダメージ軽減',
  101:'受到暴击伤害减免|受到暴擊傷害減免|会心ダメージ軽減',
  102:'减暴率|減暴率|会心発生率減少',
  115:'冷却缩减|冷卻縮減|クールタイム短縮',
  118:'星鸣技冷却缩减|星鳴技冷卻縮減|星響スキルクールタイム短縮',
  122:'施加护盾增幅|施加護盾增幅|シールド付与増幅',
  123:'受护盾增幅|受護盾增幅|被シールド増幅',
  124:'护盾强效|護盾強效|シールド効果増加',
  125:'普通攻击伤害增幅|普通攻擊傷害增幅|通常攻撃ダメージ増幅',
  127:'重击伤害增幅|重擊傷害增幅|チャージ攻撃ダメージ増幅',
  129:'星鸣技伤害增幅|星鳴技傷害增幅|星響スキルダメージ増幅',
  131:'下落攻击伤害增幅|下落攻擊傷害增幅|落下攻撃ダメージ増幅',
  133:'星决技伤害增幅|星決技傷害增幅|星極スキルダメージ増幅',
  222:'架势条破坏效率|架勢條破壞效率|ブレイク効率',
  227:'能量自动回复增幅|能量自動回覆增幅|エネルギー自動回復量増幅',
  228:'能量攻击回复增幅|能量攻擊回覆增幅|攻撃時エネルギー回復量増幅',
  1:'攻击|攻擊|攻撃力',3:'防御|防禦|防御力',5:'生命|生命|HP',6:'能量上限|能量上限|エネルギー上限',
  7:'暴击率|暴擊率|会心率',8:'暴击伤害|暴擊傷害|会心ダメージ',21:'伤害加成|傷害加成|ダメージ加算',
  22:'减伤|減傷|ダメージ軽減',23:'治疗加成|治療加成|治療効果',24:'受治疗加成|受治療加成|被治療効果',
  29:'防御穿透|防禦穿透|防御貫通',105:'能量回复|能量回復|エネルギー回復',
  229:'超限强度|超限強度|EX強度',230:'破韧值|破韌值|ブレイク値',231:'超限暴击率|超限暴擊率|EX会心率'};
export const panelAttributes=Object.keys(stats).map(Number);
export const statLabel=(lang,id)=>t(lang,stats[id]||'属性|屬性|能力')+(stats[id]?'':' '+id);
const absolute=id=>[1,3,5,6,229,230].includes(Number(id));
export const statFormat=(lang,id,value)=>absolute(id)?number(lang,value):pct(lang,value);
export function changeText(lang,id,delta){
  if(!delta)return '0';
  return (delta>0?'+':'')+(absolute(id)?statFormat(lang,id,delta):
    number(lang,delta*100)+t(lang,' 个百分点| 個百分點| ポイント'));
}
export const displayStat=(lang,id,raw)=>statFormat(lang,id,Number(id)===6?raw:raw/10000);
export function editionText(lang,page){
  if(!page?.batchRef||!page.asOf)return '';
  const at=page.asOf.replace('T',' ').slice(0,16);
  return t(lang,'统计截至 |統計截至 |集計日時 ')+at+' UTC · '+t(lang,'批次 |批次 |集計版 ')+page.batchRef+
    (page.settling?t(lang,' · 其余分组计算中| · 其餘分組計算中| ・ほかの条件は集計中'):'');
}
export function scoreText(lang,code,value,cohort='') {
  if(['E01','E03','E07','E11'].includes(code))return statFormat(lang,cohort.split('/')[6],value);
  if(code==='E02')return pct(lang,value/100);
  if(code==='E06')return number(lang,value)+t(lang,' 伤害/秒| 傷害/秒| ダメージ/秒');
  if(code==='E08')return number(lang,value)+t(lang,' 韧性/秒| 韌性/秒| 靭性/秒');
  const k=code[0],i=Number(code.slice(1));
  if(adjusted.has(code)||code==='A10')return pct(lang,value);
  if(['B13','C07'].includes(code))return number(lang,value)+t(lang,' 条彩色词条| 條彩色詞條| 個の虹特性');
  const unit=scaled.has(code)?' / 100':
    k==='A'?[1,2,3,4,11].includes(i)?' 抽| 抽| 回':i===9?' 金| 金| 件':' 次| 次| 回':
    ['B08','D06'].includes(code)?' 种| 種| 種':
    ['B11','C06'].includes(code)?' / 6':
    code==='C03'?' 枚':['D03','D05'].includes(code)?' 箱':
    ['D04','D07'].includes(code)?' 件| 件| 個':
    code==='B20'?' 只 / 百次| 隻 / 百次| 体 / 100回':
    k==='B'&&(i<=7||i===19)||code==='C11'?' 只| 隻| 体':'';
  return number(lang,value)+t(lang,unit);
}
export function encounterName(data,group,id) {
  if(!/^[1-9]\d{0,8}$/.test(String(id)))return '';
  const row=data.encounters?.[group]?.[id],i=languages.indexOf(data.lang);
  return row?.[i]||row?.[3]||'';
}
export function encounterLink(data,id) {
  const index=languages.indexOf(data.lang);
  if(index<0||!/^[1-9]\d{0,8}$/.test(String(id)))return '';
  const ref=data.encounters?.stage?.[id]?.[4+index];
  if(!ref)return '';
  const list=/^rank-\d+$/.test(ref)?'guide':'wiki';
  return '/atlas?'+new URLSearchParams({region:data.region,lang:data.lang,edition:data.lang,book:'stage',list,ref})+'#entries';
}
export function scopeText(data,code,cohort) {
  const {lang,labels={},pools={}}=data;
  const tr=s=>t(lang,s),frags=cohort.split('/'),[x,y,z,u,v]=frags;
  const name=(id,title)=>labels[id]||tr(title)+' '+id;
  const pet=id=>name(id,'奇波|奇波|キボ'),egg=id=>name(id,'蛋|蛋|卵'),box=id=>name(id,'箱');
  const qty=n=>n+tr(' 只| 隻| 体'),slots=n=>n+tr(' 个可替换词条| 個可替換詞條| 交換可能特性');
  const job=id=>jobName(lang,id);
  const parts=[];
  if(code[0]==='A'){
    const match=pools[z];
    if(code==='A14')parts.push(x+' – '+y);
    else parts.push(match||tr('卡池|卡池|ガチャ')+' '+y);
    if(u!==undefined)parts.push(code==='A09'?u+tr(' 次十连| 次十連| ×10連'):tr('继承 |繼承 |引継ぎ ')+u+tr(' 抽| 抽| 回'));
    if(v!==undefined)parts.push(name(v,'目标|目標|対象'));
  } else if(code[0]==='B') {
    if(x.includes('-')) {
      parts.push(x);
      if(['B02','B19','B20'].includes(code)){
        parts.push(worlds[y]?tr(worlds[y]):name(y,'地图|地圖|マップ'));
        if(z)parts.push(tr('首轮星彩 |首輪星彩 |初回星彩 ')+z);
        if(u)parts.push((Number(u)-1)*30+'–'+(Number(u)*30)+tr(' 分钟| 分鐘| 分'));
      }else if(['B08','B17','B18'].includes(code))parts.push(qty(y));
      else if(y)parts.push(pet(y));
      if(code==='B16'&&z)parts.push(slots(z));
    }else {
      parts.push(pet(x));
      if(y)parts.push(code==='B15'?job(y):formName(lang,y));
      if(z)parts.push(code==='B15'?formName(lang,z):slots(z));
    }
  } else if(code[0]==='C') {
    parts.push(x.includes('-')?x:pet(x));
    if(['C11','C12'].includes(code)){
      parts.push(y+tr(' 枚蛋| 枚蛋| 個の卵'));
      if(z)parts.push(tr('相同原蛋与词缀组合|相同原蛋與詞綴組合|同じ卵・特性の構成'));
    }else{
      if(y)parts.push(egg(y));
      if(z)parts.push(affixName(lang,z));
      if(u)parts.push(code==='C09'?job(u):['C02','C03'].includes(code)?pet(u):formName(lang,u));
      if(v)parts.push(code==='C09'?formName(lang,v):slots(v));
    }
  } else if(code[0]==='D'){
    parts.push(x,box(y));
    if(z)parts.push(code==='D02'?name(z,'目标|目標|対象'):z+tr(' 箱'));
    if(u)parts.push(u+tr(' 批| 批| 回'));
  } else if(['E06','E08'].includes(code)) {
    const [,patch,level,rank,star,grade,key,stage,foe,fourth]=frags;
    parts.push(name(x,'角色|角色|キャラ')+' Lv.'+level,'★'+star,tr('突破 |突破 |突破 ')+rank,
      tr('定弦 |定弦 |調律 ')+grade,'v'+patch,
      tr(key==='steady'?'持续|持續|継続':'爆发|爆發|瞬間'),
      encounterName(data,'stage',stage)||tr('关卡 |關卡 |ステージ ')+stage,
      (encounterName(data,'enemy',foe)||tr('敌人 |敵人 |敵 ')+foe)+' Lv.'+fourth);
  } else if(['E01','E02','E03','E07','E11'].includes(code)) {
    const [,patch,level,rank,star,grade,key,main,soul,petId,learned]=frags;
    parts.push(name(x,'角色|角色|キャラ')+' Lv.'+level,code==='E02'?name(key,'技能|技能|スキル')+' / '+main:statLabel(lang,key));
    parts.push(tr('突破 |突破 |突破 ')+rank+' · '+star+'★ · '+tr('定弦 |定弦 |調律 ')+grade,'v'+patch);
    if(code==='E03'&&main&&soul) {
      const equipped=(v,p)=>{const [id,lv,g,q]=v.split('.');return name(id,p)+' Lv.'+lv+' '+g+'★'+(q?' Q'+q:'');};
      parts.push(equipped(main,'武器'),equipped(soul,'灵子|靈子|霊子'),petId==='0'?tr('无搭档|無搭檔|パートナーなし'):pet(petId),
        tr('技能 |技能 |スキル ')+(learned||'').split('.').join('/'));
    } else if(code==='E11'&&main&&soul){
      parts.push(tr('装备等级/品阶/品质 |裝備等級/品階/品質 |装備レベル/段階/品質 ')+main.replaceAll('.','/').replaceAll('-',' · '),
        tr('灵子等级/星级 |靈子等級/星級 |霊子のレベル/星 ')+soul.replaceAll('.','/'),
        tr('技能 |技能 |スキル ')+(petId||'').split('.').join('/'));
    }
  } else parts.push(...frags.map(n=>labels[n]||n));
  return parts.join(' · ');
}
