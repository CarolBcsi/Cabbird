// The chart compares readings made on acquisition. Guide estimates and
// optional talents are different measures and live behind separate links.
bool HasAcquisition(int source) {
    return IsHatchSource(source) || source==-4 || source==-3 || source==-2 ||
           source==1 || source==2 || source==5 || source==6;
}

string LaborRoutes(const Filter& f,int active=0,int job=0,bool talents=false) {
    const string anchor=talents?"talents":job?"work-"+to_string(job):"labor";
    const Words say{f};
    string links;
    for (int source:{-2,-4,-5,-6,-7}) {
        if (source==active) continue;
        auto next=TopicFilter(f,source);
        next.species=f.species;
        auto label=source==-2?say("特殊捕捉","特殊捕捉","特殊捕獲"):
            source==-4?say("无变种捕捉","無變種捕捉","通常捕獲"):
            source==-5?say("有原蛋孵化","有原蛋孵化","卵判明"):
            source==-6?say("原蛋未读","原蛋未讀","卵不明"):say("推定孵化","推定孵化","孵化推定");
        links+="<a href=\""+Url(next,anchor)+"\">"+label+"</a>";
    }
    return "<nav class=labor-links>"+links+"</nav>";
}
struct WorkLabel {
    int id;
    const char *slug,*cn,*tw,*ja;
};
constexpr WorkLabel workTitles[]{
    {1,"kindling","燃火","燃火","点火"},{2,"handiwork","手工","手工","手作業"},
    {3,"logging","伐木","伐木","伐採"},{4,"elemental","元素","元素","元素"},
    {5,"farming","耕作","耕作","畑仕事"},{6,"watering","浇水","澆水","水やり"},
    {7,"mining","采矿","採礦","採鉱"},{9,"tending","照料","照料","世話"},
    {11,"smithing","锻造","鍛造","鍛造"}
};

string WorkUrl(const Filter& f,const WorkLabel& job) {
    auto next=f;
    next.edition=f.language;
    next.book="work";
    next.collection="guide";
    next.reference="job-"s+job.slug;
    next.q.clear();
    next.page=1;
    return AtlasUrl(next,"work",0,true);
}
string WorkArt(const Filter& f,const WorkLabel& job) {
    if (!f.directory) return {};
    const auto& p=f.directory->journey.shelf[web::journey::StaffJP];
    if (p) for (const auto& row:p->rows) {
        if (row.key!="job-"s+job.slug || row.icon.empty() || !web::library::detail::Icon(row.icon)) continue;
        return "<img alt=\"\" width=42 height=42 loading=lazy decoding=async referrerpolicy=no-referrer src=\""+
            string(web::guideHost)+Escape(row.icon)+"\">";
    }
    return {};
}
string LaborPanel(const Stats& s) {
    const auto& f=s.filter;
    if (!HasAcquisition(f.source) && f.source!=3) return {};
    const Words say{f};
    const int selected=HasKindPanels(f)?f.aptitude:0;
    const auto heading=say("家园工种评分","家園工種評分","ホーム作業評価");
    if (f.source==3)
        return "<section class=\"panel labor-study\" id=labor><h2>"+heading+"</h2><p class=note>"+
            say("遇见时还不知道个体的天赋和评分。请选择获取途径，查看读到的工种与分值。",
                "遇見時還不知道個體的天賦與評分。請選擇取得途徑，查看讀到的工種與分數。",
                "遭遇だけでは個体の才能と作業評価が分かりません。入手方法を選んで集計をご覧ください。")+
            "</p>"+LaborRoutes(f)+"</section>";
    LaborCounts group;
    for (int k=0;k<6;++k) {
        if (selected && k!=selected%6) continue;
        group.read+=s.labor[k].read;
        for (const auto& [job,bins]:s.labor[k].scores)
            for (const auto& [score,count]:bins) group.scores[job][score]+=count;
    }
    string missing;
    for (const auto& role:workTitles) if (!group.scores.contains(role.id) || group.scores.at(role.id).empty())
        missing+="<p class=\"job-absent note\" id=work-"+to_string(role.id)+">"+say(role.cn,role.tw,role.ja)+
            say(" · 当前范围没有这个工种的评分"," · 目前範圍沒有這個工種的評分"," · この条件では評価未取得")+"</p>";
    auto routes=LaborRoutes(f,f.source);
    auto directory="<nav class=labor-links><a href=\""+AtlasUrl(f,"work")+"\">"+
        say("对照派驻攻略","對照派駐攻略","配置候補を比較")+" →</a><a href=\""+AtlasUrl(f,"talent")+"\">"+
        say("查家园天赋图鉴","查家園天賦圖鑑","ホーム才能図鑑")+" →</a><a href=\""+GuideToolUrl(f,"staff")+"\">"+
        say("家园排班","家園排班","農園の配置")+" →</a></nav>";
    auto which=selected?say.Kind(selected%6)+" · ":""s;
    if (!group.read || !s.total.published) {
        return "<section class=\"panel labor-study\" id=labor>"+PanelTitle(heading,which+
            say("等待有效样本","等待有效樣本","集計待ち"))+"<p class=note>"+
            say("这组还没有完整的获取时评分。旧日报和没读到的分值不记作 0 分。",
                "這組還沒有完整的取得時評分。舊日報與沒讀到的分數不列為 0 分。",
                "この条件で入手時の評価は未集計です。旧版と未取得の記録は 0 点に含めません。")+
            "</p>"+missing+routes+directory+"</section>";
    }
    auto count=[&](Number n){return Format(n)+say(" 只"," 隻"," 匹");};
    auto title=which+say("完整读取 ","完整讀取 ","取得済み ")+count(group.read);
    string out="<section class=\"panel labor-study\" id=labor>"+PanelTitle(heading,title)+
        "<p class=note>"+say("统计捕捉或孵化时的工种分。一只可以有多个工种，每项分布只用读到该工种的奇波作分母。",
            "統計捕捉或孵化時的工種分。一隻可有多個工種，每項分佈只用讀到該工種的奇波作分母。",
            "捕獲・孵化時の評価です。複数適性のあるキボは各作業で数え、作業ごとに集計した個体数を分母とします。")+"</p>";
    Number low=10000,high=1;
    for (const auto& [_,bins]:group.scores) if (!bins.empty()) {
        low=std::min(low,bins.begin()->first);high=std::max(high,bins.rbegin()->first);
    }
    out+=missing+"<div class=labor-legend><span>"+say("分数从低到高，点越大占比越高","分數由低至高，點越大佔比越高","左から右へ高得点、点の大きさは割合")+
         "</span><b>"+Format(low)+(low==high?"":" – "+Format(high))+say(" 分"," 分"," 点")+"</b></div>";
    auto position=[&](Number score){return high==low?"50%"s:Width(score-low,high-low);};
    for (const auto& role:workTitles) {
        auto found=group.scores.find(role.id);
        if (found==group.scores.end() || found->second.empty()) continue;
        const auto& scores=found->second;
        Number total=0;
        long double sum=0;
        for (auto [score,n]:scores) {total+=n;sum+=static_cast<long double>(score)*n;}
        if (!total) continue;
        auto name=say(role.cn,role.tw,role.ja);
        string range=Format(scores.begin()->first);
        if (scores.size()>1) range+=" – "+Format(scores.rbegin()->first);
        string ref="work-"+to_string(role.id);
        constexpr int perPage=48;
        const int bins=static_cast<int>(scores.size());
        const int pages=(bins+perPage-1)/perPage;
        const int page=f.workJob==role.id?std::min(f.workPage,pages):1;
        const int first=(page-1)*perPage, last=std::min(first+perPage,bins);
        const auto portion=pages>1?" · "+to_string(first+1)+"–"+to_string(last)+" / "+to_string(bins)+
            say(" 档"," 檔"," 種"):""s;
        out+="<details class=\"more job-result\" id="+ref+(f.workJob==role.id?" open":"")+"><summary>"+WorkArt(f,role)+
             "<span class=job-caption><b>"+name+"</b><small>"+count(total)+portion+"</small></span>"
             "<span class=job-points aria-hidden=true>";
        // Horizontal distance uses the same observed scale for every job.
        // Each dot is one *observed* value. Breaks and singletons stay visible.
        // Each page keeps the full denominator, mean and common scale.
        auto cursor=scores.begin();
        std::advance(cursor,first);
        string exact;
        for (int index=first;index<last;++index,++cursor) {
            const auto [score,n]=*cursor;
            const auto scale=std::sqrt(double(n)/double(total));
            auto line=Format(score)+say(" 分"," 分"," 点")+" · "+count(n)+" · "+Ratio(n,total);
            out+="<i title=\""+line+"\" style=\"--at:"+position(score)+";--size:"+Decimal(6+15*scale,2)+
                "px;--rank:"+to_string(index%3)+";--wait:"+to_string(index%16*26)+"ms\"></i>";
            exact+="<li><b>"+Format(score)+say(" 分"," 分"," 点")+"</b><span>"+count(n)+"</span><small>"+Ratio(n,total)+"</small></li>";
        }
        string browse;
        if (pages>1) {
            auto link=[&](int target,const string& title) {
                auto next=f;
                next.workJob=role.id;
                next.workPage=target;
                return "<a href=\""+Url(next,ref)+"\">"+title+"</a>";
            };
            browse="<nav class=labor-links>";
            if (page>1) browse+=link(page-1,say("← 上一页","← 上一頁","← 前へ"));
            browse+="<span>"+to_string(page)+" / "+to_string(pages)+"</span>";
            if (page<pages) browse+=link(page+1,say("下一页 →","下一頁 →","次へ →"));
            browse+="</nav>";
        }
        out+="</span><span class=job-mean><small>"+say("均分","均分","平均")+"</small><b>"+
            Decimal(static_cast<double>(sum/total),1)+"</b><small>"+range+say(" 分"," 分"," 点")+
            "</small></span></summary><div class=job-detail><p class=note>"+
            say("该工种占完整读取个体的 ","此工種佔完整讀取個體的 ","全適性記録に占める割合 ")+
            Ratio(total,group.read)+" · "+Format(total)+" / "+Format(group.read)+"</p>"+browse+"<ol class=job-exact>"+exact+"</ol>"+browse+
            "<nav class=labor-links><a href=\""+WorkUrl(f,role)+"\">"+name+" · "+
            say("适用奇波与设施","適用奇波與設施","配置候補と施設")+" →</a>";
        auto next=f;
        next.edition=f.language;
        next.book="talent";
        next.q=name;
        next.page=1;
        out+="<a href=\""+AtlasUrl(next,"talent",0,true)+"\">"+name+" · "+
            say("天赋效果","天賦效果","才能効果")+" →</a></nav></div></details>";
    }
    return out+"<p class=note>"+say("展开工种可看各分值的只数和占比。攻略里的世界等级估值另列。",
         "展開工種可看各分數的個體數與佔比。攻略中的世界等級估值另列。",
         "作業を開くと点数ごとの内訳を確認できます。攻略のワールドレベル別推定値は別集計です。")+"</p>"+routes+directory+"</section>";
}
