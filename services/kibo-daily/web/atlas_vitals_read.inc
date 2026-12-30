// The Japanese calculator publishes a data object inside a versioned
// static asset. Read the numeric object as JSON, never run or serve code.
namespace assessment {
using dexdata::Require;
using dexdata::Rows;
using dexdata::Word;
using dexdata::Num;

inline Text Asset(View html) {
    constexpr View prefix=R"az(\"script-0\",{\"src\":\"/_next/static/chunks/)az";
    if (html.find("<html lang=\"ja\"")==View::npos || html.find("キボ理解度（個体値）計算")==View::npos ||
        html.find("早見表</h3>")==View::npos || html.find("</html>")==View::npos) return {};
    auto pos=html.rfind(prefix);
    if (pos==View::npos) return {};
    auto tail=html.substr(pos+prefix.size());
    auto end=tail.find(".js\\\"");
    if (end<6 || end>64) return {};
    auto code=tail.substr(0,end);
    if (code.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")!=View::npos) return {};
    auto file="/_next/static/chunks/"+Text(code)+".js";
    if (html.find("<script src=\""+file+"\"")==View::npos) return {};
    return "https://azupuro.com"+file;
}
inline int PetKey(const Json& value) {
    int n=dexdata::Id(Word(value));
    Require(n>=500000 && n<=599999);
    return n;
}
inline std::shared_ptr<vitals::Data> Decode(Json raw) try {
    using namespace vitals;
    auto d=std::make_shared<Data>();
    dexdata::Keep(raw,{"_version","_extracted_at","attrs","letters","talent","hobby","growth","kibos","noTemplate"});
    d->revision=Word(raw.at("_version"));d->stamp=Word(raw.at("_extracted_at"));
    Require(d->revision.starts_with("v") && d->revision.size()<=24 &&
        d->revision.substr(1).find_first_not_of("0123456789.")==Text::npos);
    auto date=d->stamp;
    Require(date.size()==10 && date[4]=='-' && date[7]=='-');
    date.erase(7,1);date.erase(4,1);
    Require(ValidDay(Number(date)));
    auto& attrs=Rows(raw.at("attrs"),Stats,Stats);
    auto& letters=Rows(raw.at("letters"),Ranks,Ranks);
    for (int k=0;k<Ranks;++k) Require(Word(letters[k])==grades[k]);
    for (auto key:{"talent","growth","hobby"}) {
        auto& vals=raw.at(key);
        Require(vals.is_object() && vals.size()==(View(key)=="growth"?Stats:Trainable));
    }
    for (int i=0;i<Stats;++i) {
        auto id=std::to_string(keys[i]);
        auto& attr=attrs[i];
        dexdata::Keep(attr,{"id","divisor","ratio","trainable"});
        bool ratio=i==Critical || i==Stats-1;
        Require(Word(attr.at("id"))==id && Num(attr.at("divisor"))==(ratio?1:10000) &&
                attr.at("ratio")==ratio && attr.at("trainable")==(i<Trainable));
        auto& nums=Rows(raw.at("growth").at(id),100,240);
        if (!i) d->curve.resize(nums.size());
        Require(nums.size()==d->curve.size());
        int prev=0;
        for (std::size_t level=0;level<nums.size();++level) {
            int n=Num(nums.at(level),1,ratio?1:100000);
            Require(n>=prev);
            d->curve[level][i]=n;prev=n;
        }
        if (i==Stats-1) break;
        Require(Num(raw.at("hobby").at(id))==(ratio?0:100));
        auto& rates=Rows(raw.at("talent").at(id),Ranks,Ranks);
        prev=-1;
        for (int k=0;k<Ranks;++k) {
            int n=Num(rates[k],ratio?0:1,ratio?20000:500);
            Require(n>prev);
            d->rates[i][k]=n;prev=n;
        }
    }
    for (auto& r:Rows(raw.at("kibos"),180,1500)) {
        dexdata::Keep(r,{"id","label","base"});
        int id=PetKey(r.at("id"));
        Record x;
        x.name=Word(r.at("label"));
        auto& stats=r.at("base");
        Require(stats.is_object() && stats.size()==Stats);
        for (int i=0;i<Stats;++i)
            x.base[i]=Num(stats.at(std::to_string(keys[i])),i==Critical?0:1,100000);
        Require(d->units.emplace(id,std::move(x)).second);
    }
    for (auto& r:Rows(raw.at("noTemplate"),0,400)) {
        int id=PetKey(r);
        Require(!d->units.contains(id) && d->pending.insert(id).second);
    }
    d->snapshot=raw.dump();
    return d;
} catch (const dexdata::Mismatch&) {return {};}
  catch (const Json::exception&) {return {};}
// Confirm both the selector and the rendered reference table before accepting
// a new formula revision. Never join an old asset to a changed page.
inline bool Proof(const vitals::Data& d,View page) {
    auto choices=Between(page,"<select>","</select>");
    View scan=choices;
    std::set<int> found;
    int active=0;
    while (scan.find("<option")!=View::npos) {
        auto part=Block(scan,"<option","</option>");
        int n=Number(Between(part,"value=\"","\""));
        if (!n || !d.units.contains(n) || !found.insert(n).second) return false;
        if (part.find("selected=")!=View::npos) {
            if (active) return false;
            active=n;
        }
    }
    if (!active || found.size()!=d.units.size()) return false;
    auto sample=Between(page,"早見表</h3>","</table>");
    int level=Number(Between(sample," Lv<!-- -->","<!-- -->"));
    if (level<1 || level>int(d.curve.size())) return false;
    scan=sample;
    for (int i=0;i<vitals::Trainable;++i) {
        auto values=vitals::Values(d.units.at(active).base,d.curve[level-1],d.rates,i);
        for (int expected:values) {
            constexpr View start="<td class=\"num\">";
            auto pos=scan.find(start);
            if (pos==View::npos) return false;
            scan.remove_prefix(pos+start.size());
            auto end=scan.find("</td>");
            if (end==View::npos || end>40) return false;
            auto cell=Text(scan.substr(0,end));
            std::erase(cell,',');
            if (cell!=vitals::Print(expected,i==vitals::Critical)) return false;
            scan.remove_prefix(end+5);
        }
    }
    return scan.find("<td class=\"num\">")==View::npos;
}
inline Text Extract(View html,View source) {
    if (Asset(html).empty() || source.size()>1024*1024) return {};
    constexpr View open="JSON.parse('";
    for (int i=0;i<40;++i) {
        auto pos=source.find(open);
        if (pos==View::npos) break;
        source.remove_prefix(pos+open.size());
        auto end=source.find("')");
        if (end==View::npos) return {};
        auto item=source.substr(0,end);
        source.remove_prefix(end+2);
        if (!item.starts_with("{") || item.find("\"kibos\"")==View::npos ||
            item.find("\"noTemplate\"")==View::npos || item.size()>500000) continue;
        try {
            auto d=Decode(Json::parse(item));
            if (d && Proof(*d,html)) return d->snapshot;
        } catch (...) {return {};}
    }
    return {};
}
inline Note Summary(const vitals::Data& d) {
    Note n;n.title="キボ理解度（個体値）計算";
    n.fields={{"version",d.revision},{"date",d.stamp},{"levels",std::to_string(d.curve.size())},
        {"kibo",std::to_string(d.units.size())},{"missing",std::to_string(d.pending.size())}};
    return n;
}
inline bool Read(const Feed& f,View data,Edition& out) {
    if (data.size()>500000) return false;
    auto d=Decode(Json::parse(data));
    if (!d || d->snapshot!=data || !Add(f,out,Address(f),Summary(*d))) return false;
    out.assessment=std::move(d);
    return true;
}
} // namespace assessment
