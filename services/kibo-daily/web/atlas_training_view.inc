    string TrainName() const {return say("养成清单","養成清單","育成リスト");}
    string ExperienceName() const {return say("经验结晶","經驗結晶","経験値結晶");}
    string Develop(const std::array<int,3>& heroes) const {
        if (!data.matches || !data.matches->study ||
            std::none_of(heroes.begin(),heroes.end(),[&](int x){return data.matches->classes.contains(x);})) return {};
        auto values=toolbox::Initial(toolbox::training);
        std::copy(heroes.begin(),heroes.end(),values.begin());
        return Choice(DraftURL("train",values),TrainName()+" →",false);
    }
    string PracticeName(int id,const readings::Link& link) const {
        if (id==199001 || id==199002)
            return say("星临者","星臨者","星臨者")+(id==199001?" ♀":" ♂");
        auto* obj=data.matches->Get("hero",id);
        return obj?Ink(obj->Name(lang)):link.note->title;
    }
    string Catchup() const {
        if (!data.matches || !data.matches->study) return "<p>"+say(
            "尚未读到完整养成表。可先用经验结晶或查看角色资料。","尚未讀到完整養成表。可先用經驗結晶或查看角色資料。",
            "育成資料の取得待ちです。経験値結晶とキャラ情報は別に確認できます。")+"</p>";
        auto& index=*data.matches;
        auto& curriculum=*index.study;
        auto& v=f.plan.values;
        string out="<section class=\"tool-budget course\" id=develop><h2>"+TrainName()+"</h2><p>"+
            say("选一至三名角色，合并同阶段的材料。首尾两阶都计入星赐，突破算到进入末阶为止。",
                "選一至三名角色，合併同階段的材料。首尾兩階都計入星賜，突破算到進入末階為止。",
                "最大3人分を合算します。星賜は開始から終了段階まで、昇格は終了段階に入る分までです。")+
            "</p><form method=get action=\"/atlas#estimate\" class=tool-form>"+ToolInputs("train");
        auto button=[&](){return "<div><button type=submit>"+say("合计与缺口","合計與缺口","合計と不足数")+
            "</button>"+Choice(ToolAddress("train"),say("重置","重設","リセット"),false)+"</div>";};
        string people,version;
        std::set<const readings::Link*> seen;
        toolbox::Requirements wanted;
        bool incomplete=false;
        out+="<fieldset><legend>"+say("培养对象","培養對象","育成対象")+"</legend><div>";
        for (int i=0;i<3;++i) {
            auto id=v[i];
            out+="<label><span>"+SlotTitle(i)+"</span><select name="+toolbox::training[i].key+"><option value=0>—</option>";
            for (auto& [key,article]:index.classes)
                out+="<option value="+to_string(key)+(key==id?" selected":"")+">"+Escape(PracticeName(key,*article))+"</option>";
            if (id && !index.classes.contains(id)) {
                out+="<option selected value="+to_string(id)+">#"+to_string(id)+say(" 暂缺资料"," 暫缺資料"," 資料なし")+"</option>";
                incomplete=true;
            }
            out+="</select></label>";
            if (!id || !index.classes.contains(id)) continue;
            auto* hero=index.classes.at(id);
            if (!seen.insert(hero).second) {incomplete=true;continue;}
            auto& path=hero->page->path;
            const auto& route=curriculum.routes.at(path);
            toolbox::AddSteps(v,route,wanted);
            people+=Choice(AtlasUrl(f,"hero",id),Escape(PracticeName(id,*hero)),false);
            for (auto& [key,value]:hero->note->fields) if (key=="planVersion" && version.find(value)==string::npos)
                version+=" · "+Escape(value);
        }
        out+="</div></fieldset><fieldset><legend>"+say("阶段范围","階段範圍","対象段階")+"</legend><div>"+
            ToolField(v,3,say("开始阶","開始階","開始段階"),toolbox::training)+
            ToolField(v,4,say("结束阶","結束階","終了段階"),toolbox::training)+
            "<label><span>"+say("合计范围","合計範圍","計算対象")+"</span><select name=scope>";
        int option=0;
        for (auto& name:{say("星赐及中间突破","星賜及中間突破","星賜と途中の昇格"),
                say("仅星赐","僅星賜","星賜のみ"),say("仅突破到下一阶","僅突破到下一階","次段階への昇格のみ")}) {
            out+="<option value="+to_string(option)+(v[5]==option?" selected":"")+">"+name+"</option>";
            ++option;
        }
        out+="</select></label></div></fieldset>"+button();
        if (f.plan.calculated) {
            out+="<section id=estimate class=course-result>";
            if (incomplete || seen.empty())
                out+="<p role=status>"+say("请选择有完整资料的角色，每人只选一次。两种星临者共用一份养成表。",
                    "請選擇有完整資料的角色，每人只選一次。兩種星臨者共用一份養成表。",
                    "資料のあるキャラを重複なく選んでください。主人公の両外見は同一扱いです。")+"</p>";
            else if (v[3]>v[4] || wanted.empty())
                out+="<p role=status>"+say("请检查起止阶段。第 12 阶不再有下一次突破。","請檢查起止階段。第 12 階不再有下一次突破。",
                    "段階をご確認ください。第12段階ではこれ以上昇格できません。")+"</p>";
            else {
                string detail;
                unsigned missing=0;
                auto idList=[&](int id) {
                    auto it=f.plan.stock.find(id);
                    return it==f.plan.stock.end()?0:it->second;
                };
                for (auto [id,cost]:wanted) {
                    int stock=idList(id);
                    auto gap=std::max<std::int64_t>(0,cost.Total()-stock);
                    if (gap) ++missing;
                    auto& label=curriculum.items.at(id);
                    string title=Escape(label);
                    auto live=index.currentMaterial.find(id);
                    if (live!=index.currentMaterial.end()) {
                        auto& obj=*live->second;
                        auto name=Escape(obj.Name(lang));
                        title=Choice(LocalTarget(obj),(name.empty()?title:name)+" →",false);
                    } else if (auto found=index.materials.find(id);found!=index.materials.end()) {
                        auto& link=*found->second;
                        title=SourceTitle(link);
                        title=Choice(ArticleURL(string(link.site->origin)+link.page->path),title+" →",false);
                    }
                    string pieces;
                    if (cost.gifts) pieces=say("星赐 ","星賜 ","星賜 ")+to_string(cost.gifts);
                    if (cost.advance) pieces+=(pieces.empty()?"":" · ")+say("突破 ","突破 ","昇格 ")+to_string(cost.advance);
                    detail+="<li><div>"+title+"<small>"+pieces+"</small></div><b>"+to_string(cost.Total())+"</b><label>"+
                        "<input type=number min=0 max=100000000 step=1 inputmode=numeric placeholder=0 name=bag"+to_string(id)+
                        " aria-label=\""+Escape(label)+say(" 已有"," 已有"," 所持数")+"\""+
                        (stock?" value="+to_string(stock):""s)+"></label><strong>"+to_string(gap)+"</strong></li>";
                }
                out+="<nav class=atlas-links>"+people+
                    Choice("#develop",say("改角色和阶段","改角色和階段","対象や段階を変更"),false)+
                    "</nav><h3 role=status>"+to_string(wanted.size())+
                    say(" 种材料 · 还缺 "," 種材料 · 還缺 "," 種の素材 · 不足 ")+to_string(missing)+say(" 种"," 種"," 種")+"</h3>"+
                    "<p class=atlas-meta>"+say("可填已有数量再算缺口。数字会出现在查询网址，请勿填身份信息。",
                        "可填已有數量再算缺口。數字會出現在查詢網址，請勿填身分資訊。",
                        "所持数を入力すると不足分を再計算できます。数字はURLに入ります。個人情報は入力しないでください。")+
                    "</p><ol class=course-items><li><span>"+say("材料","材料","素材")+"</span><span>"+say("合计","合計","合計")+
                    "</span><span>"+say("已有","已有","所持")+"</span><span>"+say("还缺","還缺","不足")+"</span></li>"+detail+"</ol>";
                // Keep bag entries when narrowing a phase range and expanding again.
                for (auto [id,amount]:f.plan.stock)
                    if (!wanted.contains(id) && curriculum.items.contains(id)) out+=Hidden("bag"+to_string(id),to_string(amount));
            }
            out+="</section>";
            if (!incomplete && !seen.empty() && !wanted.empty()) out+=button();
        }
        return out+"</form><p class=atlas-meta>ALE Lab · "+say("日服养成表","日服養成表","日本版育成表")+version+
            "</p></section>";
    }
    std::span<const int> CharacterCurve() const {
        const auto& sheet=f.region=="jp"?data.heroes.jp:f.region=="cn"?data.heroes.cn:nullptr;
        if (sheet && sheet->exp.contains(0)) return sheet->exp.at(0);
        return {};
    }
    string CrystalEstimate() const {
        const auto& v=f.plan.values;
        const auto rows=CharacterCurve();
        const auto r=toolbox::Crystals(v,rows);
        string out="<section class=tool-budget><h2>"+ExperienceName()+"</h2><p>"+
            say("输入目标所需的剩余经验，或留为 0 按等级估算。已有结晶先折算成经验，补齐建议用最小的百点单位向上取整。",
                "輸入目標所需的剩餘經驗，或留為 0 按等級估算。已有結晶先折算成經驗，補齊建議用最小的百點單位向上取整。",
                "必要な残り経験値を直接指定するか、0でレベルから見積もります。所持分を引き、100 EXP単位で切り上げます。")+"</p>";
        if (f.plan.calculated) {
            out+="<section id=estimate class=budget-result role=status>";
            if (!r.valid) {
                out+="<p>"+(rows.empty()?say("本服还没有等级表，请直接填剩余经验。","本服還沒有等級表，請直接填剩餘經驗。",
                    "このサーバーの経験値表がありません。残り経験値を指定してください。"):
                    say("请检查当前等级、级内经验和目标等级。等级范围 1 至 ","請檢查目前等級、級內經驗和目標等級。等級範圍 1 至 ",
                    "現在のレベル、獲得済み経験値、目標を確認してください。対応レベル 1～")+to_string(rows.size()))+"</p>";
            } else {
                out+="<h3>"+say("还差 ","還差 ","不足 ")+to_string(r.shortage)+" EXP</h3><p>"+
                    say("所需 ","所需 ","必要 ")+to_string(r.need)+" · "+say("持有 ","持有 ","所持 ")+to_string(r.have)+" EXP</p>";
                if (r.shortage) {
                    string formula,alone;
                    for (int i=0;i<4;++i) {
                        string star="★"+to_string(4-i);
                        if (r.mix[i]) formula+=(formula.empty()?"":" + ")+star+" × "+to_string(r.mix[i]);
                        auto xp=toolbox::points[i];
                        if (!alone.empty()) alone+=" · ";
                        alone+=star+" × "+to_string((r.shortage+xp-1)/xp);
                    }
                    out+="<p>"+say("补齐组合","補齊組合","追加の組み合わせ")+" <b>"+formula+"</b> (+"+to_string(r.extra)+
                        " EXP)</p><p>"+say("只补一种时，各选项所需数量","只補一種時，各選項所需數量","1種類のみで補う場合の各必要数")+
                        "</p><p>"+alone+"</p>";
                }
            }
            out+="</section>";
        }
        out+="<nav class=\"atlas-links crystal-links\" aria-label=\""+say("逐级经验和结晶图鉴","逐級經驗和結晶圖鑑","レベル別経験値と結晶図鑑")+"\">";
        const auto site=StudyEdition();
        if (const auto* entry=TitleKey(site,"character")) {
            auto dest=f;
            dest.book="study";dest.page=1;dest.entry=dest.atlasPick=0;dest.q.clear();
            dest.reference="character";dest.collection=JourneySite(site);dest.plan={};
            const int limit=static_cast<int>(entry->details.size());
            if (f.plan.calculated && v[0]<=v[1] && v[1]<=limit && v[2]<=10000000) {
                dest.studyFrom=v[0];dest.studyTo=v[1];dest.studyEarned=v[2];
            }
            auto href=AtlasUrl(dest,"study",0,true);
            href.replace(href.rfind('#')+1,string::npos,"levels");
            out+=Choice(href,say("核对逐级经验","核對逐級經驗","レベル別経験値を確認")+" →",false);
        }
        for (int i=0;i<4;++i) {
            const int id=400003-i;
            if (const auto* item=Linked(library::Item,id))
                out+="<a class=crystal-grade href=\""+Link("item",id)+"\">"+Photo(IconPath(library::Item,id,*item),36)+
                    "<span>"+Escape(TitleFor(library::Item,id,*item))+"<small>★"+to_string(4-i)+" · "+
                    Format(toolbox::points[i])+" EXP</small></span></a>";
        }
        out+="</nav><form method=get action=\"/atlas#estimate\" class=tool-form>"+ToolInputs("xp")+
            "<fieldset><legend>"+say("培养目标","培養目標","育成目標")+"</legend><div>"+
            ToolField(v,0,say("当前等级","目前等級","現在レベル"),toolbox::experience)+
            ToolField(v,1,say("目标等级","目標等級","目標レベル"),toolbox::experience)+
            ToolField(v,2,say("级内已有经验","級內已有經驗","レベル内の経験値"),toolbox::experience)+
            ToolField(v,3,say("直接填剩余经验","直接填剩餘經驗","残りEXPを直接指定"),toolbox::experience)+
            "</div></fieldset><fieldset><legend>"+say("持有结晶","持有結晶","所持結晶")+"</legend><div>";
        for (int i=0;i<4;++i)
            out+=ToolField(v,4+i,"★"+to_string(4-i)+" · "+to_string(toolbox::points[i])+" EXP",toolbox::experience);
        return out+"</div></fieldset><div><button type=submit>"+say("计算经验","計算經驗","計算")+"</button>"+
            Choice(ToolAddress("xp"),say("重置","重設","リセット"),false)+"</div></form><p class=atlas-meta>"+
            (rows.empty()?""s:"AzurPromiliaData · "+Escape(f.region)+" · hero_level · ")+
            say("按当前等级至目标前一级逐行求和。结晶参考 ALE Lab，未计额外加成，若版本不同请填游戏显示的剩余经验。",
                "按目前等級至目標前一級逐行求和。結晶參考 ALE Lab，未計額外加成，若版本不同請填遊戲顯示的剩餘經驗。",
                "現在から目標の1つ前までの行を合算。結晶はALE Lab参照、ボーナス除外。異なる場合はゲーム内の残りEXPを入力。")+"</p></section>";
    }
