#pragma once

#include "atlas_text.hpp"

namespace kibo::web::heroes::detail {

// skill_entry stores single rate parameters as fractions, multi-part
// rates with their own percent marks, and flat charge in whole units.
inline Text AnimaEffect(const Skill& skill,std::size_t step) {
    if (step>=skill.effects.size()) return {};
    auto text=skill.effects[step];
    if (!text.starts_with("0.") || text.size()<=2 || text.find_first_not_of("0123456789",2)!=Text::npos)
        return text;
    text.erase(0,2);
    if (text.size()==1) text+='0';
    if (text.size()>2) {
        text.insert(2,".");
        while (text.ends_with('0')) text.pop_back();
        if (text.ends_with('.')) text.pop_back();
    }
    if (text[0]=='0') text.erase(0,1);
    return text+"%";
}
inline const Seed* Fallback(int id) {
    auto it=std::find_if(std::begin(Seeds),std::end(Seeds),[&](auto& s){return s.id==id;});
    return it==std::end(Seeds) ? nullptr : it;
}
inline const Page* Game(const Book& book,View region,int id) {
    auto* sheet=region=="jp" ? book.jp.get() : region=="cn" ? book.cn.get() : nullptr;
    if (!sheet) return nullptr;
    auto it=sheet->rows.find(id);
    return it==sheet->rows.end() ? nullptr : &it->second;
}
inline const Guide* SourceAt(const Book& book,std::size_t i,int id) {
    if (i>=book.sources.size() || !book.sources[i]) return nullptr;
    const auto& rows=book.sources[i]->rows;
    auto it=rows.find(id==199002 && i<4 ? 199001 : id);
    return it==rows.end() ? nullptr : &it->second;
}

struct Words {
    View lang;
    Text operator()(View cn,View tw,View ja,View en) const {
        return Text(lang=="ja-JP" ? ja : lang=="zh-TW" ? tw : lang=="en-US" ? en : cn);
    }
};
inline Text Name(const Book& book,int id,View language,View region) {
    auto* seed=Fallback(id);
    auto* game=Game(book,language=="ja-JP" ? "jp" : language.starts_with("zh-") ? "cn" : region,id);
    auto* tw=SourceAt(book,Anima(id) ? 9 : 5,id);
    auto* en=SourceAt(book,Anima(id) ? 2 : 0,id);
    if (language=="zh-TW" && tw) return tw->name;
    if (language=="en-US") {
        if (en) return en->name;
        if (seed) return Text(seed->en);
    }
    if (game) return language=="zh-TW" ? Traditional(game->name) : game->name;
    auto local=SourceAt(book,(Anima(id)?8:4)+(language=="ja-JP"?2:0),id);
    if (local) return language=="zh-TW" ? Traditional(local->name) : local->name;
    if (seed) return language=="zh-TW" ? Traditional(seed->cn) : Text(language=="ja-JP" ? seed->jp : seed->cn);
    return "#"+std::to_string(id);
}
inline Text Image(const Book& book,int id,bool large) {
    if (auto* g=SourceAt(book,Anima(id) ? 2 : 0,id); g && id!=199002) return Asset(id,g->art,large,g->useIcon);
    if (auto* seed=Fallback(id)) return Asset(id,seed->art,large,seed->useIcon);
    return {};
}
inline Text Escape(View s) {
    Text out;
    for (auto c : s) {
        if (c=='&') out+="&amp;";
        else if (c=='<') out+="&lt;";
        else if (c=='>') out+="&gt;";
        else if (c=='"') out+="&quot;";
        else out+=c;
    }
    return out;
}
inline Text Fold(View s) {
    Text out(s);
    for (auto& c : out) if (c>='A' && c<='Z') c=static_cast<char>(c-'A'+'a');
    return out;
}
inline Text SkillNames(const Book& book,int id) {
    if (id==199002) id=199001;
    auto list=[](const Json& skills) {
        Text out;
        for (const auto& row : skills) Append(out,row.at(1).get_ref<const Text&>());
        return out;
    };
    if (auto it=book.english.find(id);it!=book.english.end()) return list(it->second->skills);
    // Search the small name index, without parsing the entire catalog on every keystroke.
    static const auto names=[&list] {
        std::map<int,Text> result;
        for (const auto& seed : EnglishSeeds) {
            auto entry=Json::parse(seed.data,nullptr,false);
            if (entry.is_array() && entry.size()==6) result.emplace(seed.id,list(entry.at(3)));
        }
        return result;
    }();
    return Find(names,id);
}
inline Text Day(std::int64_t time) {
    using namespace std::chrono;
    auto date=year_month_day{floor<days>(sys_seconds{seconds{time}})};
    auto two=[](unsigned n){return std::to_string(n+100).substr(1);};
    return std::to_string(int(date.year()))+"-"+two(unsigned(date.month()))+"-"+two(unsigned(date.day()));
}
inline Text Attribution(View,View name) {
    return "<small class=source-credit>"+Escape(name)+"</small>";
}
inline Text EnglishSection(const Book& book,int id,View region,Words say) {
    auto data=Facts(book,id);
    if (!data) return "<p>"+say("英文技能详情未收录","英文技能詳情未收錄",
        "英語のスキル詳細は未収録です","English skill details unavailable")+"</p>";
    const bool anima=Anima(id);
    auto url=EnglishUrl(id,data->slug);
    Text out="<details class=atlas-skill";
    if (say.lang=="en-US" || (region=="global" && say.lang.empty())) out+=" open";
    out+="><summary>"+say("英文技能和成长资料","英文技能和成長資料","英語版のスキル・成長資料",
        "Skills and growth in English")+" · Ennead</summary>";
    out+="<p class=atlas-meta>"+Attribution(url,"Ennead · English")+" · build "+std::to_string(data->build)+
        " · "+Day(data->read)+" UTC</p><div lang=en>";
    auto text=[](const Json& row,int i){return Escape(row.at(i).get_ref<const Text&>());};
    for (const auto& row : data->skills) {
        const auto icon=SkillAsset(anima,row.at(3).get_ref<const Text&>());
        out+="<article><h4><img alt=\"\" width=32 height=32 loading=lazy referrerpolicy=no-referrer src=\""+
            icon+"\"> "+text(row,1)+"</h4>";
        Text facts=text(row,2);
        if (row.at(4)>1) Append(facts,"Lv. 1–"+row.at(4).dump());
        if (row.at(5)>0) Append(facts,"Ascension "+row.at(5).dump());
        if (row.at(6)>0) Append(facts,"Cooldown "+row.at(6).dump()+" s");
        if (row.at(7)>0) Append(facts,"Charges "+row.at(7).dump()+
            (row.at(8)>0 ? " at grade "+row.at(8).dump() : ""));
        if (row.at(9)>0) Append(facts,"After additional attack "+row.at(9).dump()+" s");
        out+="<p>"+facts+"</p>";
        if (anima && !text(row,10).empty() && !text(row,11).empty())
            out+="<p>Skill parameters · Lv. 1 · "+text(row,10)+" → Lv. "+row.at(4).dump()+" · "+text(row,11)+"</p>";
        out+="</article>";
    }
    out+="<h4>Base stats</h4>";
    for (const auto& row : data->stats) {
        out+="<p>"+text(row,0)+(row.at(4).get<bool>() ? " (estimated)" : "")+" · ";
        if (row.at(3)==1) out+=text(row,1);
        else out+="Lv. 1 · "+text(row,1)+" → Lv. "+row.at(3).dump()+" · "+text(row,2);
        out+="</p>";
    }
    if (!data->breaks.empty()) {
        out+="<h4>Limit breaks</h4>";
        for (const auto& row : data->breaks)
            out+="<p>Rank "+text(row,0)+" · Level cap "+text(row,1)+" · Uni "+text(row,2)+
                " · Player level "+text(row,3)+"</p>";
    }
    return out+"</div></details>";
}
} // namespace kibo::web::heroes::detail

namespace kibo::web::heroes {

inline std::vector<Item> List(const Book& book,bool anima,std::string_view language,
                              std::string_view query={},std::string_view region={}) {
    using namespace detail;
    if (region.empty()) region=language=="en-US" ? "global" : language=="ja-JP" ? "jp" : "cn";
    if (region!="jp" && region!="cn" && region!="global") return {};
    std::set<int> ids;
    auto sheet=region=="jp" ? book.jp : region=="cn" ? book.cn : nullptr;
    if (sheet) {
        for (const auto& [id,page] : sheet->rows) if (Anima(id)==anima) ids.insert(id);
    } else {
        for (auto& seed : Seeds) if (Anima(seed.id)==anima) ids.insert(seed.id);
        if (region=="global" && book.sources[anima ? 2 : 0])
            for (const auto& [id,g] : book.sources[anima ? 2 : 0]->rows) ids.insert(id);
    }
    const auto needle=Fold(query);
    std::vector<Item> result;
    for (auto id : ids) {
        auto name=Name(book,id,language,region);
        if (!needle.empty()) {
            Text search=name+" "+std::to_string(id);
            if (auto* seed=Fallback(id)) for (auto n:{seed->cn,seed->jp,seed->en,seed->slug}) Append(search,n);
            for (std::size_t i=0;i<book.sources.size();++i)
                if (auto* g=SourceAt(book,i,id)) Append(search,g->name);
            for (auto lang:{"cn","jp"}) if (auto* p=Game(book,lang,id)) {
                for (const auto& skill : p->skills) Append(search,skill.name);
                Append(search,p->primary);Append(search,p->secondary);Append(search,p->role);
            }
            Append(search,SkillNames(book,id));
            if (Fold(search).find(needle)==Text::npos) continue;
        }
        if (id==199001 || id==199002) name+=id==199001 ? " ♀" : " ♂";
        result.push_back({id,std::move(name),Image(book,id,false)});
    }
    return result;
}

inline std::string Notes(const Book& book,bool anima,std::string_view region,std::string_view language) {
    using namespace detail;
    const Words say{language};
    constexpr View names[]={"简体中文","繁體中文","日本語","English"};
    const unsigned first=language=="zh-TW" ? 1 : language=="ja-JP" ? 2 : language=="en-US" ? 3 : 0;
    Text out;
    auto sheet=region=="cn" ? book.cn : region=="jp" ? book.jp : nullptr;
    for (unsigned k=0;k<4;++k) {
        auto lang=(first+k)%4;
        auto idx=(anima ? 8 : 4)+lang;
        const auto& site=book.sources[idx];
        if (!site) continue;
        Text list;
        for (const auto& name : site->unlinked) Append(list,name);
        for (const auto& [id,g] : site->rows) {
            if (sheet ? sheet->rows.contains(id) : Fallback(id)!=nullptr) continue;
            Append(list,g.name+" #"+std::to_string(id));
        }
        if (!list.empty()) out+="<p>"+Attribution(Urls[idx],Text(names[lang]))+" · "+Escape(list)+"</p>";
    }
    if (out.empty()) return {};
    return "<details class=atlas-skill><summary>"+say("Wiki 另有收录，尚未匹配游戏编号",
        "Wiki 另有收錄，尚未匹配遊戲編號","Wiki 掲載分・ゲームとの照合待ち",
        "Additional Wiki listings without a matching game entry")+"</summary>"+out+"</details>";
}

// Public CN hero cards and JP Anima pages use 4/5 and 3/4/5 stars.
// Their catalogue and XP keys are zero-based. Keep the XP lookup unchanged.
inline int Stars(bool anima,int rank) {
    return rank>=(anima?2:3) && rank<=4 ? rank+1 : 0;
}

template<class Materials>
inline std::string Render(const Book& book,bool anima,int id,std::string_view region,std::string_view language,
                          std::string_view ui,std::string_view theme,Materials materials,std::string_view verifiedStars={}) {
    using namespace detail;
    using std::to_string;
    if (!Id(id) || Anima(id)!=anima || (region!="jp" && region!="cn" && region!="global")) return {};
    const Words say{language};
    const View languageRegion=language=="ja-JP" ? "jp" : language.starts_with("zh-") ? "cn" : region;
    const View sourceRegion=region=="global"?languageRegion:region;
    const auto* page=Game(book,sourceRegion,id);
    const auto* labelsPage=Game(book,languageRegion,id);
    if (!labelsPage) labelsPage=page;
    auto translated=[&](View text) { return language=="zh-TW" ? Traditional(text) : Text(text); };
    const auto* seed=Fallback(id);
    const auto* english=SourceAt(book,anima ? 2 : 0,id);
    if (!page && !seed && !english) return {};
    auto title=Name(book,id,language,region);
    auto missing=say("未收录","未收錄","未収録","Not documented");
    auto media=Image(book,id,true);
    Text out="<section class=atlas-focus>";
    if (!media.empty()) out+="<figure class=atlas-media><img alt=\""+Escape(title)+
        "\" loading=\"lazy\" decoding=\"async\" referrerpolicy=\"no-referrer\" src=\""+media+"\"></figure>";
    out+="<div><h2>"+Escape(title)+" · #"+to_string(id)+"</h2>";
    if (id==199001 || id==199002)
        out+="<p>"+say("两位主角共用攻略条目，游戏表分开。","兩位主角共用攻略條目，遊戲表分開。",
            "主人公の攻略ページは共通です。ゲームのデータは個別です。",
            "The two protagonists share a guide page and have separate game records.")+"</p>";
    if (page) {
        Text info;
        Append(info,labelsPage->role);Append(info,labelsPage->primary);
        if (labelsPage->primary!=labelsPage->secondary) Append(info,labelsPage->secondary);
        out+="<p class=atlas-meta>"+Escape(translated(info));
        if (!verifiedStars.empty()) out+=" · "+Escape(verifiedStars)+"★";
        else if (int stars=Stars(anima,page->rarity)) out+=" · "+to_string(stars)+"★";
        out+="</p>";
    }
    Text labels;
    if (seed) {
        auto* cn=Game(book,"cn",id);
        auto* jp=Game(book,"jp",id);
        Append(labels,"CN "+Escape(cn ? View(cn->name) : seed->cn));
        Append(labels,"JP "+Escape(jp ? View(jp->name) : seed->jp));
        Append(labels,"EN "+Escape(english ? View(english->name) : seed->en));
    }
    out+="<p class=atlas-meta>"+labels+"</p></div></section>";
    const auto original=say("资料对照","資料對照","資料の比較","Guide comparisons");
    out+="<details class=atlas-skill><summary>"+original+"</summary>";
    for (int k=0;k<2;++k) {
        bool jp=language=="ja-JP" ? k==0 : k==1;
        auto index=(anima ? 2 : 0)+(jp ? 1 : 0);
        auto* guide=SourceAt(book,index,id);
        Text slug=guide ? guide->slug : seed ? Text(seed->slug) : "";
        if (!Slug(slug)) continue;
        Text info=guide ? guide->name : Text(jp ? seed->jp : seed->en);
        if (guide) {
            Append(info,guide->element);Append(info,guide->role);Append(info,guide->extra);
            Append(info,Day(book.sources[index]->read));
        }
        out+="<p>"+Attribution(Text(Urls[index])+"/"+slug,jp ? "Ennead · 日本語" : "Ennead · English")+" · "+Escape(info)+"</p>";
    }
    constexpr View names[]={"简体中文","繁體中文","日本語","English"};
    constexpr View paths[]={"zh-cn","zh-tw","ja","en"};
    unsigned start=language=="zh-TW" ? 1 : language=="ja-JP" ? 2 : language=="en-US" ? 3 : 0;
    for (unsigned n=0;n<4;++n) {
        unsigned lang=(start+n)%4;
        auto idx=(anima ? 8 : 4)+lang;
        auto* guide=SourceAt(book,idx,id);
        Text url=Urls[idx];
        if (!anima && guide) url="https://azurpromiliawiki.net/"+Text(paths[lang])+"/c/"+to_string(id)+"/";
        out+="<p>"+Attribution(url,"Azur Promilia Wiki · "+Text(names[lang]))+" · ";
        if (guide) {
            Text text=guide->name;
            Append(text,guide->extra); Append(text,Day(book.sources[idx]->read));
            out+=Escape(text);
        } else out+=missing;
        out+="</p>";
    }
    if (anima) out+="<p>"+say("Wiki 灵子详情请在列表中选中同名条目。","Wiki 靈子詳情請在清單中選中同名條目。",
        "Wiki の一覧で同じ名前を選ぶと詳細を確認できます。","Select the matching name in the Wiki list to see its details.")+"</p>";
    out+="</details>"+EnglishSection(book,id,region,say);
    if (!page) return out+"<p>"+say("该服未读取到养成和技能表，暂列公开攻略资料。",
        "該服未讀取到養成及技能表，暫列公開攻略資料。","このサーバーの育成・スキルデータは未取得です。公開攻略のみ表示します。",
        "No game tables for this server. Only public guide information is available.")+"</p>";
    const auto& sheet=sourceRegion=="jp" ? *book.jp : *book.cn;
    auto source=Text("https://github.com/X-Zero-L/AzurPromiliaData/tree/main/")+(sourceRegion=="jp" ? "JP" : "CN")+"/tables";
    out+="<p class=atlas-meta>"+Attribution(source,sourceRegion=="jp" ? "AzurPromiliaData · JP" : "AzurPromiliaData · CN")+
        " · "+say("读取于","讀取於","取得日","Retrieved")+" "+Day(sheet.read)+" UTC</p>";
    out+="<h3>"+say("技能与成长","技能與成長","スキルと成長","Skills and growth")+"</h3>";
    for (const auto& skill : page->skills) {
        auto other=std::find_if(labelsPage->skills.begin(),labelsPage->skills.end(),[&](auto& x){return x.id==skill.id;});
        auto& local=other==labelsPage->skills.end()?skill:*other;
        auto icon=SkillAsset(anima,skill.icon);
        out+="<details class=atlas-skill><summary>";
        if (!icon.empty()) out+="<img width=32 height=32 alt=\"\" loading=lazy referrerpolicy=no-referrer src=\""+icon+"\"> ";
        out+=(local.name.empty() ? missing : Escape(translated(local.name)))+
            " · #"+to_string(skill.id)+"</summary><p>"+
            (local.labels.empty() ? missing : Escape(translated(local.labels)))+"</p>";
        for (std::size_t i=0;i<skill.values.size();++i) {
            Text value=skill.values[i];
            std::replace(value.begin(),value.end(),'|','/');
            out+="<p>Lv. "+to_string(i+1)+" · ";
            if (anima) {
                auto effect=AnimaEffect(skill,i);
                out+=say("共鸣效果","共鳴效果","共鳴効果","Resonance")+" "+(effect.empty()?missing:Escape(effect));
                if (!value.empty()) out+=" · "+say("等级表参数","等級表參數","レベル表の値","Level table")+" "+Escape(value);
            } else out+=value.empty()?missing:Escape(value);
            if (skill.cooldown[i]) out+=" · "+say("冷却","冷卻","クールタイム","Cooldown")+" "+to_string(skill.cooldown[i])+" ms";
            if (skill.energy[i]) out+=" · SP "+to_string(skill.energy[i]);
            if (skill.gold[i]) out+=" · "+say("升级消耗","升級消耗","強化費用","Upgrade cost")+" "+to_string(skill.gold[i]);
            out+="</p>";
        }
        out+="</details>";
    }
    for (bool rank : {false,true}) {
        Text label=rank ? (anima ? say("灵子突破","靈子突破","アニマの突破","Anima rank") :
            say("星赐临阶与符文","星賜臨階與符文","段階とルーン","Talent ranks and runes")) :
            (anima ? say("灵子阶级与技能等级","靈子階級與技能等級","段階とスキルレベル","Anima grades and skill levels") :
            say("定弦材料","定弦材料","段階別の素材","Grade materials"));
        out+="<details class=atlas-skill><summary>"+label+"</summary>";
        if (anima && rank && std::none_of(page->ranks.begin(),page->ranks.end(),[](auto& s){return !s.items.empty();}))
            out+="<p>"+say("突破材料栏为空，消耗以游戏内为准。","突破材料欄為空，消耗以遊戲內為準。",
                "突破素材の欄は空です。必要な素材はゲーム内で確認してください。",
                "The material field is empty. Check the game for requirements.")+"</p>";
        for (const auto& s : rank ? page->ranks : page->grades) {
            Text line="#"+to_string(s.step);
            auto& labelsForStep=rank?labelsPage->ranks:labelsPage->grades;
            auto labelAt=std::find_if(labelsForStep.begin(),labelsForStep.end(),[&](auto& x){return x.step==s.step;});
            Append(line,labelAt==labelsForStep.end()?s.name:labelAt->name);
            if (s.level) Append(line,(rank && anima ? say("等级上限","等級上限","レベル上限","Level cap") :
                rank ? say("角色等级","角色等級","キャラLv.","Character level") :
                say("技能等级","技能等級","スキルLv.","Skill level"))+" "+to_string(s.level));
            if (s.condition) Append(line,(anima ? say("星识等级","星識等級","星識レベル","Account level") :
                say("世界等级","世界等級","世界ランク","World level"))+" "+to_string(s.condition));
            if (s.coins) Append(line,say("货币消耗","貨幣消耗","費用","Currency cost")+" "+to_string(s.coins));
            out+="<p>"+Escape(translated(line));
            if (!s.items.empty()) out+=" · "+materials(s.items,sourceRegion);
            out+="</p>";
        }
        out+="</details>";
    }
    auto exp=sheet.exp.find(anima ? page->rarity : 0);
    if (exp!=sheet.exp.end()) {
        out+="<details class=atlas-skill><summary>"+(anima ? say("累计经验","累計經驗","累積経験値","Cumulative XP") :
            say("各级经验表值","各級經驗表值","レベル別の経験値","XP per level"))+"</summary>";
        for (std::size_t i=0;i<exp->second.size();++i) out+="<span>Lv. "+to_string(i+1)+" · "+to_string(exp->second[i])+"</span> ";
        out+="</details>";
    }
    for (int group : {1,2}) {
        const auto& refs=group==1 ? page->recommend : page->alternative;
        if (refs.empty()) continue;
        out+="<h3>"+say("推荐灵子","推薦靈子","おすすめアニマ","Recommended Anima")+" "+to_string(group)+"</h3>";
        for (int target : refs) if (Game(book,region,target))
            out+="<a href=\"/atlas?region="+Text(region)+"&amp;book=anima&amp;entry="+to_string(target)+
                "&amp;edition="+say("zh-CN","zh-TW","ja-JP","en-US")+"&amp;lang="+
                Text(ui=="ja-JP" || ui=="zh-TW" ? ui : "zh-CN")+
                (theme=="dark" || theme=="light" ? "&amp;theme="+Text(theme) : Text{})+
                "#entries\">"+Escape(Name(book,target,language,region))+"</a> ";
    }
    return out;
}
} // namespace kibo::web::heroes
