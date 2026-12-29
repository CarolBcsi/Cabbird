#pragma once

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace kibo::web::odds {
using Text=std::string;
using View=std::string_view;
using Line=std::vector<Text>;
using Rows=std::vector<Line>;
using Sheets=std::vector<std::pair<Text,Rows>>;
struct Topic {View key,zh,tw,ja; int minimum;};
inline constexpr Topic topics[]{
    {"capture","星结捕获","星結捕獲","捕獲",11},
    {"eggs","奇波孵化","奇波孵化","孵化",11},
    {"factors","先天与额外因子","先天與額外因子","因子",9},
    {"labor","家园工种","家園工種","ホーム作業",7},
    {"mount","骑乘速度","騎乘速度","騎乗速度",2},
    {"echo","捕获与孵化回响","捕獲與孵化回響","捕獲・孵化の報酬",2},
    {"forge","锻造品阶","鍛造品階","鍛造の品質",4},
    {"gacha","观测公示","觀測公示","ガチャ",10}
};
inline int Index(View path) {
    constexpr View prefix="probability?topic=";
    if (path.starts_with(prefix)) path.remove_prefix(prefix.size());
    for (int i=0;i<int(std::size(topics));++i) if (path==topics[i].key) return i;
    return -1;
}
inline int Integer(View text) {
    int value=0;
    auto [stop,ec]=std::from_chars(text.data(),text.data()+text.size(),value);
    return ec==std::errc{} && stop==text.data()+text.size() && value>=0?value:-1;
}
inline double Decimal(View text) {
    double value=0;
    auto [stop,ec]=std::from_chars(text.data(),text.data()+text.size(),value,std::chars_format::fixed);
    return ec==std::errc{} && stop==text.data()+text.size() && value>=0 && std::isfinite(value)?value:-1;
}

enum Kind { Normal, Elite, Boss };
inline int Class(View name) {
    if (name=="普通") return Normal;
    if (name=="精英") return Elite;
    if (name=="幻兽" || name=="首领奇波" || name=="首领奇波（两阶段血条）" ||
        name=="首领奇波（血条不分段）") return Boss;
    return -1;
}
struct Pity {int free{}; double multiplier{}; bool enabled{};};
struct Card {
    Text name;
    int power{};
    int bonus[2][7]{};
    Pity rules[3][7]{};
};
struct Target {
    Text name,variant;
    int hp{},factor{},ceiling{},tier{};
    std::vector<int> numbers;
};
struct Book {
    std::array<Card,9> cards{};
    int survey[10]{};
    double decay[16][3]{};
    std::map<int,Target> targets;
    std::map<Text,int,std::less<>> colors;
    std::array<std::array<double,2>,3> awards{};
};
// The public sheets use shortened continuation rows for repeated values.
// Restore only an explicitly supported shape before filtering or paging.
struct Matrix {
    Line columns;
    Rows rows;
    Line subjects;
    bool Append(Line values) {
        if (values.size()!=columns.size() || values.empty()) return false;
        rows.push_back(std::move(values));
        return true;
    }
};
inline bool Normalize(View topic,View title,const Rows& rows,Matrix& out) {
    if (rows.size()<2 || rows.front().empty()) return false;
    std::size_t start=rows[0].size()==1?1:0;
    if (topic=="capture" && title.starts_with("奇波分类")) {
        out.columns={"奇波"};
        for (std::size_t i=start;i<rows.size();++i) for (auto& word:rows[i])
            if (!word.empty()) out.Append({word});
        return !out.rows.empty();
    }
    if (topic=="eggs" && title.starts_with("奇波蛋选项赋予概率")) {
        if (rows[start]!=Line{"适用奇波蛋"}) return false;
        for (++start;start<rows.size();++start) {
            if (!rows[start].empty() && rows[start][0]=="第一项选项") break;
            for (auto& word:rows[start]) if (!word.empty()) out.subjects.push_back(word);
        }
        if (out.subjects.empty() || start>=rows.size()) return false;
    }
    if (topic=="eggs" && title=="各奇波蛋基础概率与综合概率") {
        out.columns=rows[start++];
        if (out.columns.size()!=7 || out.columns[1]!="蛋名" || out.columns[4]!="综合概率（含保底）") return false;
        for (;start<rows.size();++start) {
            auto& line=rows[start];
            if (line.size()==7) {
                if (line[1].empty() || !out.Append(line)) return false;
            } else if (line.size()==3 && !out.rows.empty()) {
                const auto& parent=out.rows.back();
                if (!out.Append({parent[0],parent[1],line[0],line[1],line[2],parent[5],parent[6]})) return false;
            } else return false;
        }
        return !out.rows.empty();
    }
    if (topic=="labor") {
        if (title=="孵化各奇波的工种与评分范围") {
            if (rows.size()<4 || rows[1].size()!=4 || rows[2].size()!=4) return false;
            out.columns={rows[1][0],rows[1][1],rows[1][2]};
            for (auto& world:rows[2]) out.columns.push_back("世界 "+world);
            start=3;
        } else if (title.starts_with("捕获时按最高")) {
            if (rows.size()<4 || rows[1].size()!=6 || rows[2].size()!=3) return false;
            out.columns=rows[1];
            for (std::size_t i=3;i<rows.size();++i) {
                auto& line=rows[i];
                if (line.size()==4 && !out.rows.empty()) {
                    const auto& parent=out.rows.back();
                    if (!out.Append({parent[0],parent[1],line[0],line[1],line[2],line[3]})) return false;
                } else if (!out.Append(line)) return false;
            }
            return true;
        } else if (title.starts_with("捕获角斗蜥时")) {
            if (rows.size()<4 || rows[1].size()!=4 || rows[2].size()!=8) return false;
            out.columns={"世界等级","评分","获取概率"};
            for (int i=0;i<4;++i) for (std::size_t j=3;j<rows.size();++j) {
                auto& line=rows[j];
                if (line.size()!=8 || line[i*2].empty()!=line[i*2+1].empty()) return false;
                if (!line[i*2].empty()) out.Append({rows[1][i],line[i*2],line[i*2+1]});
            }
            return !out.rows.empty();
        } else if (title=="各区域的工种评分组") {
            auto at=std::find_if(rows.begin(),rows.end(),[](const Line& line){
                return line.size()==5 && line[0]=="最早可捕获区域";
            });
            if (at==rows.end()) return false;
            start=std::size_t(at-rows.begin());
        } else if (title=="捕获与孵化的工种分数概率") {
            out.columns={"评分范围","工种评分","获取概率"};
            for (std::size_t i=2;i<rows.size();) {
                auto& labels=rows[i++];
                if (labels.size()!=9 || labels[0]!="工种评分") return false;
                std::size_t j=i;
                while (j<rows.size() && rows[j].size()==9 && rows[j][0]!="工种评分") ++j;
                if (i==j) return false;
                for (int k=1;k<9;++k) for (auto row=i;row<j;++row) {
                    if (rows[row][k].empty()) continue;
                    if (labels[k].empty() || !out.Append({labels[k],rows[row][0],rows[row][k]})) return false;
                }
                i=j;
            }
            return !out.rows.empty();
        } else if (title.starts_with("孵化基础范围")) start=2;
    }
    if (topic=="gacha") {
        if (title.ends_with("可选的五星灵子")) {
            out.columns={"灵子"};
            for (std::size_t i=start;i<rows.size();++i)
                for (auto& value:rows[i]) if (!value.empty()) out.Append({value});
            return !out.rows.empty();
        }
        if (title.ends_with("五星角色自选奖励与 90 抽保底")) {
            if (rows.size()!=4 || rows[1].size()!=2 || rows[2].size()!=2 || rows[3].size()!=4) return false;
            out.columns={"方式","触发条件","结果","概率"};
            for (int i=0;i<2;++i) out.Append({rows[1][i],rows[2][i],rows[3][2*i],rows[3][2*i+1]});
            return true;
        }
        if (rows[start].size()==4 && rows[start][0]=="角色名称") {
            out.columns={"角色名称","获取概率"};
            for (std::size_t j=start+1;j<rows.size();++j) {
                auto& line=rows[j];
                if (line.size()!=4) return false;
                for (int col:{0,2}) if (!line[col].empty()) out.Append({line[col],line[col+1]});
            }
            return !out.rows.empty();
        }
        if (rows.size()<start+4 || rows[start].size()!=2 || rows[start+1].size()!=2 || rows[start+2].size()!=8)
            return false;
        out.columns={"可获得条目","星级","类别",rows[start][0],rows[start][1]};
        // The two sides are different lists. Join by item, grade and
        // category, so a blank side remains blank and never receives a 0.
        std::map<std::array<Text,3>,std::size_t> byName;
        for (int off:{0,4}) for (std::size_t j=start+3;j<rows.size();++j) {
            auto& line=rows[j];
            if (line.size()!=8) return false;
            if (line[off].empty()) {
                if (!line[off+1].empty() || !line[off+2].empty() || !line[off+3].empty()) return false;
                continue;
            }
            std::array<Text,3> id{line[off],line[off+1],line[off+2]};
            auto [at,added]=byName.emplace(id,out.rows.size());
            if (added) out.Append({id[0],id[1],id[2],{},{}});
            auto& pct=out.rows[at->second][off?4:3];
            if (!pct.empty()) return false;
            pct=line[off+3];
        }
        out.subjects={rows[start][0]+" · "+rows[start+1][0],rows[start][1]+" · "+rows[start+1][1]};
        return !out.rows.empty();
    }
    if (start>=rows.size()) return false;
    if (out.columns.empty()) out.columns=rows[start++];
    for (;start<rows.size();++start) if (!out.Append(rows[start])) return false;
    return !out.rows.empty();
}

// Percentages in the notices have six decimal places. Check every score
// before using the distribution. Do not redistribute a missing outcome.
struct Scores {
    std::map<int,double> mass;
    double AtLeast(int target) const {
        double sum=0;
        for (auto it=mass.lower_bound(target);it!=mass.end();++it) sum+=it->second;
        return std::min(sum,1.);
    }
    double Average() const {
        double sum=0;
        for (auto [x,p]:mass) sum+=x*p;
        return sum;
    }
};
using Bands=std::map<Text,Scores,std::less<>>;
inline bool ParseScores(const Matrix& table,Bands& scores) {
    for (auto& line:table.rows) {
        if (line.size()!=3 || !line[2].ends_with('%')) return false;
        int points=Integer(line[1]);
        double p=Decimal(View(line[2]).substr(0,line[2].size()-1));
        if (points<1 || points>1000 || p<0 || p>100 ||
            !scores[line[0]].mass.emplace(points,p/100.).second) return false;
    }
    if (scores.empty()) return false;
    for (auto& [label,band]:scores) {
        int lo=band.mass.begin()->first,hi=band.mass.rbegin()->first;
        if (std::to_string(lo)+"~"+std::to_string(hi)+" 分"!=label ||
            int(band.mass.size())!=hi-lo+1) return false;
        double sum=0;
        for (auto [_,p]:band.mass) sum+=p;
        if (std::abs(sum-1.)>0.000001) return false;
    }
    return true;
}
inline const Target* FindTarget(const Book& book,int code) {
    if (auto found=book.targets.find(code);found!=book.targets.end()) return &found->second;
    for (auto& [_,target]:book.targets)
        if (std::find(target.numbers.begin(),target.numbers.end(),code)!=target.numbers.end()) return &target;
    return nullptr;
}
inline constexpr std::array cardIds{1,2,7,3,8,4,6,5,9};
inline int CardSlot(int id) {
    auto at=std::find(cardIds.begin(),cardIds.end(),id);
    return at==cardIds.end()?-1:int(at-cardIds.begin());
}
struct Page {
    Sheets sheets;
    std::vector<Matrix> tables;
    Bands bands;
    std::optional<Book> catchRates;
};
// The exceptional 10–70 hatch range is published separately, in a wide
// table. Reuse it in the same threshold lookup without guessing a curve.
inline bool ExtendLabor(Page& page) {
    if (page.tables.size()<7 || page.sheets[3].first!="各区域的工种评分组" ||
        !page.sheets[5].first.starts_with("孵化基础范围") ||
        page.sheets[6].first!="捕获与孵化的工种分数概率") return false;
    const auto& extra=page.tables[5];
    auto& combined=page.tables[6];
    if (extra.columns!=Line{"工种评分","世界 1","世界 2","世界 3","世界 4~7"}) return false;
    for (int k=1;k<5;++k) {
        int low=0,high=0;
        for (auto& row:extra.rows) if (!row[k].empty()) {
            int score=Integer(row[0]);
            if (score<=high) return false;
            if (!low) low=score;
            high=score;
        }
        if (!low) return false;
        Text label=std::to_string(low)+"~"+std::to_string(high)+" 分";
        for (auto& row:extra.rows) if (!row[k].empty()) combined.Append({label,row[0],row[k]});
    }
    return ParseScores(combined,page.bands) && page.bands.size()>=104;
}
inline int CardIndex(const Book& out,View name) {
    for (int i=0;i<9;++i) if (out.cards[i].name==name) return i;
    return -1;
}
inline const Rows* Lookup(const Sheets& all,View label) {
    for (auto& [key,rows]:all) if (key==label) return &rows;
    return nullptr;
}
template<class F>
inline bool Each(const Sheets& all,View name,const Line& header,int minimum,F accept) {
    auto* table=Lookup(all,name);
    if (!table || int(table->size())<=minimum || table->front()!=header) return false;
    for (std::size_t i=1;i<table->size();++i)
        if (table->at(i).size()!=header.size() || !accept(table->at(i))) return false;
    return true;
}
inline bool ParseCards(const Sheets& all,Book& out) {
    constexpr std::array<View,9> names{"普通的星结卡","奇特的星结卡","精美的星结卡","珍贵的星结卡","出众的星结卡",
        "闪耀的星结卡","卓然的星结卡","鎏光的星结卡","无瑕的星结卡"};
    if (!Each(all,"星结卡基础卡能力",{"星结卡","基础卡能力"},9,[&](const Line& r){
        const int power=Integer(r[1]);
        auto slot=std::find(names.begin(),names.end(),r[0]);
        if (slot==names.end() || power<1 || power>1000 || CardIndex(out,r[0])!=-1) return false;
        auto& card=out.cards[slot-names.begin()];
        card.name=r[0];card.power=power;
        return true;
    })) return false;
    std::set<std::array<int,3>> seen;
    if (!Each(all,"各地区与世界等级的卡能力加成",{"星结卡","地区","当前世界等级","卡能力加成"},126,[&](const Line& r){
        int c=CardIndex(out,r[0]),region=r[1]=="新芽山谷"?0:r[1]=="弗利斯"?1:-1;
        int world=Integer(r[2]),add=Integer(r[3]);
        if (c<0 || region<0 || world<1 || world>7 || add<0 || add>1000 || !seen.insert({c,region,world}).second) return false;
        out.cards[c].bonus[region][world-1]=add;
        return true;
    })) return false;
    seen.clear();
    if (!Each(all,"同档卡片连续失败修正",{"星结卡","奇波类型","当前世界等级","不修正的前几投","每次失败倍率","实际启用"},189,
        [&](const Line& r) {
        int c=CardIndex(out,r[0]),kind=Class(r[1]),world=Integer(r[2]),free=Integer(r[3]);
        double multiplier=Decimal(r[4]);
        if (c<0 || kind<0 || world<1 || world>7 || free<0 || (free>999 && !(free==9999 && r[5]=="否")) || multiplier<1 || multiplier>100 ||
            (r[5]!="是" && r[5]!="否") || !seen.insert({c,kind,world}).second) return false;
        out.cards[c].rules[kind][world-1]={free,multiplier,r[5]=="是"};
        return true;
    })) return false;
    return true;
}
inline bool ParseTargets(const Sheets& all,Book& out) {
    std::set<int> seen;
    if (!Each(all,"图志等级修正",{"图志等级","调查系数"},10,[&](const Line& r){
        int level=Integer(r[0]),amount=Integer(r[1]);
        if (level<1 || level>10 || amount<0 || amount>500 || !seen.insert(level).second) return false;
        out.survey[level-1]=amount;
        return true;
    })) return false;
    seen.clear();
    if (!Each(all,"连结力低于目标等级时的衰减",{"等级差","普通","精英","首领"},16,[&](const Line& r){
        int gap=Integer(r[0]);
        if (gap<1 || gap>16 || !seen.insert(gap).second) return false;
        for (int j=0;j<3;++j) {
            double factor=Decimal(r[1+j]);
            if (factor<0 || factor>1 || (gap>=std::array{16,11,9}[j] && factor>0)) return false;
            out.decay[gap-1][j]=factor;
        }
        return true;
    })) return false;
    seen.clear();
    std::map<std::pair<Text,Text>,int> known;
    if (!Each(all,"目标奇波参数",{"奇波","类别","体力系数","捕获系数","公示编号","剩余血量上限（%）"},200,[&](const Line& r){
        if (!r[4].starts_with("K") || r[0].empty()) return false;
        int id=Integer(View(r[4]).substr(1)),tier=Class(r[1]),hp=Integer(r[2]),factor=Integer(r[3]);
        int ceiling=r[5].empty()?0:Integer(r[5]);
        if (id<1 || id>999999 || tier<0 || !seen.insert(id).second || hp<0 || hp>100000 ||
            factor<0 || factor>1000000 || ceiling<0 || ceiling>100 || (ceiling && tier!=Boss)) return false;
        auto [at,added]=known.emplace(std::pair{r[0],r[1]},id);
        if (added) out.targets.emplace(id,Target{r[0],r[1],hp,factor,ceiling,tier,{id}});
        else {
            auto& prior=out.targets.at(at->second);
            if (prior.hp!=hp || prior.factor!=factor || prior.ceiling!=ceiling) return false;
            prior.numbers.push_back(id);
        }
        return true;
    })) return false;
    return out.targets.size()>=198;
}
inline bool ParseColors(const Sheets& all,Book& out) {
    auto* table=Lookup(all,"各分类异色与星彩赋予概率");
    if (!table || table->size()<4) return false;
    for (int i=0;i<3;++i) {
        Text type="奇波分类"+std::to_string(i+1);
        auto it=std::find_if(table->begin(),table->end(),[&](const Line& r){return r.size()==3 && r[0]==type;});
        if (it==table->end()) return false;
        for (int j=0;j<2;++j) {
            View pct=(*it)[1+j];
            if (!pct.ends_with('%')) return false;
            double v=Decimal(pct.substr(0,pct.size()-1));
            if (v<0 || v>100) return false;
            out.awards[i][j]=v;
        }
        if (std::abs(out.awards[i][0]+out.awards[i][1]-100)>0.00001) return false;
        auto* list=Lookup(all,type);
        if (!list || list->size()<=1) return false;
        for (auto& row:*list) for (auto& name:row) {
            if (name.empty() || name==type) continue;
            auto [pos,added]=out.colors.emplace(name,i);
            if (!added && pos->second!=i) return false;
        }
    }
    return out.colors.size()>=160;
}

// Nexon 2026-12-21, KR. This conditional estimate is never a report sample.
// The nominal card's own failed throws are the only ones that advance its row.
struct Conditions {
    int card{},zone{},world{1},exploration{1},meal{},level{1},hp100{5000},bond{1},research{1};
};
struct Estimate {
    int power{},challenge{};
    double base{},bondFactor{},first{};
    Pity rule{};
    enum State { Ready, Unknown, Blocked, Invalid } state{Invalid};
    double At(int attempt) const {
        if (state!=Ready || attempt<1 || attempt>999) return 0;
        if (!rule.enabled || rule.multiplier<=1 || first<=0 || first>=1 || attempt<=rule.free) return first;
        int boost=attempt-rule.free;
        if (boost*std::log(rule.multiplier)>=-std::log(first)) return 1;
        return std::min(1.,first*std::pow(rule.multiplier,boost));
    }
    double Across(int start,int end) const {
        if (start<1 || end>999 || end<start || state!=Ready) return 0;
        double missed=0;
        for (int roll=start;roll<=end;++roll) {
            double p=At(roll);
            if (p>=1) return 1;
            missed+=std::log1p(-p);
        }
        // Without a certain throw, rounding must not imply a guarantee.
        return std::min(-std::expm1(missed),std::nextafter(1.,0.));
    }
};
inline Estimate Calculate(const Book& book,const Target& target,const Conditions& v) {
    Estimate r;
    if (v.card<0 || v.card>=9 || v.zone<0 || v.zone>1 || v.world<1 || v.world>7 ||
        v.exploration<1 || v.exploration>10 || v.meal<0 || v.meal>1 || v.level<1 || v.level>200 ||
        v.hp100<0 || v.hp100>10000 || v.bond<0 || v.research<1 || v.research>10 ||
        target.tier<0 || target.tier>2) return r;
    if (target.tier==Boss && !target.ceiling) {
        r.state=Estimate::Unknown;
        return r;
    }
    if (target.ceiling && v.hp100>target.ceiling*100) {
        r.state=Estimate::Blocked;
        return r;
    }
    const auto& card=book.cards[v.card];
    const int x=card.power+card.bonus[v.zone][v.world-1]+(v.exploration>=8?3:0)+(v.meal?5:0);
    if (x<=0) return r;
    int level=v.level;
    const int y=level+int(std::int64_t(v.hp100)*target.hp/1000000)-book.survey[v.research-1]+1;
    r.power=x;r.challenge=y;
    constexpr double floor=.005;
    if (x>y) r.base=std::max(floor,1.-(y+level)/(2.*x));
    else if (x>=level) r.base=floor+(x-level)*double(x-level)/(2.*x*(y-level)+1.);
    else r.base=floor*(1.-y/310.);
    const int gap=level-v.bond;
    if (gap<=0) r.bondFactor=std::min(1.2,double(v.bond)/level);
    else if (gap<=16) r.bondFactor=book.decay[gap-1][target.tier];
    r.first=std::clamp(r.base*(target.factor/10000.)*r.bondFactor,0.,1.);
    r.rule=card.rules[target.tier][v.world-1];
    r.state=Estimate::Ready;
    return r;
}
} // namespace kibo::web::odds
