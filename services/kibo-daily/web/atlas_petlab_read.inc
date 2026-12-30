// Only structured reference values and names enter this cache. Do not keep
// page scripts, share strings, article text, image paths or client state.
namespace dexdata {
using namespace petlab;
struct Mismatch {};
inline void Require(bool ok) { if (!ok) throw Mismatch{}; }
inline void Keep(Json& row,std::initializer_list<View> keys) {
    Require(row.is_object());
    for (auto it=row.begin();it!=row.end();) {
        if (std::find(keys.begin(),keys.end(),it.key())==keys.end()) it=row.erase(it);
        else ++it;
    }
    Require(row.size()==keys.size());
}
inline Json& Rows(Json& node,std::size_t low,std::size_t high) {
    Require(node.is_array() && node.size()>=low && node.size()<=high);
    return node;
}
inline auto Table(Json& node,std::size_t low,std::size_t high) {
    Require(node.is_object() && node.size()>=low && node.size()<=high);
    return node.items();
}
inline int Id(View number) {
    int id=Number(number);
    Require((id>0 || number=="0") && std::to_string(id)==number);
    return id;
}
inline int Num(const Json& value,int low=0,int high=999999999) {
    Require(value.is_number_integer() && value>=low && value<=high);
    return value.get<int>();
}
inline int Optional(const Json& value) { return value.is_null()?0:Num(value,1); }
inline double Decimal(const Json& value) {
    Require(value.is_number() && value>=0 && value<=100);
    return value.get<double>();
}
inline Text Word(const Json& value,bool empty=false) {
    auto& s=value.get_ref<const Text&>();
    Require((empty || !s.empty()) && Plain(s,192));
    return s;
}
inline Ids Numbers(Json& node,std::size_t low=0,std::size_t high=64) {
    Ids ids;
    for (auto& id:Rows(node,low,high)) ids.push_back(Num(id));
    return ids;
}
inline Pairs Tuples(Json& node,bool weight=false) {
    Pairs list;
    for (auto& line:Rows(node,weight?1:0,100)) {
        Rows(line,2,2);
        list.emplace_back(Num(line.at(0)),Num(line.at(1),weight?0:-99999999));
    }
    return list;
}
inline Bill Costs(Json& node) {
    Bill result;
    for (auto& row:Rows(node,0,32)) {
        Keep(row,{"kind","id","count"});
        int kind=Num(row.at("kind"));
        Require(kind==3 || kind==10);
        result[{kind,Num(row.at("id"),1)}]+=Num(row.at("count"),1);
    }
    return result;
}
inline void Pets(Source& out,Json& input,bool breed) {
    auto& rows=Rows(input,216,1200);
    for (auto& r:rows) {
        int id=Num(r.at("id"),100000,999999);
        auto [entry,ok]=out.pets.try_emplace(id);
        Require(ok);
        auto& pet=entry->second;
        pet.name=Word(r.at("name"));
        pet.slug=Word(r.at("slug"));
        pet.id=id;
        pet.rarity=Num(r.at("rarity"),1,20);
        pet.stage=Num(r.at("stage"),1,20);
        Require(out.slugs.emplace(pet.slug,id).second);
    }
    for (auto& r:rows) {
        auto& pet=out.pets.at(Num(r.at("id")));
        if (!breed) {
            Keep(r,{"name","id","slug","rarity","stage","gradeGroup","trainRarity","starsoulTpl",
                    "starsoulItem","recAttrs","evolve","growth","base","tplVals"});
            pet.group=Word(r.at("gradeGroup"));
            pet.rarityForTraining=Num(r.at("trainRarity"),1,20);
            pet.soul=Num(r.at("starsoulTpl"),1);
            pet.bond=Num(r.at("starsoulItem"),1);
            pet.attrs=Numbers(r.at("recAttrs"));
            pet.growth=Tuples(r.at("growth"));
            pet.base=Tuples(r.at("base"));
            pet.templateValues=Tuples(r.at("tplVals"));
            auto& evo=r.at("evolve");
            if (!evo.is_null()) {
                Keep(evo,{"toSlug","level","cost"});
                pet.next=out.slugs.at(Word(evo.at("toSlug")));
                pet.level=Num(evo.at("level"),1,240);
                pet.costs=Costs(evo.at("cost"));
                Require(pet.next!=pet.id);
            }
        } else {
            Keep(r,{"name","id","slug","rarity","stage","talentDna","specialDna","recDna","starName","starColors",
                    "dnaDrops","home","eggIds","auraEggIds"});
            pet.innate=Numbers(r.at("talentDna"));
            pet.extra=Numbers(r.at("specialDna"));
            pet.recommended=Numbers(r.at("recDna"));
            pet.star=Word(r.at("starName"),true);
            pet.colors=Num(r.at("starColors"));
            for (auto& d:Rows(r.at("dnaDrops"),0,120)) {
                Keep(d,{"rarity","mod","weight","pool"});
                pet.drops.push_back({Num(d.at("rarity")),Num(d.at("mod")),Num(d.at("weight")),Num(d.at("pool"))});
            }
            auto& home=r.at("home");
            Keep(home,{"size","laborTypes","talentGroups"});
            pet.size=Word(home.at("size"),true);
            pet.work=Numbers(home.at("laborTypes"));
            for (auto& a:Rows(home.at("talentGroups"),0,30)) {
                Keep(a,{"group","min_level","max_level"});
                int from=Num(a.at("min_level"));
                pet.home.push_back({Num(a.at("group"),1),from,Num(a.at("max_level"),from)});
            }
            pet.eggs=Numbers(r.at("eggIds"));
            pet.aura=Numbers(r.at("auraEggIds"));
        }
    }
}
inline void Growth(Source& out,Json& x) {
    Keep(x,{"kibo","lang","digest","attributes","items","currencies","levels","grades","starsoul",
            "talent","train","trainCost","levelPressure"});
    for (auto [id,a]:Table(x.at("attributes"),100,1200)) {
        Keep(a,{"name","unit"});
        auto unit=Word(a.at("unit"));
        Require(unit=="per10000" || unit=="flat");
        out.attribute[Id(id)]=Word(a.at("name"));
        out.percent[Id(id)]=unit=="per10000";
    }
    for (auto [id,t]:Table(x.at("items"),100,1200)) out.item[Id(id)]=Word(t);
    for (auto [id,t]:Table(x.at("currencies"),1,60)) out.coin[Id(id)]=Word(t);
    std::int64_t total=0;
    for (auto& v:Rows(x.at("levels"),100,240)) {
        Keep(v,{"level","exp_to_next","exp_total","min_player_level"});
        Require(Num(v.at("level"))==int(out.levels.size())+1);
        int next=Num(v.at("exp_to_next")),xp=Num(v.at("exp_total")),gate=Num(v.at("min_player_level"),0,500);
        Require(total==xp && (out.levels.empty() || (out.levels.back()[0]>0 && out.levels.back()[2]<=gate)));
        out.levels.push_back({next,xp,gate});
        total+=next;
    }
    Require(!out.levels.back()[0]);
    for (auto [id,list]:Table(x.at("grades"),36,250)) {
        Require(Plain(id,24) && !id.empty());
        auto& bands=out.bands[id];
        for (auto& a:Rows(list,9,9)) {
            Keep(a,{"min","max","name","param"});
            int lo=Num(a.at("min")),hi=Num(a.at("max"),lo);
            // Keep source overlaps or gaps visible. Never fill an interval by interpolation.
            bands.push_back({lo,hi,Decimal(a.at("param")),Word(a.at("name"),true)});
        }
    }
    for (auto [id,list]:Table(x.at("starsoul"),6,160)) {
        auto& tree=out.trees[Id(id)];
        std::set<std::pair<int,int>> nodes;
        for (auto& r:Rows(list,21,120)) {
            Keep(r,{"group","node","type","ulv","cost","kItem","attrs","tot","skTot"});
            auto& a=tree.emplace_back();
            a.group=Num(r.at("group"),1,120);
            a.node=Num(r.at("node"),1,120);
            Require(nodes.emplace(a.group,a.node).second);
            a.kind=Num(r.at("type"),1,10);
            a.level=Num(r.at("ulv"),0,int(out.levels.size()));
            a.bond=Num(r.at("kItem"));
            a.prices=Costs(r.at("cost"));
            a.extra=Tuples(r.at("attrs"));
            a.total=Tuples(r.at("tot"));
            a.skills=Num(r.at("skTot"));
        }
    }
    for (auto& t:Rows(x.at("talent"),6,30)) {
        Keep(t,{"attr","levels"});
        auto& trait=out.talent.emplace_back();
        trait.attr=Num(t.at("attr"),1);
        for (auto& r:Rows(t.at("levels"),9,30)) {
            Keep(r,{"level","value","value_b","duel_value","duel_value_b","exp_to_next"});
            Require(Num(r.at("level"))==int(trait.tiers.size())+1);
            trait.tiers.push_back({Num(r.at("value")),Num(r.at("value_b")),Num(r.at("duel_value")),
                                   Num(r.at("duel_value_b")),Num(r.at("exp_to_next"))});
        }
    }
    for (auto [id,list]:Table(x.at("train"),9,32)) {
        auto& steps=out.training[Id(id)];
        for (auto& r:Rows(list,8,30)) {
            Keep(r,{"step","weights"});
            Require(Num(r.at("step"))==int(steps.size())+1);
            steps.push_back(Numbers(r.at("weights"),9,9));
        }
    }
    for (auto& r:Rows(x.at("trainCost"),9,32)) {
        Keep(r,{"id","recommended","not_recommended"});
        auto [i,ok]=out.trainingCost.try_emplace(Num(r.at("id"),1));
        Require(ok);
        i->second={Costs(r.at("recommended")),Costs(r.at("not_recommended"))};
    }
    for (auto& r:Rows(x.at("levelPressure"),25,150)) {
        Keep(r,{"n","value","break_value"});
        Require(Num(r.at("n"))==int(out.pressure.size())+1);
        out.pressure.emplace_back(Decimal(r.at("value")),Decimal(r.at("break_value")));
    }
    for (auto& [id,p]:out.pets) {
        Require(out.trainingCost.contains(p.rarityForTraining) && out.training.contains(p.rarityForTraining) &&
                out.trees.contains(p.soul) && out.bands.contains(p.group));
        auto* cur=&p;
        std::set<int> seen;
        while (cur->next) {
            Require(seen.insert(cur->id).second && cur->level<=int(out.levels.size()));
            cur=&out.pets.at(cur->next);
        }
    }
}
// Ancillary facts are printed as rows next to the data block. Extract the
// short labels and numeric fields without storing card descriptions or markup.
inline Json Reference(View body,const Json& dna) {
    Json book={{"links",Json::array()},{"basis",Json::array()},{"affixes",Json::array()},
               {"world",Json::array()},{"size",Json::array()},{"appearance",Json::array()}};
    auto numbers=[](View v) {
        Ids out;
        while (true) {
            auto i=v.find_first_of("0123456789");
            if (i==View::npos) return out;
            v.remove_prefix(i);
            auto n=v.find_first_not_of("0123456789");
            out.push_back(Id(v.substr(0,n)));
            if (n==View::npos) return out;
            v.remove_prefix(n);
        }
    };
    auto part=[](View row,View begin,View close) {
        auto s=Between(row,begin,close);
        auto end=s.find('>');
        return end==Text::npos?Text{}:Text(Trim(TextOnly(View(s).substr(end+1))));
    };
    View scan=body;
    constexpr View open="<div class=\"data-row-card\">";
    while (auto i=scan.find(open)+1) {
        scan.remove_prefix(i-1+open.size());
        View card=scan.substr(0,scan.find("</div></div>"));
        auto meta=Between(card,"<span class=\"meta-text\">","</span>");
        auto head=part(card,"<strong","</strong>");
        auto sub=Between(card,"<div class=\"data-row-sub\">","<span class=\"inline-stat");
        if (card.find("data-row-kv")!=View::npos) {
            auto origin=Between(card,"<strong","</strong>");
            auto pos=origin.find('>');
            if (pos==Text::npos) continue;
            auto label=View(origin).substr(pos+1);
            auto adjustment=Between(card,"<b>","</b>");
            if (adjustment.empty() || meta.empty()) continue;
            book["basis"].push_back({Text(Trim(label.substr(0,label.find('<')))),meta,
                                     part(card,"<b class=","</b>"),Id(adjustment)});
        } else if (!sub.empty() && sub.find(" + ")!=Text::npos) {
            Ids pattern;
            View text=sub;
            while (true) {
                auto at=text.find(" + ");
                View unit=text.substr(0,at);
                int key=0;
                for (auto [k,v]:dna.items()) if (unit.find(Word(v))!=View::npos) {
                    Require(!key);key=Id(k);
                }
                Require(key!=0);
                pattern.push_back(key);
                if (at==View::npos) break;
                text.remove_prefix(at+3);
            }
            std::vector<Text> stats;
            View line=card;
            while (auto n=line.find("<span class=\"inline-stat")+1) {
                line.remove_prefix(n);
                auto pos=line.find('>');
                Require(pos!=View::npos);
                line.remove_prefix(pos+1);
                stats.emplace_back(Trim(line.substr(0,line.find('<'))));
            }
            book["links"].push_back({pattern,stats});
        } else if (meta.starts_with("Lv.") && card.find("data-row-sub")!=View::npos) {
            auto levels=numbers(meta);
            auto info=numbers(card.substr(card.find("data-row-sub")));
            Require(levels.size()==2 && info.size()>=2);
            book["world"].push_back({head,levels[0],levels[1],info[0],info[1]});
        } else if (meta.find(" · ")!=Text::npos && !head.empty()) {
            auto digits=numbers(meta);
            auto type=meta.find(" · ");
            if (!digits.empty()) book["affixes"].push_back({head,meta.substr(0,type),digits.back()});
        }
    }
    constexpr View pill="<span class=\"cov-pill\">";
    while (auto i=body.find(pill)+1) {
        body.remove_prefix(i-1+pill.size());
        auto fact=body.substr(0,body.find("</span>"));
        auto pos=fact.rfind(": ");
        if (pos!=View::npos && fact.ends_with("%"))
            book["size"].push_back({Text(fact.substr(0,pos)),Id(fact.substr(pos+2,fact.size()-pos-3))});
        else book["appearance"].push_back(Text(fact));
    }
    return book;
}
inline void LoadReference(Source& s,Json& x) {
    Keep(x,{"links","basis","affixes","world","size","appearance"});
    for (auto& row:Rows(x.at("links"),8,60)) {
        Rows(row,2,2);
        auto& chain=s.chains.emplace_back();
        chain.first=Numbers(row.at(0),2,6);
        for (int i:chain.first) Require(s.dnaType.contains(i));
        for (auto& t:Rows(row.at(1),1,10)) chain.second.push_back(Word(t));
    }
    for (auto& row:Rows(x.at("basis"),6,60)) {
        Rows(row,4,4);
        s.inherit.push_back({Word(row.at(0)),Word(row.at(1)),Word(row.at(2)),Num(row.at(3))});
    }
    for (auto& row:Rows(x.at("affixes"),12,120)) {
        Rows(row,3,3);
        s.affixes.push_back({Word(row.at(0)),Word(row.at(1)),Num(row.at(2),1,99)});
    }
    for (auto& row:Rows(x.at("world"),13,160)) {
        Rows(row,5,5);
        int first=Num(row.at(1),1,240);
        s.worlds.push_back({Word(row.at(0)),first,Num(row.at(2),first,240),Num(row.at(3),1,99),Num(row.at(4),1)});
    }
    for (auto& row:Rows(x.at("size"),5,60)) {
        Rows(row,2,2);
        s.sizes.emplace_back(Word(row.at(0)),Num(row.at(1),1,2000));
    }
    for (auto& t:Rows(x.at("appearance"),11,180)) s.appearance.push_back(Word(t));
}
inline void Breeding(Source& s,Json& x) {
    Keep(x,{"kibo","lang","digest","elements","dnaTypes","dna","eggs","eggRules","eggProbs",
            "poolCounts","homeLaborByType","homeTalentsByGroup","reference"});
    for (auto [id,t]:Table(x.at("dnaTypes"),5,40)) s.dnaType[Id(id)]=Word(t);
    for (auto [id,t]:Table(x.at("elements"),9,40)) s.element[Id(id)]=Word(t);
    for (auto& r:Rows(x.at("dna"),218,1500)) {
        Keep(r,{"id","name","kind","type","rarity","score","element","evolvesTo","attrs","fruits"});
        auto [at,ok]=s.factors.try_emplace(Num(r.at("id"),1));
        Require(ok);
        auto& v=at->second;
        v.name=Word(r.at("name"));
        auto kind=Word(r.at("kind"));
        Require(kind=="talent" || kind=="general");
        v.kind=kind=="talent"?1:2;
        v.type=Num(r.at("type"),1);
        v.rarity=Num(r.at("rarity"),1,20);
        v.score=Num(r.at("score"),-100000,100000);
        v.element=Optional(r.at("element"));
        v.upgrade=Optional(r.at("evolvesTo"));
        Require(s.dnaType.contains(v.type) && (!v.element || s.element.contains(v.element)));
        for (auto& a:Rows(r.at("attrs"),0,60)) {
            Keep(a,{"name","val","ratio"});
            v.stats.push_back({Word(a.at("name")),{Num(a.at("val"),-99999999),a.at("ratio").get<bool>()}});
        }
        for (auto& f:Rows(r.at("fruits"),0,12)) v.fruit.push_back(Word(f));
    }
    for (auto& [id,d]:s.factors) if (d.upgrade) Require(id!=d.upgrade && s.factors.contains(d.upgrade));
    for (auto [id,row]:Table(x.at("poolCounts"),3,200)) {
        Keep(row,{"total","active","talent","general","zero"});
        int total=Num(row.at("total"),0,100000);
        auto& v=s.pools[Id(id)];
        v={Num(row.at("talent")),Num(row.at("general")),Num(row.at("active")),Num(row.at("zero"))};
        Require(v[0]+v[1]==total && v[2]+v[3]==total);
    }
    for (auto [id,row]:Table(x.at("eggRules"),5,250)) {
        Keep(row,{"id","dna_pool","elite_dna_pool","mutation","talent","talent_range","talent_dna_rarity_weight",
                  "gene_count_weight","gene_rarity_weight","gene_special_weight","status_weight"});
        Require(Num(row.at("id"))==Id(id));
        auto& rule=s.rules[Id(id)];
        rule.pool=Num(row.at("dna_pool"),1);
        rule.elite=Optional(row.at("elite_dna_pool"));
        rule.mutation=Num(row.at("mutation"));
        rule.talent=Numbers(row.at("talent"),2,2);
        rule.span=Numbers(row.at("talent_range"),2,2);
        Require(rule.talent[1]>=rule.talent[0] && rule.span[1]>=rule.span[0] && s.pools.contains(rule.pool));
        std::size_t j=0;
        for (auto key:{"talent_dna_rarity_weight","gene_count_weight","gene_rarity_weight","gene_special_weight","status_weight"})
            rule.odds[j++]=Tuples(row.at(key),true);
    }
    for (auto [id,row]:Table(x.at("eggProbs"),6,200)) {
        Keep(row,{"id","ssr","sr","r5","r4","r3","r2","r1","non_up_ssr","non_up_sr"});
        Require(Num(row.at("id"))==Id(id));
        std::size_t j=0;
        for (auto key:{"ssr","sr","r5","r4","r3","r2","r1","non_up_ssr","non_up_sr"})
            s.rates[Id(id)][j++]=Num(row.at(key));
    }
    for (auto& row:Rows(x.at("eggs"),88,1000)) {
        Keep(row,{"id","name","rarity","hatch","rule","prob","kibo","auraOf","variantProb","affixWeight","affixCountWeight"});
        auto [at,ok]=s.eggs.try_emplace(Num(row.at("id"),1));
        Require(ok);
        auto& e=at->second;
        e.name=Word(row.at("name"));
        e.rarity=Num(row.at("rarity"),1,20);
        e.time=Num(row.at("hatch"));
        e.rule=Num(row.at("rule"));
        e.prob=Num(row.at("prob"));
        Require(s.rules.contains(e.rule) && s.rates.contains(e.prob));
        for (auto& slug:Rows(row.at("kibo"),0,400)) e.pets.push_back(s.slugs.at(Word(slug)));
        for (auto& slug:Rows(row.at("auraOf"),0,400)) e.aura.push_back(s.slugs.at(Word(slug)));
        e.variant=Tuples(row.at("variantProb"),true);
        e.affix=Tuples(row.at("affixWeight"),true);
        e.count=Tuples(row.at("affixCountWeight"),true);
    }
    for (auto [id,values]:Table(x.at("homeLaborByType"),12,60))
        for (auto& v:Rows(values,1,60)) s.work[Id(id)].push_back(Word(v));
    for (auto [id,values]:Table(x.at("homeTalentsByGroup"),34,200)) {
        auto& name=s.home[Id(id)];
        for (auto& level:Rows(values,1,60)) {
            Keep(level,{"name"});
            auto n=Word(level.at("name"));
            Require(name.empty() || name==n);
            name=std::move(n);
        }
    }
    LoadReference(s,x.at("reference"));
    for (auto& [id,pet]:s.pets) {
        for (int i:pet.work) Require(s.work.contains(i));
        for (auto a:pet.home) Require(s.home.contains(a[0]));
        for (int i:pet.eggs) Require(s.eggs.contains(i));
        for (int i:pet.aura) Require(s.eggs.contains(i));
        auto remember=[&](const Ids& factors,auto& index) {
            for (int i:factors) {
                Require(s.factors.contains(i));
                auto& ids=index[i];
                if (ids.empty() || ids.back()!=id) ids.push_back(id);
            }
        };
        remember(pet.innate,s.inheritable);
        remember(pet.extra,s.special);
        remember(pet.recommended,s.suggested);
    }
}
} // namespace dexdata

inline bool RebuildPetTool(const Feed& feed,Edition& out,Json x) {
    try {
        int tool=PetTool(feed);
        if (tool<0 || !x.is_object()) return false;
        auto data=std::make_shared<petlab::Source>();
        auto game=DataEdition(x);
        if (!game) return false;
        data->game=*game;
        Json identifiers=Json::object();
        for (auto key:{"clientVersion","client_version","serverRegion","releaseChannel"})
            if (x.contains(key)) identifiers[key]=x.at(key);
        data->language=dexdata::Word(x.at("lang"));
        data->revision=dexdata::Word(x.at("digest"));
        if (data->language!=(tool%3==1?"ja":tool%3==2?"zh-Hant":"en") ||
            data->revision.size()<8 || data->revision.size()>64 ||
            data->revision.find_first_not_of("0123456789abcdef")!=Text::npos) return false;
        dexdata::Pets(*data,x.at("kibo"),tool>=3);
        if (tool>=3) dexdata::Breeding(*data,x);
        else dexdata::Growth(*data,x);
        x.update(identifiers);
        data->snapshot=x.dump();
        out.laboratory=std::move(data);
        return true;
    } catch (const dexdata::Mismatch&) { return false; }
      catch (const std::out_of_range&) { return false; }
      catch (const Json::exception&) { return false; }
}
inline Note PetNote(const Feed& feed,const petlab::Source& data) {
    int tool=PetTool(feed);
    static constexpr View titles[]{"Kibo growth and training","キボの成長と育成","奇波成長與訓練",
                                   "Breeding and factors","孵化と因子","孵化與因子"};
    Note note;
    note.title=titles[tool];
    note.fields={{"Kibo",std::to_string(data.pets.size())}};
    if (tool<3) {
        note.fields.emplace_back("Lv",std::to_string(data.levels.size()));
        note.fields.emplace_back("Grade",std::to_string(data.bands.size()));
    } else {
        note.fields.emplace_back("DNA",std::to_string(data.factors.size()));
        note.fields.emplace_back("Egg",std::to_string(data.eggs.size()));
    }
    return note;
}
inline bool ReadPetTool(const Feed& feed,View body,Edition& out) {
    auto raw=Between(body,PetTool(feed)<3?"<script id=\"ks-data\" type=\"application/json\">":
                    "<script id=\"br-data\" type=\"application/json\">","</script>");
    if (raw.empty() || raw.size()>1500000) return false;
    auto input=Json::parse(raw,nullptr,false);
    if (!input.is_object()) return false;
    try {
        if (PetTool(feed)>=3) input["reference"]=dexdata::Reference(body,input.at("dnaTypes"));
    } catch (const dexdata::Mismatch&) { return false; }
      catch (const std::out_of_range&) { return false; }
    if (!RebuildPetTool(feed,out,std::move(input))) return false;
    return Add(feed,out,Address(feed),PetNote(feed,*out.laboratory));
}
