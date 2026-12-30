inline bool EggShape(const Guide& g) {
    static constexpr std::size_t widths[]{5,4,5,4,4,6,4,6};
    if (g.sheets.size()!=std::size(widths)) return false;
    for (std::size_t i=0;i<std::size(widths);++i)
        if (g.sheets[i].columns.size()!=widths[i] || g.sheets[i].rows.empty()) return false;
    auto rows=[&](int k)->const auto& {return g.sheets[k].rows;};
    auto axis=[](View s){return (s=="0" || Number(s)>0) && Number(s)<=20480;};
    std::set<Text> worlds,places,stations;
    for (auto& w:rows(0)) {
        auto& key=w[0];
        if (!Number(key) || Number(key)>9999999 || !worlds.insert(key).second || Number(w[3])<1000 || Number(w[3])>500000) return false;
        std::set<Text> landmarks;
        for (auto& r:rows(1)) if (r[0]==key) {
            if (!axis(r[2]) || !axis(r[3])) return false;
            if (!landmarks.insert(r[1]).second || landmarks.size()>32) return false;
        }
        if (!landmarks.contains(w[4])) return false;
        int n=0,parts=0,progress=0;
        for (auto& r:rows(2)) if (r[0]==key) {
            if (!axis(r[2]) || !axis(r[3]) || !Number(r[1]) || Number(r[1])>99999999 || (!Number(r[4]) && r[4]!="0") || !places.insert(r[1]).second) return false;
            ++n;
        }
        for (auto& r:rows(3)) if (r[0]==key) {
            if (Number(r[1])!=progress+1 || Number(r[2])<=progress || !landmarks.contains(r[3])) return false;
            progress=Number(r[2]);++parts;
        }
        if (n!=progress || parts<1 || parts>20 || Number(w[2])<1 || Number(w[2])>n ||
            n<(key=="100000"?51:key=="101000"?47:1) || n>140) return false;
        std::map<int,std::set<Text>> labels;
        std::map<int,int> odds;
        for (auto& r:rows(4)) if (r[0]==key) {
            auto lv=Number(r[1]),rate=Number(r[3]);
            if (!lv || lv>15 || (!rate && r[3]!="0") || rate>10000 || !labels[lv].insert(r[2]).second) return false;
            odds[lv]+=rate;
        }
        if (odds.size()<7) return false;
        for (int lv=1;lv<=int(odds.size());++lv)
            if (!odds.contains(lv) || std::abs(odds.at(lv)-10000)>5 || labels[lv].size()<2) return false;
        for (auto& r:rows(5)) if (r[0]==key) {
            if (!Number(r[1]) || !axis(r[3]) || !axis(r[4]) || Number(r[1])>99999999 || places.contains(r[1]) || !stations.insert(r[1]).second) return false;
        }
    }
    for (int i=1;i<=5;++i) for (auto& row:rows(i)) if (!worlds.contains(row[0])) return false;
    std::set<Text> eggs,construction;
    for (auto& r:rows(6)) {
        if (!stations.contains(r[0]) || !Number(r[3]) || Number(r[3])>10000000) return false;
        if (r[1]=="タマゴ") eggs.insert(r[0]);
        else if (r[1]=="建設") construction.insert(r[0]);
        else if (r[1]!="上限" && r[1]!="生産") return false;
    }
    if (eggs!=stations || construction!=stations) return false;
    for (auto& r:rows(7)) {
        if (!Number(r[2]) && r[2]!="0") return false;
        if (r[4]=="選択") {if (r[3]!="0" || r[5]!="0") return false;}
        else if (!One(r[4],{"週","月","通算"}) || !Number(r[3]) || !Number(r[5])) return false;
    }
    return worlds.contains("100000") && worlds.contains("101000") && stations.size()>=6 && rows(7).size()>=24;
}
// Numeric route facts from the public egg map. The payload is decoded as
// JSON, never run as JavaScript. Ignore unrelated scripts and article text.
inline Json FlightProps(View raw,View marker) {
    Text fragments;
    constexpr View prefix="self.__next_f.push(";
    while (true) {
        auto start=raw.find(prefix);
        if (start==raw.npos) break;
        raw.remove_prefix(start+prefix.size());
        auto end=raw.find(")</script>");
        if (end==raw.npos || end>2000000) break;
        auto piece=raw.substr(0,end);
        raw.remove_prefix(end+1);
        if (!piece.starts_with("[1,\"")) continue;
        auto payload=Json::parse(piece,nullptr,false);
        if (!payload.is_array() || payload.size()!=2 || !payload[1].is_string()) continue;
        fragments+=payload.at(1).get_ref<const Text&>();
    }
    auto start=fragments.find(marker);
    if (start==Text::npos) return {};
    int depth=0;
    bool quoted=false;
    for (auto i=start;i<fragments.size();++i) {
        char c=fragments[i];
        if (quoted && c=='\\') {++i;continue;}
        if (c=='"') {quoted=!quoted;continue;}
        if (quoted) continue;
        if (c=='{' || c=='[') {if (++depth>24) return {};}
        if ((c=='}' || c==']') && !--depth) return Json::parse(View(fragments).substr(start,i-start+1),nullptr,false);
    }
    return {};
}
inline std::vector<Text> Counts(View source) {
    std::vector<Text> numbers;
    while (!source.empty() && numbers.size()<14) {
        auto n=source.find_first_of("0123456789");
        if (n==View::npos) break;
        source.remove_prefix(n);
        auto end=source.find_first_not_of("0123456789,");
        auto s=Text(source.substr(0,end));std::erase(s,',');
        numbers.push_back(s);
        if (end==View::npos) break;
        source.remove_prefix(end);
    }
    return numbers;
}
inline Guide WalkData(View raw,const Text& title) try {
    auto source=FlightProps(raw,"{\"routes\":[{\"area\":");
    if (!source.is_object()) return {};
    auto& routes=source.at("routes");
    if (!routes.is_array() || routes.size()<2 || routes.size()>8) return {};
    Guide g{title,{}};
    Sheet regions{"回収エリア",{"ID","エリア","出現数","m/px × 100000","出発地"},{}};
    Sheet warps{"転送地点",{"エリア","地点","X × 10","Y × 10"},{}};
    Sheet stops{"候補地点",{"エリア","地点 ID","X × 10","Y × 10","高さ × 10"},{}};
    Sheet sections{"区間",{"エリア","起点","終点","最寄り"},{}};
    Sheet pools{"出現割合",{"エリア","世界 Lv.","タマゴ","% × 100"},{}};
    Sheet stations{"餌やり場",{"エリア","ID","地域","X × 10","Y × 10","特性"},{}};
    Sheet products{"建設と生産",{"ID","項目","対象","数量 × 100"},{}};
    Sheet exchange{"交換",{"分類","タマゴ","Lv.","価格","期間","上限"},{}};
    auto text=[](const Json& e,View key){return e.at(key).get<Text>();};
    auto num=[](const Json& obj,View key,int mul=1) {
        auto& v=obj.at(key);
        if (!v.is_number()) return Text{};
        auto n=v.get<double>()*mul;
        return n>=0 && n<=999999999 ? std::to_string(std::llround(n)):Text{};
    };
    for (auto& route:routes) {
        auto id=num(route,"area");
        regions.rows.push_back({id,text(route,"label"),num(route,"filled"),num(route,"mpp",100000),text(route,"start")});
        for (auto& w:route.at("warps")) warps.rows.push_back({id,text(w,"n"),num(w,"x",10),num(w,"y",10)});
        for (auto& w:route.at("stops")) stops.rows.push_back({id,num(w,"id"),num(w,"x",10),num(w,"y",10),num(w,"h",10)});
        for (auto& w:route.at("groups")) {
            auto first=num(w,"a"),last=num(w,"b");
            if (first.empty() || last.empty()) return {};
            sections.rows.push_back({id,std::to_string(Number(first)+1),std::to_string(Number(last)+1),text(w,"n")});
        }
        int level=0;
        for (auto& group:route.at("odds")) {
            auto d=std::to_string(++level);
            for (auto& row:group) pools.rows.push_back({id,d,text(row,"n"),num(row,"r",100)});
        }
        for (auto& w:route.at("feeds")) {
            auto key=num(w,"id");
            stations.rows.push_back({id,key,text(w,"n"),num(w,"x",10),num(w,"y",10),text(w,"trait")});
            for (auto& item:w.at("eggs")) products.rows.push_back({key,"タマゴ",text(item,"n"),num(item,"day",100)});
            for (auto& item:w.at("mat")) {
                auto s=item.get<Text>();auto i=s.find("×");if(i==s.npos) return {};
                products.rows.push_back({key,"建設",s.substr(0,i),s.substr(i+2)+"00"});
            }
            for (auto& item:w.at("more")) {
                auto s=item.get<Text>();auto i=s.find("の産出量+");auto limit=s.find("保管上限+")!=Text::npos;
                auto counts=Counts(s);
                if ((i==s.npos && !limit) || counts.empty()) return {};
                products.rows.push_back({key,limit?"上限":"生産",limit?"保管枠":s.substr(0,i),counts.back()+"00"});
            }
        }
    }
    for (auto& group:source.at("others")) for (auto& item:group.at("eggs")) {
        auto name=text(item,"n"),desc=text(item,"d");
        auto numbers=Counts(desc);
        if (desc.find("選択")!=desc.npos) {
            if (text(group,"t").find("天道の余塵")==Text::npos) return {};
            exchange.rows.push_back({"天道の余塵",name,"0","0","選択","0"});continue;
        }
        auto price=desc.find("輝くコイン")!=desc.npos?"輝くコイン":
                   desc.find("精巧な貝殻")!=desc.npos?"精巧な貝殻":
                   desc.find("晶鍵石の欠片")!=desc.npos?"晶鍵石の欠片":"";
        if (!*price) return {};
        bool gated=desc.find("レベル")!=desc.npos;
        std::size_t first=gated?2:1;
        if (numbers.size()<=first || (numbers.size()-first)%2) return {};
        for (auto i=first;i+1<numbers.size();i+=2) {
            auto at=desc.find("（");if(at==desc.npos) return {};
            desc.erase(0,at+View("（").size());
            auto period=desc.starts_with("週")?"週":desc.starts_with("月")?"月":desc.starts_with("通算")?"通算":"";
            exchange.rows.push_back({price,name,gated?numbers.front():"0",numbers[i],period,numbers[i+1]});
        }
    }
    g.sheets={std::move(regions),std::move(warps),std::move(stops),std::move(sections),
              std::move(pools),std::move(stations),std::move(products),std::move(exchange)};
    if (!Validate(g) || !EggShape(g)) return {};
    return g;
} catch (const Json::exception&) {return {};}
