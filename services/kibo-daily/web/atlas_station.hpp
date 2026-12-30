#pragma once

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace kibo::web::station {
using View=std::string_view;
using Text=std::string;
constexpr std::size_t Limit=200,Facilities=10,Categories=12;
constexpr int Capacity=12,Priorities=3;
constexpr View Page="azur-promilia/tools/kibo-placement-simulator";
struct Job {int source;View cn,tw,ja,en;};
// Planner columns are separate from the published IDs. Never turn a
// category seen only on the simulator into a measured job in the diary.
inline constexpr std::array<Job,Categories> roles{{
    {5,"耕作","耕作","農業","Farming"},{3,"伐木","伐木","伐採","Logging"},
    {7,"采矿","採礦","採掘","Mining"},{0,"制作","製作","制作","Production"},
    {0,"料理","料理","料理","Cooking"},{0,"牧畜","牧畜","牧畜","Ranching"},
    {9,"照料","照料","世話","Tending"},{4,"元素","元素","元素","Elemental"},
    {6,"浇水","澆水","水やり","Watering"},{1,"燃火","燃火","火起こし","Kindling"},
    {2,"手工","手工","手工","Handiwork"},{11,"锻造","鍛造","鍛造","Smithing"}
}};
inline constexpr int Column(int job) {
    if (job>0) for (int i=0;i<int(Categories);++i) if (roles[i].source==job) return i;
    return -1;
}
struct Slot { int role{},space{},priority{}; };
using Slots=std::array<Slot,Facilities>;
using Scores=std::array<int,Categories>; // hundredths; -1 means ineligible
inline constexpr Scores None() {Scores out{};out.fill(-1);return out;}
struct Member {
    int species{};
    Scores scores=None();
    bool reference{};
};
struct Party {
    int world{4};
    Slots slots{};
    std::vector<Member> list;
    int errorRow{},added{};
    Text problem;
};
using Benefit=std::array<std::int64_t,2*Priorities>;
inline Benefit Gain(const Member& pet,Slot site) {
    Benefit out{};
    out[2*site.priority]=1;
    out[2*site.priority+1]=pet.scores[site.role];
    return out;
}
inline Benefit Add(Benefit left,const Benefit& right,int sign=1) {
    for (std::size_t i=0;i<left.size();++i) left[i]+=sign*right[i];
    return left;
}
struct Plan {
    Benefit total{};
    std::array<int,Facilities> used{};
    std::vector<int> site;
};
// Successive maximum-gain augmenting paths. Every occupied worker can
// move directly to another facility. Only the best candidate per ordered
// pair of facilities is needed in a simple path. The residual graph of an
// optimum of a given size has no positive cycle. A path to a vacancy gives
// the optimum of the next size. A nonpositive gain cannot improve the plan.
inline Plan Optimize(const Slots& sites,const std::vector<Member>& pets) {
    Plan plan;
    if (pets.size()>Limit) return plan;
    for (auto s:sites) if (s.role<0 || s.role>=int(Categories) || s.priority<0 ||
        s.priority>=Priorities || s.space<0 || s.space>Capacity) return plan;
    plan.site.assign(pets.size(),-1);
    constexpr int n=int(Facilities);
    struct Edge {Benefit delta{};int person{-1};};
    for (;;) {
        std::array<std::array<Edge,n>,n+1> moves{};
        for (std::size_t i=0;i<pets.size();++i) {
            int at=plan.site[i];
            auto cost=at<0?Benefit{}:Gain(pets[i],sites[at]);
            for (int k=0;k<n;++k) {
                auto s=sites[k];
                if (!s.space || at==k || pets[i].scores[s.role]<0) continue;
                auto delta=Add(Gain(pets[i],s),cost,-1);
                auto& edge=moves[at<0?n:at][k];
                if (edge.person<0 || edge.delta<delta) edge={delta,int(i)};
            }
        }
        // A vacancy-ending path visits at most n distinct stations.
        // Retain the first equal path for deterministic output.
        auto path=moves[n];
        for (int pass=1;pass<n;++pass) {
            bool improved=false;
            for (int a=0;a<n;++a) if (path[a].person>=0) {
                for (int k=0;k<n;++k) {
                    const auto& e=moves[a][k];
                    if (e.person<0) continue;
                    auto score=Add(path[a].delta,e.delta);
                    if (path[k].person<0 || path[k].delta<score) {
                        path[k]={score,e.person};improved=true;
                    }
                }
            }
            if (!improved) break;
        }
        Benefit top{};
        int free=-1;
        for (int k=0;k<n;++k) {
            if (plan.used[k]<sites[k].space && path[k].person>=0 && top<path[k].delta) {
                top=path[k].delta;free=k;
            }
        }
        if (free<0) break;
        ++plan.used[free];
        plan.total=Add(plan.total,top);
        for (int hops=0;free>=0;++hops) {
            if (hops>=n || path[free].person<0) return {};
            auto person=path[free].person;
            int previous=plan.site[person];
            plan.site[person]=free;free=previous;
        }
    }
    return plan;
}
inline int Count(View token,int maximum) {
    int n=-1;
    if (token.empty() || token.size()>7 || token.find_first_not_of("0123456789")!=View::npos) return -1;
    auto f=std::from_chars(token.data(),token.data()+token.size(),n);
    if (f.ec!=std::errc{} || n<0 || n>maximum) return -1;
    return n;
}
inline int Score(View token) {
    auto point=token.find('.');
    auto whole=Count(token.substr(0,point),10000);
    if (whole<0) return -1;
    if (point==View::npos) return whole*100;
    auto tail=token.substr(point+1);
    auto q=Count(tail,99);
    if (q<0 || tail.size()>2 || (whole==10000 && q)) return -1;
    return whole*100+(tail.size()==1?10*q:q);
}
inline Text Figure(int value) {
    if (value<0) return "—";
    auto text=std::to_string(value/100);
    if (value%100) {
        text+='.';text+=char('0'+value/10%10);
        if (value%10) text+=char('0'+value%10);
    }
    return text;
}
inline bool Species(int id) {return id==0 || (id>=500000 && id<=599999);}
inline Text Line(const Member& pet) {
    auto row=std::to_string(pet.species);
    if (!pet.reference) for (int i=0;i<int(Categories);++i) if (pet.scores[i]>=0)
        row+=" "+std::to_string(i+1)+"="+Figure(pet.scores[i]);
    return row;
}
inline bool Decode(View row,Member& out) {
    Member p;
    bool first=true,active=false;
    while (!row.empty()) {
        auto n=row.find_first_not_of(" ,\t");
        if (n==View::npos) break;
        row.remove_prefix(n);
        auto stop=row.find_first_of(" ,\t");
        auto part=row.substr(0,stop);
        row.remove_prefix(part.size());
        if (first) {
            p.species=Count(part,599999);
            if (!Species(p.species)) return false;
            first=false;continue;
        }
        auto sep=part.find('=');
        if (sep==View::npos) return false;
        int job=Count(part.substr(0,sep),int(Categories));
        int v=Score(part.substr(sep+1));
        if (job<=0 || v<0 || p.scores[job-1]!=-1) return false;
        active=true;p.scores[job-1]=v;
    }
    if (first || (!active && !p.species)) return false;
    p.reference=!active;
    out=p;
    return true;
}
struct Entry {
    Slots slots{};
    Text roster;
    std::array<Text,Categories> scores{};
    int species{},copies{1},remove{};
    bool add{},backup{};
};
// No account identifier or player-defined label is used. The form body is
// bound to one render and must never be included in a URL or an error log.
template<class Params>
bool Take(Params& form,Entry& input) {
    bool ok=true;
    auto read=[&](const Text& key,bool optional=false) {
        auto p=form.find(key);
        if (p==form.end()) {if (!optional) ok=false;return Text{};}
        if (form.count(key)!=1) ok=false;
        auto text=std::move(p->second);
        form.erase(p);
        return text;
    };
    for (int i=0;i<int(Facilities);++i) {
        auto suffix=std::to_string(i+1);
        int role=Count(read("job"+suffix),int(Categories)),space=Count(read("slots"+suffix),Capacity);
        int tier=Count(read("tier"+suffix),Priorities);
        if (role<=0 || space<0 || tier<=0) return false;
        input.slots[i]={role-1,space,tier-1};
    }
    input.roster=read("workers");
    if (input.roster.size()>32000 || input.roster.find_first_not_of("@0123456789 ,.=\r\n\t")!=Text::npos) return false;
    for (int i=0;i<int(Categories);++i) {
        auto field=read("rate"+std::to_string(i+1),true);
        if (!field.empty() && Score(field)<0) return false;
        input.scores[i]=std::move(field);
    }
    auto add=read("insert",true),remove=read("omit",true),backup=read("backup",true);
    input.copies=Count(read("copies"),int(Limit));
    input.species=Count(read("pickpet"),599999);
    if (!ok || input.copies<1 || !Species(input.species) || (!add.empty() && add!="1")) return false;
    input.add=add=="1";
    if (!backup.empty() && (backup!="1" || input.add || !remove.empty())) return false;
    input.backup=backup=="1";
    if (!remove.empty()) {
        input.remove=Count(remove,int(Limit));
        if (input.remove<=0 || input.add) return false;
    }
    return true;
}
inline Text Backup(const Party& p) {
    auto out="@1 "+std::to_string(p.world);
    for (auto s:p.slots)
        out+=" "+std::to_string(s.role+1)+" "+std::to_string(s.space)+" "+std::to_string(s.priority+1);
    out+='\n';
    for (const auto& pet:p.list) out+=Line(pet)+"\n";
    return out;
}
inline bool Restore(View head,Party& p) {
    if (!head.starts_with("@1 ")) return false;
    head.remove_prefix(3);
    auto next=[&](int limit) {
        auto split=head.find(' ');
        int v=Count(head.substr(0,split),limit);
        head.remove_prefix(split==View::npos?head.size():split+1);
        return v;
    };
    int world=next(7);
    if (world<1) return false;
    Slots slots;
    for (auto& slot:slots) {
        slot={next(int(Categories))-1,next(Capacity),next(Priorities)-1};
        if (slot.role<0 || slot.space<0 || slot.priority<0) return false;
    }
    if (!head.empty()) return false;
    p.slots=slots;p.world=world;
    return true;
}
inline Party Prepare(const Entry& e,int world) {
    Party p;
    p.slots=e.slots;p.world=world;
    int line=0;
    View text=e.roster;
    while (!text.empty()) {
        ++line;
        auto end=text.find('\n');
        auto row=text.substr(0,end);
        text=end==View::npos?View{}:text.substr(end+1);
        if (row.ends_with('\r')) row.remove_suffix(1);
        if (row.find_first_not_of(" \t")==View::npos) continue;
        if (line==1 && row.starts_with("@")) {
            if (!Restore(row,p)) {p.problem="header";p.errorRow=line;return p;}
            continue;
        }
        Member member;
        if (p.list.size()>=Limit || !Decode(row,member)) {
            p.problem=p.list.size()>=Limit?"limit":"line";p.errorRow=line;
            p.list.clear();return p;
        }
        p.list.push_back(member);
    }
    if (e.remove>0) {
        if (e.remove>int(p.list.size())) p.problem="range";
        else p.list.erase(p.list.begin()+(e.remove-1));
    } else if (e.add) {
        if (p.list.size()+e.copies>Limit) p.problem="limit";
        else {
            Member pet;pet.species=e.species;
            pet.reference=true;
            for (std::size_t i=0;i<Categories;++i) if (!e.scores[i].empty()) {
                pet.scores[i]=Score(e.scores[i]);
                pet.reference=false;
            }
            if (pet.reference && !pet.species) p.problem="empty";
            else {p.added=e.copies;p.list.insert(p.list.end(),e.copies,pet);}
        }
    }
    return p;
}
} // namespace kibo::web::station
