    using Medal=web::growth::Badge;
    string MedalName(int level) const {
        if (lang==3) return level==3?"Gold":level==2?"Silver":level==1?"Bronze":"";
        if (level==3) return "金";
        if (level==2) return say("银","銀","銀");
        return level==1?say("铜","銅","銅"):""s;
    }
    string MedalTag(int grade) const {
        if (!grade) return {};
        return "<span class=\"medal-tag rank"+to_string(grade)+"\">"+Icon(Glyph::Gem)+MedalName(grade)+"</span>";
    }
    string CheckURL(bool ledger,string queryText={},int id=0) const {
        auto dest=f;
        dest.book="achieve";dest.entry=0;dest.page=1;dest.reference.clear();dest.atlasPick=0;
        dest.collection=ledger?"journal":"";dest.q=std::move(queryText);
        auto href=AtlasUrl(dest,"achieve",0,true);
        href.replace(href.rfind('#'),string::npos,id?"#honor-"+to_string(id):ledger?"#journal":"#entries");
        return href;
    }
    string BadgePlan(int id,const Medal& b) const {
        const auto& volume=data.growth.volumes[0];
        if (!volume || !volume->badges.contains(id)) return {};
        auto& native=volume->badges.at(id);
        auto match=[&](string_view text){return native.objective.find(text)!=string::npos;};
        const int target=b.target;
        if (target<2 || (!match("累计") && !match("累积"))) return {};
        bool earnings=id>=2050001 && id<=2050003 && match("家园币");
        auto what=earnings?say("已赚家园币","已賺家園幣","獲得済みのコイン"):say("当前进度","目前進度","現在の進捗");
        string out="<section id=badge-plan><h3>"+say("累计目标","累計目標","累計目標")+" · "+Format(target)+
            "</h3><form class=prize-lookup method=get action=\"/atlas#badge-plan\">"+Hidden("book","achieve")+
            Hidden("region",f.region)+Hidden("entry",to_string(id))+Hidden("edition",language)+ViewFields(f);
        if (!f.q.empty()) out+=Hidden("q",f.q);
        if (f.period!=7) out+=Hidden("period",to_string(f.period));
        if (!f.day.empty()) out+=Hidden("day",f.day);
        if (f.achievementPoints>=0) out+=Hidden("points",to_string(f.achievementPoints));
        if (f.language=="zh-CN" && (f.edition=="zh-TW" || f.edition=="ja-JP")) out+=Hidden("lang",f.language);
        out+="<label>"+what+"<input name=done type=number min=0 max=999999999 required inputmode=numeric value=\""+
            (f.badgeProgress<0?""s:to_string(f.badgeProgress))+"\"></label><label>"+
            say("每天增加 · 选填","每天增加 · 選填","1 日あたり・任意")+
            "<input name=pace type=number min=0 max=999999999 inputmode=numeric value=\""+
            (f.badgePace?to_string(f.badgePace):""s)+"\"></label><button type=submit>"+
            say("计算剩余","計算剩餘","残りを計算")+"</button>";
        if (f.badgeProgress>=0) {
            auto clear=f;clear.badgeProgress=-1;
            out+=Choice(AtlasUrl(clear,"achieve",id,true),say("清空","清空","クリア"),false);
        }
        out+="</form>";
        int gap=std::max(0,target-std::max(0,f.badgeProgress));
        if (f.badgeProgress>=0) {
            out+="<p role=status>"+(gap?say("还差","還差","残り")+" <b>"+Format(gap)+"</b>":
                say("所填数值已达到目标","所填數值已達目標","入力値は目標に到達しました"));
            if (gap && f.badgePace) out+=" · "+say("照此进度还需","依此進度還需","このペースならあと")+" <b>"+
                Format((gap-1)/f.badgePace+1)+"</b>"+say(" 天"," 天"," 日");
            out+="</p>";
        }
        if (earnings && gap && SaleBook()) {
            auto v=toolbox::Initial(toolbox::market);v[13]=gap;
            out+="<nav class=atlas-links>"+Choice(SaleURL(v,{},"prices"),say("算算要卖多少","算算要賣多少","必要な売却数を調べる")+
                " · "+Format(gap)+" →",false)+"</nav>";
        }
        out+="<p class=atlas-meta>"+say("按游戏成就页的计数填写。结果只供参考，输入值会出现在网址中。","依遊戲成就頁的計數填寫。結果僅供參考，輸入值會出現在網址中。",
            "ゲーム内の実績に表示された数を入力してください。試算用の入力値は URL に残ります。")+"</p>";
        return out+"</section>";
    }
    string BadgeConnections(int id) const {
        const auto& volume=data.growth.volumes[0];
        if (!volume || !volume->badges.contains(id)) return {};
        const auto& cn=volume->badges.at(id);
        auto has=[&](string_view part){return cn.objective.find(part)!=string::npos;};
        string links,media;
        if (has("家园币") || has("卖出")) links+=Choice(ToolAddress("sell"),SaleTitle()+" →",false);
        if (has("奇波蛋") || has("孵化")) links+=Choice(EggPlannerURL(),say("孵化试算","孵化試算","孵化の試算"),false);
        if (has("编队") || has("队伍")) links+=Choice(ToolAddress("squad"),SquadName(),false);
        if (has("对决")) links+=Choice(ToolAddress("duel"),DuelName(),false);
        if (has("骑乘")) links+=Choice(ToolAddress("mount"),RidingTitle(),false);
        if (has("宝箱")) links+=Choice(MapTarget("chest"),Label("map")+" →",false);
        if (has("采集")) links+=Choice(MapTarget("item"),Label("map")+" →",false);
        if (has("阅读物")) {
            auto l=cn.objective.find("《"),r=cn.objective.find("》");
            if (l!=string::npos && r!=string::npos && r>l+3) {
                auto queryText=cn.objective.substr(l+3,r-l-3);
                if (lang<2) links+=Choice(SearchFor("all",Ink(queryText)),Escape(Ink(queryText))+" →",false);
            }
        }
        if (id>=4040002 && id<=4040006 && has("花会缘结之约")) {
            media="<p class=atlas-meta>"+Credit("B站 · 简中")+" "+say("涂山小玉活动成就攻略","塗山小玉活動成就攻略","小玉イベントの実績解説")+
                "</p>"+ArticlePlayer(say,"https://www.bilibili.com/video/BV1SqkszGEFu/");
        }
        return (links.empty()?""s:"<nav class=atlas-links>"+links+"</nav>")+media;
    }
    string BadgeJournal(const std::vector<std::pair<int,Medal>>& marks) const {
        if (marks.empty()) return "<section id=journal>"+Empty()+"</section>";
        int sum=0;
        string previous,nav,rows,lookup;
        int count=0;
        auto jump=[&](const Medal& m,int id) {
            auto link=Link("achieve",id);
            auto title=Escape(m.name);
            return "<article class=honor-line id=honor-"+to_string(id)+" style=\"--points:"+to_string(m.points)+"\">"+
                "<label><input type=checkbox autocomplete=off data-ink="+to_string(id)+
                " aria-label=\""+say("完成","完成","達成")+" · "+title+"\"><i aria-hidden=true></i></label>"+
                "<a href=\""+link+"\"><b>"+title+"</b><span>"+Escape(m.objective)+"</span></a><div>"+
                MedalTag(m.medal)+" <span>+"+to_string(m.points)+"</span></div></article>";
        };
        for (auto& [id,b]:marks) {
            if (previous!=b.group) {
                if (count) rows+="</section>";
                previous=b.group;++count;
                auto target="set-"+to_string(count);
                nav+=Choice("#"+target,Escape(previous),false);
                rows+="<section class=honor-set id="+target+"><h3>"+Escape(b.group)+"<small>"+Escape(b.category)+"</small></h3>";
            }
            rows+=jump(b,id);sum+=b.points;
            if (marks.size()<=70) lookup+="<option value=\""+Escape(b.name)+"\"></option>";
        }
        auto save=say("在此浏览器记住勾选","在此瀏覽器記住勾選","このブラウザーに保存");
        auto all=say("全部","全部","すべて");
        string out="<section id=journal data-journal=\""+Escape(f.region)+"\"><h2>"+
            say("我的成就清单","我的成就清單","実績チェックリスト")+
            " · "+Realm(f)+"</h2><p class=atlas-meta>"+say(
            "单击圆点勾选，点名称看条件关联和攻略。勾选只在浏览器内处理。保存按服区分开，关闭保存会删除当前记录页的本地勾选。换账号可选择另一页。",
            "點圓點勾選，點名稱看條件關聯和攻略。勾選只在瀏覽器內處理。儲存依伺服器分開，關閉儲存會刪除此頁的本機勾選。換帳號可選擇另一頁。",
            "丸をチェックし、名前から関連情報へ。チェックは端末内だけで処理します。保存は地域別です。オフにすると選択中のシートの保存分を削除します。アカウントごとにシートを変更できます。")+
            "</p><div class=ink-settings hidden><label><input type=checkbox autocomplete=off data-save>"+save+"</label><label>"+
            say("记录页","記錄頁","シート")+" <select data-folio>";
        for (int i=1;i<=10;++i) out+="<option value="+to_string(i)+">"+to_string(i)+"</option>";
        out+="</select></label><span hidden data-ink-error>"+say("本机存储不可用","本機儲存無法使用","保存領域を利用できません")+"</span></div>"+
            "<details class=\"atlas-skill ink-groups\"><summary>"+say("跳到分组","跳至分組","グループへ")+
            " · "+to_string(count)+"</summary><nav class=atlas-links>"+nav+"</nav></details>";
        auto option=[&](string_view name,const string& title,bool active) {
            return "<label><input type=radio name=state autocomplete=off value="+string(name)+(active?" checked":"")+
                "><span>"+title+"</span></label>";
        };
        out+="<div class=journal-stack>"+rows+"</section><div class=journal-gauge>"+
            "<div class=ink-switch>"+option("all",all,true)+option("todo",say("未完成","未完成","未達成"),false)+
            option("done",say("已完成","已完成","達成済み"),false)+"</div>"+
            "<div class=ink-amount title=\""+say("当前清单勾选","目前清單勾選","表示中のチェック数")+
            "\"><b class=ink-count> / "+Format(marks.size())+say(" 项"," 項"," 件")+
            "</b><b class=ink-score> / "+Format(sum)+say(" 点"," 點"," pt")+"</b></div></div>"+
            "<p class=ink-none>"+say("这个筛选下没有条目","此篩選下沒有項目","この条件に該当する項目はありません")+
            "</p></div><nav class=atlas-links>"+Choice("#journal",say("回到清单顶部","回到清單頂部","リストの先頭へ"),false)+
            Choice("#milestones",say("核对奖励","核對獎勵","報酬の確認"),false)+"</nav></section>";
        if (!lookup.empty()) out+="<datalist id=within-achieve>"+lookup+"</datalist>";
        return out+"<script defer src=\"/assets/map.js?v="+web::MapRevision()+"\"></script>";
    }
