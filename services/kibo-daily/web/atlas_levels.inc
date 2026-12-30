    // Link by the public scene key and edition. The JP reference is kept
    // explicit where the Chinese Wiki has no per-level figures of its own.
    std::size_t LevelSite() const {
        if (lang==3) return journey::TierEN;
        if (lang<2 && !data.journey.shelf[journey::TierJP]) return journey::TierEN;
        return journey::TierJP;
    }
    bool EditionVisible(std::size_t i) const {
        if (journey::TierSource(i)) return i==LevelSite();
        if (journey::GoodsSource(i)) return i==SaleEdition();
        for (auto first:{journey::RanchJP,journey::StarsJP,journey::LibraryJP}) {
            const auto jp=std::size_t(first),en=jp+1;
            if (i!=jp && i!=en) continue;
            return i==((lang==3 && data.journey.shelf[en]) || !data.journey.shelf[jp]?en:jp);
        }
        return journey::Available(i,language);
    }
    const journey::Entry* Family(string_view family) const {
        if (!family.empty()) if (auto& p=data.journey.shelf[lang])
            for (const auto& row:p->rows) if (row.key==family) return &row;
        return nullptr;
    }
    const journey::Entry* Level(string_view family,string_view label={}) const {
        if (family.empty()) return nullptr;
        if (auto& p=data.journey.shelf[LevelSite()])
            for (const auto& v:p->rows) if (v.group==family && (label.empty() || v.tag==label)) return &v;
        return nullptr;
    }
    string FamilyTitle(const journey::Entry& t) const {
        if (lang<2) if (const auto* f1=Family(t.group)) return f1->title;
        return t.title;
    }
    string OriginalTerm(const journey::Detail& d) const {
        using namespace journey;
        if (lang>=2) return d.label;
        if (d.role==Enemy && d.id && atlas::Find(data.pets,d.id,f.region)) return PetTitle(d.id);
        if (d.role==Material || d.role==Equipment) {
            auto kind=d.role==Material?library::Item:library::Gear;
            for (auto s:{"wiki","table"}) if (auto r=library::Find(Sheet(s),kind,d.id))
                if (!r->name.empty()) return TitleFor(kind,d.id,*r);
        }
        if (d.role==Ticket) switch (d.id) {
            case 2:return "尤尼";
            case 3:return Ink("体力");
            case 4:return "好感度";
            case 10:return Ink("星识经验");
            case 104:return Ink("往厄残影次数");
        }
        if (d.role==Note) {
            if (d.label=="依頼を完了する" || d.label=="Complete the Request") return Ink("完成委托");
            if (d.label=="全員生存してクリア" || d.label=="Clear With No One Downed") return Ink("全员存活通关");
            if (d.label.ends_with("秒以内にクリア")) {
                auto seconds=d.label.substr(0,d.label.find("秒"));
                if (library::detail::Positive(seconds)) return seconds+Ink(" 秒内通关");
            }
        }
        return d.label;
    }
    string LevelLinks(const journey::Entry& t) const {
        const auto idx=LevelSite();
        string out;
        auto* family=Family(t.group);
        if (family) out+=Choice(TravelLink(lang,*family),"← "+Escape(family->title),false);
        if (auto& p=data.journey.shelf[idx])
            for (const auto& row:p->rows) if (row.slug==t.slug) {
                auto label=Escape(row.tag);
                out+=Choice(TravelLink(idx,row),"<b>"+label+"</b><small>"+
                    Escape(row.details.front().value)+"</small>",row.key==t.key);
            }
        string extra;
        if (lang<2) if (auto& p=data.journey.shelf[journey::Routes])
            for (const auto& row:p->rows) if (row.title==t.group+" "+t.tag)
                extra=Choice(TravelLink(journey::Routes,row),"AzuPro Hub · "+say("对照","對照","比較"),false);
        auto explain=say("每箱至少获得 1 件的概率，不含活动加成。各项不能相加。",
            "每箱至少取得 1 件的機率，不含活動加成。各項不能相加。",
            "宝箱 1 個で 1 つ以上出る確率です。イベント補正は含まず、各項目は合算できません。");
        return "<nav class=level-links>"+out+"</nav><p class=atlas-meta>"+explain+
            (extra.empty()?""s:" · "+extra)+"</p>";
    }
    bool RelatedLevel(const journey::Entry& row) const {
        const auto& p=data.journey.shelf[LevelSite()];
        if (!p || query.empty()) return false;
        for (auto& t:p->rows) if (t.group==row.key) {
            if (Match(t.title) || Match(t.key) || Match(row.title+" "+t.tag)) return true;
            for (const auto& v:t.details) {
                if (v.role==journey::Note) continue;
                if ((v.id && Match(to_string(v.id))) || Match(v.label) || Match(OriginalTerm(v))) return true;
            }
        }
        return false;
    }
    static string DropId(const journey::Detail& d) {
        return (d.section=="@chest"?"claim-"s:"yield-"s)+to_string(d.role)+"-"+to_string(d.id);
    }
    string CompareLevels(const journey::Entry& t) const {
        const auto idx=LevelSite();
        const auto& p=data.journey.shelf[idx];
        if (!p) return {};
        // A currency and an item can have the same number. The cost of
        // claiming a chest must not share a row with one of its rewards.
        std::vector<const journey::Entry*> tiers;
        std::map<string,std::vector<const journey::Detail*>> rows;
        std::vector<string> order;
        for (const auto& row:p->rows) if (row.slug==t.slug) tiers.push_back(&row);
        if (tiers.size()<2) return {};
        string head,body;
        std::vector<string> links;
        for (std::size_t i=0;i<tiers.size();++i) {
            const auto& r=*tiers[i];
            auto url=TravelLink(idx,r);
            head+="<th scope=col>"+Choice(url,"<b>"+Escape(r.tag)+"</b> "+Escape(r.details.front().value),r.key==t.key)+"</th>";
            if (const auto hash=url.find('#');hash!=url.npos) url.erase(hash);
            links.push_back(url+"#");
            for (const auto& d:r.details) if (d.section=="@loot" || (d.section=="@chest" && d.id)) {
                auto key=DropId(d);
                auto [it,added]=rows.try_emplace(key,tiers.size(),nullptr);
                if (added) order.push_back(key);
                if (it->second[i]) return {};
                it->second[i]=&d;
            }
        }
        if (order.empty()) return {};
        for (const auto& key:order) {
            const auto& cells=rows.at(key);
            const auto* first=*std::find_if(cells.begin(),cells.end(),[](auto* v){return v!=nullptr;});
            body+="<tr><th scope=row>";
            if (first->section=="@chest") body+="<small>"+say("消耗","消耗","消費")+"</small>";
            body+=JourneyEntity(idx,*first)+"</th>";
            for (std::size_t i=0;i<tiers.size();++i) {
                const auto* d=cells[i];
                if (!d) {body+="<td>—</td>";continue;}
                auto sep=d->value.find(" · ");
                auto s=Escape(d->value.substr(0,sep));
                if (sep!=string::npos) s+="<small>"+Escape(d->value.substr(sep+string_view(" · ").size()))+"</small>";
                body+="<td><a href=\""+links[i]+key+"\">"+s+"</a></td>";
            }
            body+="</tr>";
        }
        auto heading=say("比较各档掉落","比較各檔掉落","難易度別のドロップ比較");
        return "<details class=\"atlas-skill compare-levels\"><summary>"+heading+
            " · "+to_string(tiers.size())+"</summary><div class=level-grid data-columns="+to_string(tiers.size())+" tabindex=0 role=region aria-label=\""+heading+
            "\"><table><thead><tr><th scope=col>"+Label("item")+"</th>"+head+"</tr></thead><tbody>"+body+
            "</tbody></table></div><p class=atlas-meta>"+say(
                "点数量查看对应一档。— 表示来源没有列出。","點數量查看對應檔位。— 表示來源沒有列出。",
                "個数を選ぶと該当の難易度に移動します。— は出典に未掲載です。")+"</p></details>";
    }
