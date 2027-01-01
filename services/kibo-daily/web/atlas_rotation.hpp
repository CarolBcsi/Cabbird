#pragma once
#include "atlas_strike.hpp"
#include <queue>
#include <random>

namespace kibo::web::encounter::rotation {
constexpr std::size_t MaxCommands=72,MaxHits=4096;
constexpr double Seconds=60.,MaxPause=60.*Seconds;
using Marks=std::array<int,10>;
using Battery=std::array<double,3>;
inline bool Valid(View seq) {
    return seq.size()<=MaxCommands && seq.find_first_not_of("ahsudw123")==View::npos;
}
struct Action {
    int id{},form{},chain{};
    char key{};
};
inline int Slot(char key) {
    switch (key) {
        case 'a':return 1;
        case 'h':return 2;
        case 's':return 3;
        case 'u':return 4;
        case 'd':return 101;
        case 'i':return 203;
        case 'o':return 201;
        default:return 0;
    }
}
inline Action Open(const Json& clock,char key) {
    return {At(Group(clock,"slots"),Slot(key)),0,key=='a'?1:0,key};
}
inline const Json& Ability(const Json& clock,Action a) {return Index(Group(clock,"skills"),a.id);}
inline const Json* Form(const Json& clock,Action a) {
    auto& forms=Group(Ability(clock,a),"forms");
    return forms.is_array() && a.form>=0 && std::size_t(a.form)<forms.size()?&forms[a.form]:nullptr;
}
inline Action Change(const Json& clock,const Json& w,Action old,int type) {
    int id=w[3].get<int>();
    Action a{id,w[4].get<int>(),type==2?old.chain+1:0,type==2?'a':type==3?'c':'f'};
    if (!Form(clock,a)) return {};
    return a;
}
inline Text Chain(const Json& clock) {
    std::set<std::pair<int,int>> seen;
    auto a=Open(clock,'a');
    Text command;
    while (command.size()<16 && seen.emplace(a.id,a.form).second) {
        auto* form=Form(clock,a);
        if (!form) break;
        command+='a';
        Action next;
        for (auto& w:form->at("win")) if (w[2]==2 && (w[5].get<int>()&1)) {
            next=Change(clock,w,a,2);if (next.id) break;
        }
        if (!next.id) break;
        a=next;
    }
    return command;
}
inline Text Preset(const Json& clock) {
    auto attack=Chain(clock);
    return attack+"s"+attack+"hu"+attack;
}
struct Link {
    Action to{};
    int frame{};
    bool cancel{};
};
// Each command waits for release, not for every projectile to finish.
// A window can map directly to a different sub-skill, even after a skill
// button. It takes priority over an ordinary cancel at the same frame.
inline Link Next(const Json& clock,Action current,const Json& form,char key,int release) {
    int length=Int(form,"len");
    Link link{Open(clock,key),length,false};
    if (!key || key=='w' || (current.key=='d' && key=='d')) return link;
    bool continued=key=='H';
    if (continued) key='h';
    if (key=='!') return {Open(clock,'h'),std::clamp(int(std::ceil(.06*Int(Ability(clock,Open(clock,'h')),"hold"))),1,length),true};
    auto& windows=form.at("win");
    if (current.key=='h' || current.key=='f') {
        for (auto& w:windows) if (w[2]==3 && w[0]==0) {
            auto to=Change(clock,w,current,3);
            if (to.id) return {to,std::clamp(w[5].get<int>()+1,1,length),true};
        }
    }
    int mask=key=='d'?32:key>='1' && key<='3'?128:Slot(key)>0?1<<(Slot(key)-1):0;
    // A held attack may cross an intervening normal-combo window.
    int held=0;
    if (key=='h' && !continued) {
        held=int(std::ceil(.06*Int(Ability(clock,Open(clock,'h')),"hold")));
        if (current.key=='a') {
            for (auto& w:windows) if (w[2]==2 && (w[5].get<int>()&1) && w[0]<=release+held+1) {
                Action to=Change(clock,w,current,2);
                if (current.chain>1 && w[1].get<int>()>release+held && w[0]<release+held-6) for (auto& window:windows) {
                    if (window[2]==0 && (window[5].get<int>()&2) &&
                        window[0]<=release+held && window[1]>release+held) {to={};break;}
                }
                if (to.id) return {to,std::max(release,w[0].get<int>()),true};
            }
        }
    }
    release=continued && current.id!=Open(clock,'a').id?std::max(1,int(std::ceil(.06*Int(Ability(clock,Open(clock,'h')),"hold")))):release+held;
    int best=3;
    for (auto& w:windows) {
        int type=w[2].get<int>();
        if (type>2 || !(w[5].get<int>()&mask)) continue;
        int at=std::max(release,w[0].get<int>()),rank=type?2-type:2;
        if (at>=w[1].get<int>() || at>link.frame || (at==link.frame && rank>=best)) continue;
        auto to=type?Change(clock,w,current,type):Open(clock,key);
        if (type && !to.id) continue;
        link={to,at,true};best=rank;
    }
    if (current.key=='r' && key=='d') for (auto& w:windows)
        if (w[2]==0 && (w[5].get<int>()&32) && w[0]>0 && w[0]>=release) {
            link.frame=std::min(length,w[0].get<int>());break;
        }
    if (current.key=='d' && key=='a') {
        Action dash{At(clock.at("slots"),204),0,0,'r'};
        if (Form(clock,dash)) link.to=dash;
    }
    return link;
}
struct Cast {
    int member{},press{};
    Action action{};
    double start{},end{},pause{},damage{},stance{},energy{};
    int hits{},summons{};
};
struct Hit {
    double frame{};
    std::size_t cast{};
    Impact value{};
    double damage{},stagger{},energy{};
    bool summon{},extra{},broken{};
};
struct Point {
    double frame{},damage{},stance{};
    Battery energy{};
    Marks marks{};
    int active{};
};
struct Player {
    Setting input;
    Build build;
    const Json* clock{};
    std::map<int,Impact> hits;
    std::map<int,std::vector<Impact>> extras;
    std::map<int,double> ready;
    double leaving{},replenish{};
    int used{};
    double damage{},field{},stance{};
    int count{};
};
enum class Failure { Empty,Already,Unavailable,Energy,Delay };
struct Miss { int press{},member{};Failure why{};};
struct Trial {
    std::array<Player,3> team{};
    std::vector<Cast> casts;
    std::vector<Hit> hits;
    std::vector<Miss> missed;
    std::vector<Point> trace;
    std::vector<double> breaks;
    Marks marks{};
    Battery energy{};
    double duration{},expected{},stagger{},gauge{},low{},high{},summons{},extra{};
    int active{},switches{},links{},summoned{},overs{},draws{};
    bool truncated{};
};
struct Event {
    double at{};
    std::size_t cast{};
    int order{},id{};
    bool summon{};
    bool operator<(const Event& b) const {
        if (at!=b.at) return at>b.at;
        if (summon!=b.summon) return !summon;
        if (cast!=b.cast) return cast<b.cast;
        return order>b.order;
    }
};
struct Engine {
    const Book& book;
    const Setting& in;
    const Target& target;
    Trial out;
    std::priority_queue<Event> queue;
    std::map<int,int> stacks;
    int order{},work{};
    double now{},lock{},brokenEnd{};
    bool engaged{};
    Engine(const Book& b,const Setting& start,const Target& t):book(b),in(start),target(t),engaged(start.engaged!=0) {}
    void Prepare() {
        std::array ids={in.actor,in.team1,in.team2};
        std::set<int> present;
        for (int i=0;i<3;++i) if (!ids[i] || !book.Actor(ids[i]) || !present.insert(ids[i]).second) ids[i]=0;
        for (int i=0;i<3;++i) {
            if (!ids[i]) continue;
            Player& p=out.team[i];
            auto& a=p.input;
            if (i==0) a=in;
            else {
                a.actor=ids[i];
                a.level=in.level;a.skill=in.skill;a.bond=in.bond;a.stars=in.stars;
                a.open=in.open;a.sigils=in.sigils;a.meal=in.meal;
                a.team1=ids[0];a.team2=ids[3-i];
                a.reduction=in.reduction;a.boost=in.boost;a.resist=in.resist;
            }
            p.build=Make(book,a);
            if (!p.build.actor) continue;
            p.clock=&book.Times(a.actor);
            if (!p.clock->is_object()) {p.clock=nullptr;continue;}
            int el=p.build.element;
            if (el>0 && el<10) out.marks[el]=a.sigils;
            for (auto& group:p.build.actor->at("hits")) for (auto& row:group)
                p.hits.try_emplace(Int(row,"id"),Strike(book,a,p.build,target,row,1,true));
            for (auto& [key,mark]:book.base->doc.at("sigils").items()) {
                int element=AsId(key);
                if (element>9) continue;
                stacks[Int(mark,"stack")]=element;
                for (auto& row:mark.at("od"))
                    p.extras[element].push_back(Strike(book,a,p.build,target,row,1,true));
            }
            out.energy[i]=in.energy;
        }
    }
    void Save() {
        Point v{now,out.expected,out.gauge,out.energy,out.marks,out.active};
        if (!out.trace.empty() && out.trace.back().frame==now) out.trace.back()=v;
        else out.trace.push_back(v);
    }
    void Tick(double end) {
        double delta=std::max(end-now,0.);
        for (int i=0;i<3;++i) if (out.team[i].clock) {
            double ticks=std::floor(end/6.)-std::floor(now/6.);
            out.energy[i]=std::min(100.,out.energy[i]+std::max(0.,ticks)*.0417*(i==out.active?1.:.25));
        }
        out.team[out.active].field+=delta;
        now+=delta;
        if (brokenEnd>0 && now>=brokenEnd) {out.gauge=0;brokenEnd=0;}
    }
    void HitAt(const Event& e,const Impact& x,bool extra=false,int n=1) {
        if (out.hits.size()>=MaxHits) {out.truncated=true;return;}
        auto& cast=out.casts[e.cast];
        auto& p=out.team[cast.member];
        bool broken=now<brokenEnd;
        if (n>1) {
            auto v=x;
            double d=v.unrounded*n;
            v.normal=std::round(d);v.crit=std::round(d*x.critical);
            v.broken=std::round(d*x.fracture);v.brokenCrit=std::round(d*x.critical*x.fracture);
            v.stance*=n;v.uncappedStance*=n;v.unrounded=d;
            HitAt(e,v,extra);return;
        }
        double damage=x.Average(broken);
        double push=broken?0.:x.stance*n;
        cast.damage+=damage;cast.stance+=push;++cast.hits;
        p.damage+=damage;p.stance+=push;++p.count;
        out.expected+=damage;out.stagger+=push;out.gauge+=push;
        if (e.summon) {out.summons+=damage;++cast.summons;++out.summoned;}
        if (extra) {out.extra+=damage;++out.overs;}
        if (!broken && target.stance>0 && out.gauge>=target.stance && target.breakSeconds>0) {
            out.breaks.push_back(now);out.gauge=target.stance;brokenEnd=now+target.breakSeconds*Seconds;
        }
        auto& charge=Index(Group(*p.clock,"energy"),x.id);
        if (charge.is_array()) {
            double value=charge[0].get<double>()/10000.;
            for (int i=0;i<3;++i) if (out.team[i].clock)
                out.energy[i]=std::min(100.,out.energy[i]+value*(i==out.active?1.:.5));
        }
        out.hits.push_back({now,e.cast,x,damage,push,out.energy[cast.member],e.summon,extra,broken});
    }
    void Apply(const Event& e,bool expand=true) {
        if (++work>40000) {out.truncated=true;return;}
        auto& p=out.team[out.casts[e.cast].member];
        if (auto i=stacks.find(e.id);i!=stacks.end()) {
            auto& count=out.marks[i->second];
            count=std::min(count+1,Int(Index(book.base->doc.at("sigils"),i->second),"max"));
            return;
        }
        if (auto i=p.hits.find(e.id);i!=p.hits.end()) {HitAt(e,i->second);return;}
        if (!expand) return;
        auto& pack=Index(Group(*p.clock,"packs"),e.id);
        if (!pack.is_array()) return;
        int chosen=0;
        for (auto& v:pack[0]) {
            int key=v.get<int>();
            if (out.marks[key]>out.marks[chosen]) chosen=key;
        }
        int spent=chosen && pack[4]==1?std::min(out.marks[chosen],pack[5].get<int>()):0;
        if (chosen && pack[4]==1 && pack[5]==0) spent=1;
        out.marks[chosen]-=spent;
        auto play=[&](const Json& group) {
            for (auto& ref:group) {
                Event next=e;next.id=ref.get<int>();
                if (spent && next.id<1000 && next.id%100==99) {
                    for (auto& x:p.extras[chosen]) HitAt(next,x,true,spent);
                } else Apply(next,false);
                if (out.truncated) return;
            }
        };
        play(pack[chosen?3:2]);
        if (chosen) play(Index(pack[6],chosen));
    }
    void Advance(double end) {
        while (!queue.empty() && queue.top().at<=end && !out.truncated) {
            auto e=queue.top();queue.pop();
            Tick(e.at);Apply(e);Save();
        }
        Tick(end);
    }
    bool Pay(Player& p,Action a,double& wait) {
        auto& move=Ability(*p.clock,a);
        double ready=p.ready[a.id],start=now;
        int charges=std::max(1,Int(move,"charges"));
        double cd=Int(move,"cd")*.06;
        if (charges>1) {
            if (now>p.replenish) p.used=0;
            ready=p.used>=charges?p.replenish:now;
        }
        int cost=Int(move,"sp");
        int i=out.active;
        // When payments cannot be met in one minute the input is skipped.
        // Probe any pending projectile gains without moving the live clock.
        if (cost>out.energy[i]) {
            double trial=now+144.*(cost-out.energy[i]);
            if (trial>now+MaxPause && !queue.empty()) {
                auto probe=queue;
                while (!probe.empty() && probe.top().at<=now+MaxPause && trial>now+MaxPause) {
                    auto& ev=probe.top();
                    auto& emitter=out.team[out.casts[ev.cast].member];
                    auto& gain=Index(Group(*emitter.clock,"energy"),ev.id);
                    if (gain.is_array()) trial-=144.*gain[0].get<double>()/10000.;
                    probe.pop();
                }
            }
            if (trial>now+MaxPause || cost>100) return false;
        }
        if (ready>now+MaxPause) return false;
        if (ready>now) Advance(ready);
        while (out.energy[i]+1e-8<cost && !out.truncated) {
            // Energy ticks are discrete. Retry at the end of the
            // first input interval with sufficient charge.
            double ticks=std::ceil((cost-out.energy[i])/.0417);
            double at=(std::floor(now/6.)+ticks)*6.+5.;
            if (!queue.empty()) at=std::min(at,queue.top().at);
            Advance(at);
        }
        out.energy[i]=std::max(0.,out.energy[i]-cost);
        if (charges>1) {
            bool filled=p.used>=charges;
            if (now>=p.replenish) p.used=0;
            if (filled) p.used=-1;
            ++p.used;
            p.replenish=now+cd*(p.used>=charges?1:2);
        } else if (cd>0) p.ready[a.id]=now+cd;
        wait=now-start;
        return true;
    }
    Link CastAt(int i,Action a,int press,char next,double pause,bool leaving=false) {
        Player& p=out.team[i];
        auto& f=*Form(*p.clock,a);
        int release=1,ind=Int(f,"ind",-1);
        for (auto& hit:f.at("hits")) {
            if (hit[1].empty()) continue;
            int launch=hit[hit.size()>4?4:0].get<int>();
            release=std::max(release,(ind>=0 && hit[3]==1?std::min(ind,launch):launch)+1);
        }
        auto link=Next(*p.clock,a,f,next,release);
        std::size_t idx=out.casts.size();
        double freeze=0.;
        std::vector<std::pair<int,double>> pauses;
        for (auto& hit:f.at("hits")) {
            int frame=hit[0].get<int>();
            int launch=hit.size()>4?hit[4].get<int>():frame;
            bool summon=hit[3]==6;
            if (launch>=link.frame && (hit[3]!=1 || ind<0 || link.frame<=ind)) continue;
            int anchor=hit[3]==1 && ind>=0?ind:launch;
            double prior=freeze;
            if (anchor<frame) {
                prior=0;
                for (auto [moment,pause]:pauses) if (moment<anchor) prior+=pause;
            }
            double at=now+frame+prior;
            double stop=0;
            for (auto& id:hit[1]) {
                if (order>=12000) {out.truncated=true;break;}
                int value=id.get<int>();
                queue.push({at,idx,++order,value,summon});
                auto& hold=Index(Group(*p.clock,"freeze"),value);
                if (hold.is_array() && !summon && hit[3]!=1 && frame<link.frame)
                    stop=std::max(stop,hold[0].get<double>());
            }
            if (stop>0) pauses.emplace_back(frame,stop);
            freeze+=stop;
            if (out.truncated) break;
        }
        double end=now+link.frame+freeze;
        out.casts.push_back({i,press,a,now,end,pause,0,0,out.energy[i]});
        if (leaving) p.leaving=end;
        else {Save();Advance(end);Save();}
        return link;
    }
    Action Switch(int to,int press,char next) {
        int from=out.active;
        auto& old=out.team[from];
        auto& enter=out.team[to];
        if (!enter.clock || to==from) {
            out.missed.push_back({press,from,to==from?Failure::Already:Failure::Empty});return {};
        }
        double at=std::max({now,lock,enter.leaving});
        double wait=at-now;
        Advance(at);
        ++out.switches;
        out.active=to;
        if (engaged) {
            lock=now+24.;
            auto fire=[&](Player& p,int who,char key,Link& link) {
                Action action=Open(*p.clock,key);
                if (!Form(*p.clock,action) || now<p.ready[action.id]) return false;
                ++out.links;
                p.ready[action.id]=now+Int(Ability(*p.clock,action),"cd")*.06;
                link=CastAt(who,action,press,key=='o'?0:next,wait,key=='o');
                return true;
            };
            Link link;
            if (!fire(old,from,'o',link)) old.leaving=now+27.;
            if (fire(enter,to,'i',link)) return link.to;
        }
        out.casts.push_back({to,press,{0,0,0,char('1'+to)},now,now,wait,0,0,out.energy[to]});
        Save();
        return {};
    }
    Trial Run(View commands) {
        if (!Valid(commands) || !target.foe || !book.base || !book.clock || !book.Actor(in.actor)) return {};
        Prepare();
        if (!out.team[0].clock) return {};
        Save();
        Action planned;
        int step=0;
        for (std::size_t j=0;j<commands.size() && !out.truncated;++j) {
            auto key=commands[j];
            auto forward=commands.find_first_not_of('w',j+1);
            char next=forward!=View::npos?commands[forward]:0;
            step=int(j)+1;
            if (key>='1' && key<='3') {planned=Switch(key-'1',step,next);continue;}
            Player& p=out.team[out.active];
            if (key=='w') {
                double from=out.casts.empty()?now:out.casts.back().action.key=='w'?
                    out.casts.back().end:out.casts.back().start;
                out.casts.push_back({out.active,step,{0,0,0,key},from,from+30,0,0,0,out.energy[out.active]});
                if (from+30>now) Advance(from+30);
                Save();continue;
            }
            Action a=planned.id?planned:Open(*p.clock,key);
            planned={};
            if (!Form(*p.clock,a)) {
                out.missed.push_back({step,out.active,Failure::Unavailable});continue;
            }
            double wait=0;
            if (!Pay(p,a,wait)) {
                out.missed.push_back({step,out.active,Int(Ability(*p.clock,a),"sp")?Failure::Energy:Failure::Delay});
                if (!out.casts.empty() && next) {
                    auto& last=out.casts.back();
                    if (auto* f=last.member==out.active?Form(*p.clock,last.action):nullptr) {
                        auto l=Next(*p.clock,last.action,*f,next,std::max(1,int(std::ceil(now-last.start))));
                        if (l.cancel && last.start+l.frame>=now) {
                            last.end=last.start+l.frame;Advance(last.end);planned=l.to;
                        }
                    }
                }
                continue;
            }
            if (key=='d') engaged=true;
            if (key=='h' && (out.casts.empty() || out.casts.back().action.key=='w')) {
                auto initial=Open(*p.clock,'a');
                if (Form(*p.clock,initial)) CastAt(out.active,initial,step,'!',0);
            }
            for (int depth=0;depth<4;++depth) {
                if (key=='h' && a.key=='a') {
                    auto link=CastAt(out.active,a,step,'H',wait);
                    a=link.to;wait=0;
                    if (!Form(*p.clock,a)) break;
                    continue;
                }
                auto link=CastAt(out.active,a,step,next,wait);
                if (link.to.key!='c') {planned=link.to;break;}
                a=link.to;wait=0;
            }
        }
        for (auto& p:out.team) if (p.leaving>now) Advance(p.leaving);
        while (!queue.empty() && !out.truncated) Advance(queue.top().at);
        Save();
        out.duration=now/Seconds;
        if (!out.hits.empty() && !out.truncated) {
            // Reproducible P5/P95; sample the crit choices, never rerun
            // the timing simulation, and bound work for long sequences.
            out.draws=std::clamp(480000/int(out.hits.size()),100,2000);
            std::vector<double> runs(out.draws);
            std::minstd_rand random(139);
            for (auto& hit:out.hits) {
                auto& v=hit.value;
                double base=hit.broken?v.broken:v.normal;
                double crit=hit.broken?v.brokenCrit:v.crit;
                double cut=double(random.max())*v.chance;
                for (auto& total:runs) total+=random()<=cut?crit:base;
            }
            std::sort(runs.begin(),runs.end());
            out.low=runs[out.draws/20];out.high=runs[out.draws-1-out.draws/20];
        }
        return std::move(out);
    }
};
inline Trial Simulate(const Book& book,const Setting& in,const Target& target,View seq) {
    return Engine(book,in,target).Run(seq);
}
} // namespace kibo::web::encounter::rotation
