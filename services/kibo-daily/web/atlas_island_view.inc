    string IslandTitle() const {return say("港澳台手册","港澳台手冊","台湾・香港・マカオ版");}
    string IslandLabel(int n) const {
        auto& t=web::island::topics[n];
        return say(t.cn,t.tw,t.ja);
    }
    string IslandURL(int section,int group=0,string_view anchor="island") const {
        auto v=toolbox::Initial(toolbox::islandPlan);
        v[0]=section;v[1]=group;
        return DraftURL("island",v,anchor);
    }
    string IslandExtra(const readings::Note& n,const CombatFields& v) const {
        namespace lib=web::island;
        auto extra=lib::Gain(n,v[3],v[4]);
        auto currency=lib::Field(n,"額外星軌");
        if (!extra.valid || currency.empty()) return {};
        string note;
        if (extra.middle && lib::Field(n,"定弦獎勵").find("定弦 1 個")!=string_view::npos)
            note=" · "+say("定弦","定弦","定弦")+" × "+to_string(extra.middle);
        return "<p class=isle-extra><strong>+"+Format(extra.total)+" "+Escape(currency)+"</strong>"+note+
            "</p><small>"+say("首份","首份","初回")+" × "+to_string(extra.first)+"　2–7 × "+
            to_string(extra.middle)+"　8+ × "+to_string(extra.last)+"</small>";
    }
    string IslandField(string_view key,string_view value) const {
        auto* m=readings::GuideName(*data.matches,value,key);
        if (!m || (m->book!="kibo" && m->book!="hero" && m->book!="item" && m->book!="anima" && m->book!="gear"))
            return Escape(value);
        return Choice(AtlasUrl(f,m->book,m->id),Escape(value),false);
    }
    string IslandDesk() const {
        namespace lib=web::island;
        auto v=f.plan.calculated?f.plan.values:toolbox::Initial(toolbox::islandPlan);
        int section=v[0];
        auto& topic=lib::topics[section];
        const bool awards=section==lib::Rewards,spirits=section==lib::Spirits,extras=section==lib::Extras;
        int group=(awards && v[1]>=1 && v[1]<=3) || (spirits && v[1]>=4)?v[1]:0;
        string out="<section id=island><h2>"+IslandTitle()+" · "+IslandLabel(section)+"</h2>";
        if (!data.matches) return out+"<p>"+say("资料暂缺","資料暫缺","データ準備中")+"</p></section>";
        string rows;
        std::vector<const readings::Link*> records;
        std::array<int,lib::Count> totals{};
        std::array<int,7> groups{};
        std::array<std::int64_t,4> sums{};
        std::array<int,4> known{};
        auto search=web::heroes::detail::Fold(web::Traditional(f.q));
        std::set<string_view> seen;
        for (auto& l:data.matches->links) {
            if (l.site->key!="piglife" || !l.note || l.note->fields.empty() || !seen.insert(l.page->path).second) continue;
            int kind=lib::Section(l.page->path);
            if (!kind) continue;
            ++totals[kind];
            if (kind!=section) continue;
            auto& n=*l.note;
            auto tag=lib::Field(n,awards?"取得類別":"星級");
            for (int i=1;i<7;++i) if (tag==lib::groups[i]) ++groups[i];
            if (group && tag!=lib::groups[group]) continue;
            if (!query.empty() && !Match(l.words) && !Match(n.title)) {
                auto test=[&](string_view t) {
                    return web::heroes::detail::Fold(t).find(search)!=string::npos;
                };
                if (!test(n.title) && !test(l.page->path) && !std::any_of(n.fields.begin(),n.fields.end(),[&](auto& item){
                    return test(item.first) || test(item.second);})) continue;
            }
            records.push_back(&l);
        }
        if (section==lib::Tasks || section==lib::Encounters)
            std::sort(records.begin(),records.end(),[](auto* a,auto* b){return a->page->path<b->page->path;});
        if (v[2]==1 || v[2]==2) std::stable_sort(records.begin(),records.end(),[&](auto* a,auto* b){
            return v[2]==1?a->note->title<b->note->title:a->note->title>b->note->title;
        });
        if (v[2]==3) std::reverse(records.begin(),records.end());
        out+="<nav class=\"atlas-links isle-index\">";
        for (int i=1;i<lib::Count;++i)
            out+=Choice(IslandURL(i),IslandLabel(i)+" <small>"+to_string(totals[i])+"</small>",i==section);
        out+="</nav><p class=atlas-meta>"+say(
            "港澳台服繁中资料，保留游戏内原名。活动、卡池和售价请按对应版本查看。",
            "港澳台服繁中資料，保留遊戲內原名。活動、卡池與售價請依對應版本查看。",
            "台湾・香港・マカオ版の繁体字資料です。イベント・ガチャ・価格は各バージョンで確認してください。")+
            " · 豬窩</p><nav class=atlas-links>"+Choice(TaskURL(topic.link),TaskHeading(topic.link)+" →",false);
        if (awards || extras) out+=Choice(ToolAddress("observe"),ObserveTitle(),false);
        if (section==lib::Tasks || section==lib::Places) out+=Choice(ExploreBook(),RegionTitle(),false);
        if (section==lib::Creatures) out+=Choice(ToolAddress("catch"),CatchName(),false);
        if (section==lib::Banners || section==lib::Pools) out+=Choice(IslandURL(lib::Extras),IslandLabel(lib::Extras),false);
        if (section==lib::Skills || section==lib::Characters) out+=Choice(ToolAddress("squad"),SquadName(),false);
        if (section==lib::Spirits) out+=Choice(ToolAddress("fit"),FitTitle(),false);
        out+="</nav>";
        if (awards || spirits) {
            out+="<nav class=\"atlas-links isle-groups\">"+Choice(IslandURL(section),say("全部","全部","すべて")+" · "+to_string(totals[section]),!group);
            for (int i=awards?1:4;i<=(awards?3:6);++i)
                out+=Choice(IslandURL(section,i,"isle-results"),string(lib::groups[i])+" · "+to_string(groups[i]),i==group);
            out+="</nav>";
        }
        out+="<form method=get action=\"/atlas#isle-results\" class=tool-form>"+ToolInputs("island")+
            Hidden("part",to_string(section))+Hidden("subset",to_string(group))+"<div><label><span>"+
            say("查找名称或材料","尋找名稱或素材","名称・素材を検索")+"</span><input name=q type=search maxlength=64 value=\""+Escape(f.q)+
            "\"></label>"+DraftSelect("order",v[2],say("排序","排序","並び順"),{
                {say("原顺序","原順序","元の順序"),0},{say("名称升序","名稱升冪","名前の昇順"),1},
                {say("名称降序","名稱降冪","名前の降順"),2},{say("倒序","反向","逆順"),3}},{},false);
        if (extras) out+=ToolField(v,3,say("此前已得份数","已取得份數","取得済みの数"),toolbox::islandPlan)+
            ToolField(v,4,say("本次新增份数","本次新增份數","今回の追加数"),toolbox::islandPlan);
        out+="</div><div><button type=submit>"+(extras?say("计算","計算","計算"):say("筛选","篩選","絞り込む"))+
            "</button>"+Choice(IslandURL(section),say("重置","重設","リセット"),false)+"</div></form>";
        const bool list=section==lib::Tasks || section==lib::Encounters || awards;
        out+="<section id=isle-results class=agenda"+(list?" data-agenda=\"isle-"+Escape(f.region)+"-"+to_string(section)+"\"":""s)+
            "><h3>"+IslandLabel(section)+" · "+to_string(records.size())+" / "+to_string(totals[section])+"</h3>";
        if (records.empty()) return out+"<p>"+say("当前筛选没有结果","目前篩選沒有結果","該当なし")+"</p></section></section>";
        if (extras) out+="<p>"+say("每行按同一角色或同一灵子单独试算，列出新增份数跨过的奖励档位。",
            "每列按同一角色或同一靈子單獨試算，列出新增份數經過的獎勵級距。",
            "各行は同一のキャラ・アニマを入手した場合の個別の試算です。")+"</p>";
        if (section==lib::Tasks) out+="<p>"+say(
            "同名道具按交付步骤分别标记。送出再退回的物品只需准备一次，任选材料按任务要求挑一种。",
            "同名道具依交付步驟分開標記。送出後退還的物品只需準備一次，任選素材依任務需求選一種。",
            "同じ名前のアイテムでも手順ごとにチェックできます。返却される物は重複して用意する必要はありません。")+"</p>";
        for (auto* l:records) {
            auto& n=*l->note;
            auto address=string(l->site->origin)+l->page->path;
            auto token=to_string(ArticleNumber(address));
            string caption=Escape(n.title),link,content;
            if (l->object) {
                auto& obj=*l->object;
                auto name=obj.Name(lang);
                link=Choice(AtlasUrl(f,obj.book,obj.id),Label(obj.book)+
                    (name.empty() || name==n.title?""s:" · "+Escape(name)),false);
                if (obj.book=="kibo") link+=MapLinks(obj.book,obj.id);
            }
            if (section==lib::Tasks) {
                auto need=lib::Field(n,"需要準備");
                auto purpose=lib::Field(n,"用途");
                if (!purpose.empty()) caption+=" · "+Escape(purpose);
                while (!need.empty()) {
                    auto pos=need.find("、");
                    auto token=need.substr(0,pos);
                    content+="<p>"+IslandField("素材",token)+"</p>";
                    if (pos==need.npos) break;
                    need.remove_prefix(pos+string_view("、").size());
                }
            } else {
                string facts;
                for (auto& [k,val]:n.fields) {
                    if (awards) for (int i=0;i<4;++i) if (k==lib::currencies[i]) {
                        int amount=lib::Amount(val);
                        if (amount>=0) {sums[i]+=amount;++known[i];}
                    }
                    if (k=="狀態" || k=="取得期間狀態") continue;
                    facts+=Summary(Escape(k),IslandField(k,val));
                }
                if (extras) content=IslandExtra(n,v);
                if (!facts.empty()) content+="<dl>"+facts+"</dl>";
            }
            rows+="<li id=note-"+token+">";
            if (list) rows+="<label><input data-ink="+token+" type=checkbox autocomplete=off><b>"+caption+"</b></label>";
            else rows+="<b>"+caption+"</b>";
            rows+=content+"<nav class=atlas-links>"+Choice(ArticleURL(address),say("查看这条","查看這筆","詳細"),false)+link+"</nav></li>";
        }
        if (awards) {
            string sum;
            for (int i=0;i<4;++i) if (known[i]) {
                auto label=lib::currencies[i];label.remove_suffix(string_view("總計").size());
                sum+=Summary(string(label),Format(sums[i])+" <small>· "+to_string(known[i])+say(" 项"," 項"," 件")+"</small>");
            }
            if (!sum.empty()) out+="<dl class=atlas-facts>"+sum+"</dl>";
            out+="<p class=atlas-meta>"+say("只合计当前筛选中列明的数额，含历史活动。勾选用来记进度，实际可领数量以游戏为准。",
                "只合計篩選結果列明的數額，含歷史活動。勾選用來記錄進度，實際可領數量以遊戲為準。",
                "絞り込み結果の明記された数量だけを合算します。終了済みイベントを含み、チェックは進捗の記録専用です。")+"</p>";
        }
        if (list) out+=TaskSettings(false,false,true)+"<noscript><p>"+
            say("当前只能在这一页临时勾选，刷新后不保留。","目前只在本頁暫時勾選，重新整理後不保留。","このページのみでチェックできます。再読み込み後は保持されません。")+"</p></noscript>";
        return out+"<ol class=isle-list>"+rows+"</ol></section></section>"+
            (list?"<script defer src=\"/assets/map.js?v="+web::MapRevision()+"\"></script>":""s);
    }
