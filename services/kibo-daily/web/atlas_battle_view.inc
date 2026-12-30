    using CombatBook=web::battle::Archive;
    using CombatFields=toolbox::Values;
    using LabelsById=web::battle::Labels;
    using ListByName=std::vector<std::pair<string,int>>;
    bool BattleJP() const { return f.region=="jp" || (f.region=="global" && lang==2); }
    const CombatBook* Battles() const { return data.battles[BattleJP()].get(); }
    // The same album supplies the fee column, candidate filters, suggested
    // replacements and aggregate. A partial edition is never mixed in.
    const web::fieldbook::Album* WildAlbum() const {
        const int first=lang==3?0:1;
        return data.fieldbooks[first]?data.fieldbooks[first].get():data.fieldbooks[1-first].get();
    }
    const web::fieldbook::Entry* FieldEntry(int id) const {
        auto* guide=WildAlbum();
        if (!guide) return nullptr;
        auto it=guide->pets.find(id);
        return it==guide->pets.end()?nullptr:&it->second;
    }
    mutable int catalogueReady=-1;
    bool Coverage() const {
        if (catalogueReady==-1) {
            auto* b=Battles();auto* ref=WildAlbum();
            catalogueReady=ref && b && std::all_of(b->pets.begin(),b->pets.end(),[&](const auto& p){
                return ref->pets.contains(p.first);
            });
        }
        return catalogueReady==1;
    }
    bool GuideCost() const {
        // Legacy links may select a single table only for unresolved ties.
        return Coverage() && (f.plan.mode!="duel" || f.plan.values[17]!=1);
    }
    const readings::ConsensusValue* FeeDecision(int id) const {
        return data.matches?data.matches->Decision("kibo",id,"コスト"):nullptr;
    }
    int Fee(int id,const combat::Unit& u) const {
        if (auto* selected=FeeDecision(id)) return readings::Number(selected->value);
        return GuideCost()?WildAlbum()->pets.at(id).fee:u.cost;
    }
    string FeeSources(int id,const combat::Unit& u) const {
        if (auto* selected=FeeDecision(id)) return "<small class=fee-note>"+
            to_string(selected->agreed)+" / "+to_string(selected->families)+say(" 来源一致"," 來源一致"," 件で一致")+"</small>";
        auto* alt=FieldEntry(id);
        if (!alt || alt->fee==u.cost) return {};
        return "<small class=fee-note>Ennead "+to_string(alt->fee)+" · X-Zero-L "+to_string(u.cost)+"</small>";
    }
    string FeeCompare(const CombatBook& b,const CombatFields& v) const {
        int unresolved=0,settled=0,raw=0,ref=0;
        for (int i=0;i<8;++i) {
            if (!v[i]) continue;
            auto it=b.pets.find(v[i]);
            if (it==b.pets.end()) return {};
            if (FeeDecision(v[i])) {
                int price=Fee(v[i],it->second);
                ref+=price;raw+=price;++settled;
                continue;
            }
            int price=Coverage()?WildAlbum()->pets.at(v[i]).fee:it->second.cost;
            raw+=it->second.cost;ref+=price;unresolved+=price!=it->second.cost;
        }
        if (!raw) return {};
        string note;
        if (settled) note=to_string(settled)+say(" 个位置已按多站一致费用计算。"," 個位置已按多站一致費用計算。"," 枠は複数の資料が一致したコストで計算。");
        if (!Coverage()) note+=say("对照表尚未覆盖全部候选。","對照表尚未覆蓋全部候選。","比較用データには未掲載の候補があります。");
        if (!unresolved) {
            if (note.empty()) note=say("已选奇波的两份费用表一致。","已選奇波的兩份費用表一致。","選んだキボのコストは両資料で一致。");
            return "<p class=fee-check>"+note+"</p>";
        }
        auto select=[&](int key,string name,int amount) {
            auto updated=v;updated[17]=key;
            return Choice(DraftURL("duel",updated),name+" · "+to_string(amount),GuideCost()==(key==2));
        };
        return "<div class=fee-check><span>"+note+to_string(unresolved)+
            say(" 个位置待核对，仅切换这些位置的费用。"," 個位置待核對，僅切換這些位置的費用。"," 枠は未確定です。該当する枠のみ切り替えます。")+
            "</span><nav class=atlas-links>"+select(2,"Ennead",ref)+select(1,"X-Zero-L",raw)+"</nav></div>";
    }
    string BattleScope() const {
        const bool jp=BattleJP();
        return (jp?"JP "s:"CN "s)+Revision(jp)+(f.region=="global"?
            say(" · 仅供国际服对照"," · 僅供國際服對照"," · グローバル版の参考用"):""s);
    }
    // The numbers come from the server edition. Look up translations by ID,
    // never reassign a role or element when changing the reading language.
    string BattleLabel(combat::Group group,int id,bool note=false) const {
        for (int version:{lang==2?1:0,BattleJP()?1:0}) {
            const auto& book=data.battles[version];if (!book) continue;
            const auto& names=!note?book->names[group]:group==combat::Arena?book->arenaNotes:book->roleNotes;
            auto it=names.find(id);
            if (it!=names.end() && !it->second.empty()) return Ink(it->second);
        }
        return note?""s:"#"+to_string(id);
    }
    template<class Sequence> string BattleList(combat::Group group,const Sequence& codes) const {
        string result;
        for (auto n:codes) {
            auto label=Escape(BattleLabel(group,n));
            if (!result.empty()) result+=" · ";
            result+=label;
        }
        return result;
    }
    string DraftURL(string_view mode,const CombatFields& v,string_view anchor="estimate") const {
        auto next=f;
        next.entry=next.atlasPick=0;next.page=1;next.reference.clear();next.collection.clear();next.q.clear();
        next.book="tools";next.plan={};next.plan.mode=mode;
        next.plan.values=v;next.plan.calculated=true;
        auto url=AtlasUrl(next,"tools",0,true);
        url.replace(url.rfind('#')+1,string::npos,anchor);
        return url;
    }
    string SquadName() const {return say("自由配队","自由組隊","編成シミュレーター");}
    string DuelName() const {return say("奇波对决","奇波對決","キボファイト");}
    string BattleJump(int id) const {
        auto* book=Battles();
        if (!book) return {};
        auto plan=toolbox::Initial(toolbox::squad);
        bool pet=book->pets.contains(id);
        if (!pet && !book->heroes.contains(id) && !book->spirits.contains(id)) return {};
        int kind=pet?1:book->spirits.contains(id)?2:0;
        plan[kind]=id;
        string out=Choice(DraftURL("squad",plan),SquadName()+" →",false)+MemberMarks(id);
        if (!pet) out+=StrikeLink(kind==2?"anima":"hero",id);
        if (pet) {
            auto arena=toolbox::Initial(toolbox::duel);arena[0]=id;
            out+=LeaguePetLinks(id);
            out+=Choice(DraftURL("duel",arena),DuelName()+" · "+to_string(Fee(id,book->pets.at(id)))+
                say(" 费"," 費"," コスト")+" →",false);
        }
        return out;
    }
    string Companion(int id,bool icon=true) const {
        if (!web::heroes::detail::Anima(id)) return Member(id,icon);
        auto image=icon?Photo(web::heroes::detail::Image(data.heroes,id,false),48):""s;
        return "<a class=teammate href=\""+AtlasUrl(f,"anima",id)+"\">"+image+
            "<span>"+Escape(MemberTitle(id))+"</span></a>";
    }
    static bool HasCode(const combat::Codes& ids,int key) {
        return !key || std::find(ids.begin(),ids.end(),key)!=ids.end();
    }
    ListByName CombatOptions(const CombatBook& b,int kind,bool arena=false) const {
        ListByName result;
        if (kind==2) {
            for (auto [id,job]:b.spirits)
                result.emplace_back(MemberTitle(id)+(job?" · "+BattleLabel(combat::Profession,job):""s),id);
        } else for (auto& [id,unit]:kind?b.pets:b.heroes) {
            auto title=MemberTitle(id);
            if (kind) {
                auto* pet=atlas::Find(data.pets,id,BattleJP()?"jp":"cn");
                title+=" · "+(pet && !pet->number.empty()?Confirmed("kibo",id,"dex",pet->number):"#"+to_string(id));
                if (arena) title=to_string(Fee(id,unit))+" · "+title;
            } else title+=" · "+BattleLabel(combat::Profession,unit.career);
            result.emplace_back(title,id);
        }
        std::sort(result.begin(),result.end());
        return result;
    }
    string DraftSelect(string_view field,int value,const string& text,const ListByName& list,
                       const string& hint={},bool zero=true) const {
        auto out="<label><span>"+text+"</span><select name=\""+string(field)+"\">";
        if (zero) out+="<option value=0>"+(hint.empty()?say("未选择","未選擇","未選択"):hint)+"</option>";
        bool found=!value && zero;
        for (const auto& [name,id]:list) {
            if (id==value) found=true;
            out+="<option value="+to_string(id)+(value==id?" selected"s:""s)+">"+Escape(name)+"</option>";
        }
        if (!found) out+="<option selected value="+to_string(value)+">#"+to_string(value)+" · "+
            say("待核对","待核對","未確認")+"</option>";
        return out+"</select></label>";
    }
    ListByName BattleNames(const CombatBook& b,combat::Group type,int first=1,int last=99999) const {
        ListByName labels;
        for (const auto& [id,name]:b.names[type])
            if (id>=first && id<=last) labels.emplace_back(BattleLabel(type,id),id);
        return labels;
    }
    string DraftFacts(const combat::Unit& u,bool arena=false) const {
        auto tags=arena?BattleList(combat::Arena,u.arena):BattleList(combat::Role,u.roles);
        return "<small>"+BattleList(combat::Element,u.elements)+(u.career?" · "+Escape(BattleLabel(combat::Profession,u.career))+
            " · "+Escape(BattleLabel(combat::Weapon,u.weapon)):""s)+"</small><span>"+tags+"</span>";
    }
    string BattleDetails(int id) const {
        auto* b=Battles();
        if (!b) return {};
        const bool pet=b->pets.contains(id);
        if (!pet && !b->heroes.contains(id)) return {};
        const auto& u=(pet?b->pets:b->heroes).at(id);
        string out="<details class=atlas-skill><summary>"+say("战斗定位","戰鬥定位","戦闘の役割")+" · "+
            BattleList(combat::Role,u.roles)+"</summary><p class=atlas-meta>"+BattleScope()+"</p><dl class=atlas-facts>";
        if (u.weapon) out+=Summary(say("武器","武器","武器"),Escape(BattleLabel(combat::Weapon,u.weapon)));
        out+=Summary(say("属性","屬性","属性"),BattleList(combat::Element,u.elements));
        for (auto key:u.roles) out+=Summary(Escape(BattleLabel(combat::Role,key)),Escape(BattleLabel(combat::Role,key,true)));
        if (pet) {
            out+=Summary(DuelName(),to_string(Fee(id,u))+say(" 费"," 費"," コスト")+FeeSources(id,u));
            for (auto key:u.arena) out+=Summary(Escape(BattleLabel(combat::Arena,key)),Escape(BattleLabel(combat::Arena,key,true)));
        }
        return out+"</dl><nav class=atlas-links>"+BattleJump(id)+"</nav></details>";
    }
    string Matrix(const CombatBook& b,const std::set<int>& live,bool arena,int against,int secondary=0) const {
        auto& grid=arena?b.duel:b.world;
        const auto compare=GroupElementLink(live,arena,against,secondary);
        auto elem=[&](int n){return Escape(BattleLabel(combat::Element,n));};
        string out;
        if (!arena && secondary && secondary!=against && grid.contains(secondary)) {
            if (!against) against=secondary;
            else if (grid.contains(against)) {
                std::map<int,std::set<int>,std::greater<>> combined;
                for (auto& [e,r]:grid) if (e) combined[r.at(against)+r.at(secondary)].insert(e);
                out+="<h4>"+elem(against)+" + "+elem(secondary)+"</h4><dl class=atlas-facts>";
                for (auto& [ratio,ids]:combined)
                    out+=Summary(Decimal(100.+ratio/100.,ratio%100?2:0)+"%",BattleList(combat::Element,ids));
                out+="</dl><p class=atlas-meta>"+say("双属性对手按两项增减值相加。","雙屬性對手依兩項增減值相加。",
                    "複数属性の相手には両方の補正を加算します。")+
                    " "+Attribution("https://azupuro.com/elements/","アズプロ.com")+"</p>";
                against=0;
            }
        }
        if (against && grid.contains(against)) {
            std::set<int> plus,minus;
            for (int e:live) {
                auto v=grid.at(e).at(against);
                if (v>0) plus.insert(e);
                if (v<0) minus.insert(e);
            }
            auto line=[&](const std::set<int>& vals){return vals.empty()?say("无","無","なし"):BattleList(combat::Element,vals);};
            out+="<h4>"+say("面对","面對","相手の属性　")+elem(against)+"</h4><dl class=atlas-facts>"+
                Summary(say("有利属性","有利屬性","有利"),line(plus))+Summary(say("不利属性","不利屬性","不利"),line(minus))+"</dl>";
        }
        out+="<nav class=atlas-links>"+compare+"</nav>";
        out+="<details class=\"atlas-skill draft-matrix\"><summary>"+(arena?DuelName():say("野外战斗","野外戰鬥","フィールド戦闘"))+
            " · "+say("属性克制","屬性克制","属性相性")+"</summary><p class=atlas-meta>"+
            say("行是攻击属性，列是对方属性。高亮为已选队员的属性。数值只表示单一属性对照，不含技能、装备、等级和双属性叠加。",
                "列為攻擊屬性，欄為對方屬性。標示為已選隊員屬性。僅比較單一屬性，不含技能、裝備、等級和雙屬性疊加。",
                "行が攻撃側、列が相手の属性です。選択済みの行を強調します。単一属性間の相性のみで、スキル・装備・レベル・複数属性の補正は含みません。")+
            "</p><div tabindex=0 role=region aria-label=\""+say("属性克制","屬性克制","属性相性")+"\"><table><thead><tr><th scope=col>"+
            say("攻击","攻擊","攻撃")+"</th>";
        for (auto& [key,v]:grid) if (key) out+="<th scope=col>"+elem(key)+"</th>";
        out+="</tr></thead><tbody>";
        for (auto& [key,row]:grid) if (key) {
            out+="<tr"+(live.contains(key)?" class=in-line"s:""s)+"><th scope=row>"+elem(key)+"</th>";
            for (auto [dest,n]:row) if (dest) out+="<td class=\""+(n>0?"adv"s:n<0?"weak"s:"even"s)+
                (dest==against?" marked"s:""s)+"\">"+(n?(n>0?"+"s:""s)+Decimal(n/100.,n%100?2:0)+"%":"·"s)+"</td>";
            out+="</tr>";
        }
        return out+"</tbody></table></div></details>";
    }
