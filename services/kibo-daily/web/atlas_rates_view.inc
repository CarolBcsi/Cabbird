    string RateHeading(int section,int sheet) const {
        auto& title=RatesEdition(section)->release->sheets[sheet].first;
        if (lang==2 && section!=7) {
            static constexpr std::array<std::array<string_view,11>,7> names{{
                {"色違い・星彩の付与率","色違いの種類","分類 1","分類 2","分類 3","カード能力",
                 "地域・世界レベル補正","連続失敗補正","キボの捕獲条件","連結力不足の補正","図鑑補正"},
                {"追加効果","追加効果グループ 1","追加効果グループ 2","追加効果グループ 3","追加効果グループ 4",
                 "追加効果グループ 5","追加効果グループ 6","追加効果グループ 7","追加効果グループ 8","種類別の孵化率・天井","特殊個体"},
                {"先天因子の品質","追加因子の数","追加因子の品質","金因子固定・通常とエリート","金因子固定・ボス",
                 "金因子固定・幻獣","金因子固定・孵化 1","金因子固定・孵化 2","金因子固定・孵化 3"},
                {"孵化時の作業適性","捕獲時の作業適性","作業スコアの例","初出地域・作業の種類","固定値","基本範囲 10–70","スコア別の確率"},
                {"速度倍率","キボ別の基本速度"},{"捕獲時","孵化時"},
                {"金装備","紫装備","対象装備（韓国版名称）","抽選の重み"}
            }};
            if (sheet<int(names[section].size()) && !names[section][sheet].empty()) return string(names[section][sheet]);
        }
        return Escape(Ink(title));
    }
    string RateHint(int section,int sheet) const {
        if (section==0 && sheet<5) return say(
            "仅针对幻彩星结卡。选中奇波所属分类，再查成功捕获后的异色与星彩比例。",
            "僅針對幻彩星結卡。選擇奇波所屬分類，再看成功捕獲後的異色與星彩比例。",
            "幻彩カードで捕獲できた場合の色違いと星彩の内訳です。");
        if (section==1 && sheet==9) return say(
            "基础概率是单次孵化的概率，不含保底。综合概率是计入保底后的长期平均。",
            "基礎機率是單次孵化的機率，不含保底。綜合機率是計入保底後的長期平均。",
            "基本は通常の 1 回、総合は天井込みの長期平均です。天井の条件と対象はタマゴごとに異なります。");
        if (section==1 && sheet==10) return say(
            "限无额外选项的蛋。这里以已孵出该种为前提，不能直接当作每颗蛋的概率。",
            "限無額外選項的蛋。此處以已孵出該種為前提，不能直接當成每顆蛋的機率。",
            "追加効果なしでその種類が生まれた場合の内訳です。タマゴ 1 個あたりの確率とは異なります。");
        if (section==1) return say("先看蛋能获得什么选项，再看选项对孵化的影响。","先看蛋能獲得什麼選項，再看選項對孵化的影響。","付与される追加効果と孵化時の効果を分けて確認できます。");
        if (section==3) return say(
            "按获得时已解锁的最高世界等级查初始工种分数。选一个评分范围可计算达到指定分数的概率。",
            "按獲得時已解鎖的最高世界等級查初始工種分數。選擇評分範圍可計算達到指定分數的機率。",
            "獲得時に解放済みの最高世界レベルを使います。範囲を選ぶと、指定スコア以上の確率を計算できます。");
        if (section==7) return say(
            "请核对池名和保底阶段。历史卡池与本期池分别列出，空白不代表零。",
            "請核對池名和保底階段。歷史卡池與本期池分別列出，空白不代表零。",
            "対象のガチャと確定条件を確認してください。過去の開催分も含み、空欄は 0 を意味しません。");
        return {};
    }
    string RateTasks(int section) const {
        string links;
        if (section==0 || section==5) links+=Choice(ToolAddress("catch"),CatchName(),false);
        if (section==1 || section==5) links+=Choice(EggPlannerURL(),say("孵化试算","孵化試算","孵化の試算"),false);
        if (section==2) links+=Choice(AtlasUrl(f,"factor"),Label("factor"),false);
        if (section==3) links+=Choice(AtlasUrl(f,"work"),Label("work"),false)+Choice(AtlasUrl(f,"talent"),Label("talent"),false);
        if (section==4) links+=Choice(ToolAddress("mount"),RidingTitle(),false);
        if (section==6) links+=Choice(AtlasUrl(f,"gear"),Label("gear"),false)+Choice(ToolAddress("make"),MakeName(),false);
        if (section==7) links+=Choice(ToolAddress("observe"),ObserveTitle(),false)+
            Choice(ToolAddress("drawlog"),ReviewTitle(),false)+Choice(ToolAddress(),say("观测预算","觀測預算","観測の計画"),false);
        if (section!=6 && section!=4) {
            auto r=TopicFilter(f,section==7?12:section==1?-5:3);
            links+=Choice(Url(r,"view"),say("本服日报","本服日報","日報")+" →",false);
            if (section==2 || section==3 || section==5)
                links+=Choice(Url(TopicFilter(f,-5),"view"),say("本服孵化","本服孵化","孵化集計")+" →",false);
        }
        return "<nav class=atlas-links>"+links+"</nav>";
    }
    string RateBacklinks(const readings::Object& obj) const {
        if (!data.matches) return {};
        auto it=data.matches->rateRefs.find({obj.book,obj.id});
        if (it==data.matches->rateRefs.end()) return {};
        string links;
        for (auto& [pair,word]:it->second) {
            auto [section,sheet]=pair;
            if (section==0 && sheet==8) if (auto* b=CaptureBook()) {
                for (auto& [code,t]:b->targets)
                    if (t.name==word) links+=Choice(CatchURL(code),CatchName()+" · "+CatchKind(t)+" →",false);
            }
            links+=Choice(RatesURL(section,sheet,word),RateHeading(section,sheet),false);
        }
        return "<details class=\"atlas-skill rate-related\"><summary>"+RatesName()+" · "+
            say("韩服参考","韓服參考","韓国版参考")+" ("+to_string(it->second.size())+")</summary><nav class=atlas-links>"+
            links+"</nav></details>";
    }
    string RateWords(string_view kind,string_view raw) const {
        string out;
        readings::RateWords(*data.matches,kind,raw,[&](string_view word,const readings::Object* obj,string_view sep) {
            auto link=obj?LocalTarget(*obj):""s;
            if (!link.empty()) out+=Choice(link,Escape(RateLabel(obj,word)),false);
            else if (kind=="kibo" && readings::One(word,{"秋日守望者","苗鸡","菜鸡","苗鸡（序章）"}))
                out+=Choice(SearchFor(kind,word.substr(0,word.find("（"))),Escape(Ink(word)),false);
            else out+=Escape(Ink(word));
            out+=sep;
        });
        return out;
    }
    bool RateMatch(string_view kind,string_view word) const {
        if (Match(word) || (lang==1 && Match(Ink(word)))) return true;
        if (kind.empty()) return false;
        bool found=false;
        readings::RateWords(*data.matches,kind,word,[&](string_view,const readings::Object* obj,string_view) {
            if (!obj || found) return;
            if (Match(to_string(obj->id))) found=true;
            for (auto& name:obj->name) if (!name.empty() && Match(name)) found=true;
        });
        return found;
    }
    string RateCell(int section,int sheet,const odds::Line& row,string_view key,string_view text) const {
        if (text.empty()) return "<span class=atlas-meta>—</span>";
        auto* book=CaptureBook();
        if (key=="星结卡" && book) {
            int i=odds::CardIndex(*book,text);
            if (i>=0) return Choice(CatchURL(126,odds::cardIds[i]),Escape(CatchCard(*book,i)),false);
        }
        if (key=="公示编号" && book && text.starts_with("K")) {
            int code=odds::Integer(text.substr(1));
            if (odds::FindTarget(*book,code)) return Choice(CatchURL(code),Escape(text)+" · "+CatchName()+" →",false);
        }
        if (section==0 && key=="奇波分类" && text.starts_with("奇波分类")) {
            int n=odds::Integer(text.substr(string_view("奇波分类").size()));
            if (n>=1 && n<=3) return Choice(RatesURL(0,n+1),Escape(Ink(text))+" →",false);
        }
        if (section==3 && sheet!=6) {
            if (RatesEdition(section)->release->bands.contains(text)) return Choice(RatesURL(section,6,text),Escape(text)+" →",false);
            if (sheet==3 && key=="最早可捕获区域") return Choice(RatesURL(3,1,text),Escape(Ink(text)),false);
            if (text.starts_with("目绒兔 ") && text.find("；")!=text.npos) {
                auto split=text.find("；");
                auto left=text.substr(0,split),right=text.substr(split);
                string body;
                for (auto part:{left,right}) {
                    auto at=part.rfind(' ');
                    if (at!=part.npos && at>0) at=part.rfind(' ',at-1);
                    if (at==part.npos) return Escape(Ink(text));
                    auto band=part.substr(at+1);
                    if (!RatesEdition(section)->release->bands.contains(band)) return Escape(Ink(text));
                    body+=Escape(Ink(part.substr(0,at+1)))+Choice(RatesURL(3,6,band),Escape(band),false);
                }
                return body;
            }
        }
        if (section==0 && sheet==7 && key=="不修正的前几投" && text=="9999" && row.back()=="否")
            return say("未启用","未啟用","無効");
        return RateWords(readings::RateSubject(key,row),text);
    }
    string ScorePanel(const odds::Page& p,int score) const {
        std::vector<std::pair<int,string_view>> ranges;
        for (auto& [band,s]:p.bands) ranges.emplace_back(s.mass.begin()->first,band);
        std::sort(ranges.begin(),ranges.end());
        string out="<form method=get class=\"tool-form score-form\" action=\"/atlas#rates\">"+ToolInputs("rates")+
            Hidden("section","3")+Hidden("sheet","6")+"<fieldset><legend>"+
            say("工种达标率","工種達標率","目標スコアの達成率")+"</legend><div><label><span>"+
            say("评分范围","評分範圍","範囲")+"</span><select name=q><option value=\"\">"+
            say("全部区间","全部區間","すべて")+"</option>";
        for (auto [_,name]:ranges)
            out+="<option value=\""+Escape(name)+"\""+(name==f.q?" selected"s:""s)+">"+Escape(name)+"</option>";
        out+="</select></label>"+ToolField({3,6,score},2,say("至少几分","至少幾分","最低スコア"),toolbox::rates)+
            "<button type=submit>"+say("计算概率","計算機率","計算")+"</button></div></fieldset></form>";
        if (auto at=p.bands.find(f.q);at!=p.bands.end()) {
            auto& s=at->second;
            out+="<dl class=rate-readout>"+Summary(say("评分范围","評分範圍","範囲"),Escape(at->first))+
                Summary("≥ "+to_string(score),RatePct(s.AtLeast(score)))+
                Summary(say("平均分","平均分","平均"),RateNumber(s.Average(),2))+"</dl>";
        }
        return out;
    }
    string RateFilter(int section,int sheet) const {
        return "<form method=get class=rate-filter action=\"/atlas#rates\">"+ToolInputs("rates")+
            Hidden("section",to_string(section))+Hidden("sheet",to_string(sheet))+
            "<input name=q type=search maxlength=80 enterkeyhint=search aria-label=\""+
            say("搜索表内资料","搜尋表內資料","表を検索")+"\" placeholder=\""+
            say("输入名称、条件或编号","輸入名稱、條件或編號","名称・条件・番号")+"\" value=\""+Escape(f.q)+"\">"+
            "<button type=submit>"+say("表内查找","表內搜尋","絞り込む")+"</button>"+
            (f.q.empty()?""s:Choice(RatesURL(section,sheet),say("清除","清除","クリア"),false))+"</form>";
    }
    string RateTable(int section,int sheet,int score) const {
        auto& page=*RatesEdition(section)->release;
        auto& mat=page.tables[sheet];
        bool labor=section==3 && sheet==6;
        bool exact=labor && page.bands.contains(f.q);
        string out="<section id=rates><h3>"+RateHeading(section,sheet)+"</h3>";
        auto hint=RateHint(section,sheet);
        if (!hint.empty()) out+="<p>"+hint+"</p>";
        out+=labor?ScorePanel(page,score):RateFilter(section,sheet);
        bool whole=query.empty();
        if (!mat.subjects.empty()) {
            out+="<div class=rate-subjects>";
            for (auto& subject:mat.subjects) {
                auto kind=section==1?"egg":"";
                out+="<span>"+RateWords(kind,subject)+"</span>";
                if (!whole && RateMatch(kind,subject)) whole=true;
            }
            out+="</div>";
        }
        std::vector<const odds::Line*> hits;
        for (auto& row:mat.rows) {
            bool hit=whole;
            if (exact) hit=row[0]==f.q;
            else if (!whole) for (std::size_t j=0;j<row.size();++j) {
                if (RateMatch(readings::RateSubject(mat.columns[j],row),row[j])) {hit=true;break;}
            }
            if (hit) hits.push_back(&row);
        }
        if (hits.empty()) return out+"<p>"+say("本表没有匹配行。","本表沒有符合的列。","該当する行はありません。")+
            Choice(RatesURL(section,sheet),say("显示全部","顯示全部","すべて表示"),false)+"</p></section>";
        const int step=mat.columns.size()==1?48:24;
        int total=int(hits.size()),pages=(total-1)/step+1,now=std::clamp(f.page,1,pages);
        auto pager=[&] {
            if (pages<=1) return ""s;
            string menu="<nav class=\"atlas-links rate-pages\">";
            for (int p:std::set<int>{1,now-1,now,now+1,pages}) {
                if (p<1 || p>pages) continue;
                menu+=Choice(RatesURL(section,sheet,f.q,p,score),to_string(p),p==now);
            }
            if (pages>6) {
                auto jump=say("跳页","跳頁","移動");
                menu+="<form method=get class=rate-jump action=\"/atlas#rates\">"+ToolInputs("rates")+
                    Hidden("section",to_string(section))+Hidden("sheet",to_string(sheet))+Hidden("score",to_string(score))+
                    (query.empty()?""s:Hidden("q",f.q))+"<input type=number name=page inputmode=numeric min=1 max="+
                    to_string(pages)+" required value="+to_string(now)+" aria-label=\""+jump+"\"><button type=submit>"+
                    jump+"</button></form>";
            }
            return menu+"</nav>";
        };
        out+="<div class=rate-index><span>"+to_string(total)+say(" 条"," 條"," 件")+" · "+
            say("— 表示未列","— 表示未列","— は記載なし")+"</span>"+pager()+"</div>";
        int first=(now-1)*step,limit=std::min(total,first+step);
        if (mat.columns.size()==1) {
            out+="<div class=rate-subjects>";
            for (int i=first;i<limit;++i)
                out+="<span>"+RateCell(section,sheet,*hits[i],mat.columns[0],hits[i]->front())+"</span>";
            out+="</div>";
        } else {
            auto col=[&](string_view heading) {
                if (lang==2) {
                    static constexpr std::pair<string_view,string_view> labels[]{
                        {"奇波","キボ"},{"蛋名","タマゴ"},{"孵出的奇波","孵化したキボ"},{"基础概率","基本確率"},
                        {"综合概率（含保底）","総合確率（天井込み）"},{"触发保底条件","天井の条件"},{"保底目标奇波","天井の対象"},
                        {"工种","作業"},{"工种数量","種類数"},{"适用奇波","対象キボ"},{"工种评分","スコア"},{"获取概率","獲得確率"},
                        {"类别","種類"},{"当前世界等级","現在の世界レベル"},{"公示编号","公表番号"},{"评分范围","範囲"},
                        {"捕获系数","捕獲係数"},{"体力系数","体力係数"},{"剩余血量上限（%）","残り HP 上限（%）"}
                    };
                    for (auto& [orig,local]:labels) if (heading==orig) return string(local);
                }
                return Escape(Ink(heading));
            };
            out+="<div class=rate-scroll tabindex=0><table class=rate-sheet><thead><tr>";
            for (auto& heading:mat.columns) out+="<th scope=col>"+col(heading)+"</th>";
            out+="</tr></thead><tbody>";
            for (int i=first;i<limit;++i) {
                auto& row=*hits[i];
                out+="<tr>";
                for (std::size_t j=0;j<row.size();++j)
                    out+="<td data-field=\""+col(mat.columns[j])+"\""+(row[j].ends_with('%')?" class=num"s:""s)+"><span>"+
                        RateCell(section,sheet,row,mat.columns[j],row[j])+"</span></td>";
                out+="</tr>";
            }
            out+="</tbody></table></div>";
        }
        return out+pager()+"</section>";
    }
    string RatesPlanner(int source=-1) const {
        int section=source>=0?source:f.plan.values[0],sheet=source>=0?0:f.plan.values[1];
        string out="<section id=notice><h2>"+RatesName()+"</h2><nav class=\"atlas-links rate-sections\">";
        for (int i=0;i<int(std::size(odds::topics));++i) {
            if (RatesEdition(i)) out+=Choice(RatesURL(i),RatesTopic(i),section==i);
        }
        out+="</nav>"+RatesCredit(section);
        auto* ed=RatesEdition(section);
        if (!ed) return out+"</section>";
        const auto& tables=ed->release->tables;
        if (sheet>=int(tables.size())) {
            out+="<p>"+say("未找到这个分表，已显示第一张。","未找到這張分表，已顯示第一張。","指定された表がないため最初の表を表示します。")+"</p>";
            sheet=0;
        }
        if (lang>=2) out+="<p class=atlas-meta>"+say("保留部分来源原文。","保留部分來源原文。","原資料の中国語・韓国語を一部使用しています。")+"</p>";
        out+=RateTasks(section)+"<nav class=rate-nav>";
        for (int k=0;k<int(tables.size());++k) {
            auto url=RatesURL(section,k);
            url.replace(url.rfind('#'),string::npos,"#rates");
            out+=Choice(url,RateHeading(section,k)+" <small>"+to_string(tables[k].rows.size())+"</small>",k==sheet);
        }
        out+="</nav>";
        if (source>=0) out+=Choice(RatesURL(section,sheet),say("打开手册","開啟手冊","早見表を開く")+" →",false);
        return out+RateTable(section,sheet,source>=0?30:f.plan.values[2])+"</section>";
    }
