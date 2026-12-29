// Fixed feature pages use their own author-supplied names, team members
// and values. Do not cache a copy of the article, its ads or comments.
inline void ArticleTable(const Feed& feed,Note& n,const Grid& t) {
    if (t.size()<2 || t.front().empty()) return;
    auto site=feed.site;
    if (site=="moligod" && t[0][0]=="破韧位" && t[0].size()==4) {
        for (std::size_t r=1;r<t.size();++r) {
            if (t[r].size()!=4) continue;
            for (std::size_t c=1;c<4;++c) {
                auto& pair=t[r][c];
                auto split=pair.find("＋");
                if (split==Text::npos || pair.substr(0,split).find(t[r][0])==Text::npos) continue;
                Field(n,t[0][c],"源千代 · "+t[r][0]+" · "+pair.substr(split+View("＋").size()));
            }
        }
    } else if (site=="gamsgo" && (t.size()==3 || t.size()==4) && t[1].size()==3 && t[0][0].find("編成")!=Text::npos) {
        if (t.size()==3) {
            Text members;
            for (auto& name:t[1]) Join(members,name);
            Field(n,t[0][0].substr(0,t[0][0].find("編成")),members);
        } else if (t[2].size()==3) {
            for (int i=0;i<3;++i) {
                auto hero=t[1][i].substr(0,t[1][i].find(' '));
                if (!hero.empty() && t[2][i].starts_with("キボ")) Field(n,hero,t[2][i]);
            }
        }
    } else if (site=="oslink" && t[0][0]=="用途") {
        for (auto& row:t) if (row.size()==2) {
            auto cut=row[1].find("：");
            if (cut<66) Field(n,row[0],row[1].substr(0,cut));
        }
    } else if (site=="ali" && t[0][0].find("角色图鉴")!=View::npos) {
        Text grade,list;
        for (auto& row:t) {
            if (row.empty()) continue;
            if (One(row[0],{"五星","四星"})) {
                Field(n,grade,list);
                grade=row[0];list.clear();continue;
            }
            if (!grade.empty()) for (auto& name:row) if (name.size()<=24) Join(list,name);
        }
        Field(n,grade,list);
    } else if (site=="gamers" && t[0].size()==2 && t[0][1]=="兌換碼") {
        for (std::size_t i=1;i<t.size();++i)
            if (t[i].size()==2 && t[i][1].find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789")==View::npos)
                Field(n,t[i][1],t[i][0]);
    }
}
inline bool Feature(const Feed& feed,View html,Edition& out) {
    auto h=html.find("<h1");
    if (h==View::npos || html.find("</body>")==View::npos) return false;
    auto body=html.substr(h);
    Note n;
    auto end=body.find("</h1>");
    if (end==View::npos || end>4096) return false;
    n.title=TextOnly(body.substr(0,end));
    if (n.title.empty() || (n.title.find("星原")==View::npos && n.title.find("アズプロ")==View::npos &&
        n.title.find("旅跡測試")==View::npos)) return false;
    auto site=feed.site;
    auto in=[&](View needle){return body.find(needle)!=View::npos;};
    auto tags=[&](View label,std::initializer_list<View> keys) {
        Text names;
        for (auto entry:keys) if (in(entry)) Join(names,entry);
        Field(n,label,names);
    };
    if (site=="ghzs") {
        tags("样本",{"异色","星彩","闪光","异色闪光","星彩闪光"});
        tags("培养",{"六维","因子","潜能","变异","资质","星级","属性"});
    } else if (site=="gamer") {
        tags("旅跡測試",{"家園","奇波","戰鬥","探索","養成","界面展示"});
        tags("機制",{"自動化","牧場","農田","訂單","孵化","捕捉","進化","飛行","坐騎","料理","種植"});
    } else if (site=="gamege") {
        tags("地图筛选",{"奇波","宝箱","材料","秘境","矿石","任务","精英","传送点","收集物"});
        tags("标注",{"坐标","搜索","路线","筛选","标记","已完成","隐藏"});
    } else if (site=="d3") {
        tags("养成",{"星结卡","共鸣石台","喂食","进化","突变","因子","对决","家园"});
        tags("分工",{"突进","领域","治疗","控场","采集"});
    } else if (site=="game735") {
        tags("推薦奇波",{"森彩靈蝶","電鋸螳","燎焰熾龍","夢華九尾"});
        tags("隊伍分工",{"主輸出","破韌","治療","補位","飛行","探索"});
    } else if (site=="vgtip") {
        auto rest=body;
        while (!rest.empty()) {
            auto line=TextOnly(Block(rest,"<p","</p>"));
            auto split=line.find("，");
            if (split<3 || split>9 || line.size()>128 || line.find("→")==Text::npos ||
                line.substr(0,split).find_first_not_of("0123456789AB-")!=Text::npos) continue;
            auto route=line.substr(split+3);
            Field(n,line.substr(0,split),route.substr(0,route.find("，")));
        }
    } else {
        auto remaining=body;
        while (!remaining.empty()) {
            auto table=Block(remaining,"<table","</table>");
            if (!table.empty()) ArticleTable(feed,n,Table(table));
        }
    }
    if (site=="moligod") {
        for (auto pair:{"兰香子＋璐璐卡","兰香子＋星临者","璐璐卡＋星临者"}) {
            if (!in(pair)) continue;
            Text names=pair;
            names.replace(names.find("＋"),3," · ");
            Field(n,"双辅助","源千代 · "+names);
        }
    }
    auto stamp=Published(Between(html,"datePublished\":\"","\""));
    if (!stamp) stamp=Published(Between(body,"<time datetime=\"","\""));
    if (n.fields.empty() || !Add(feed,out,"/"+Text(feed.path),std::move(n))) return false;
    out.pages.back().day=stamp;
    return true;
}
