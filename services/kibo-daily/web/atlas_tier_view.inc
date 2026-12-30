    string TierName(int id) const {
        auto title=MemberTitle(id);
        if (title.empty() || title[0]=='#') {
            if (data.matches) if (auto* obj=data.matches->Get(strategy::Kibo(id)?"kibo":"hero",id)) {
                if (!obj->Name(lang).empty()) return string(obj->Name(lang));
                if (auto* page=Preferred(*obj,"wiki")) return page->note->title;
            }
        }
        return title;
    }
    string TierTitle() const {return say("自定义排行","自訂排行","ティア表作成");}
    string TierURL(int kind,const web::tiers::Board& board={},string_view section="my-board") const {
        auto next=TaskFilter("tiers");
        next.plan.calculated=true; next.plan.values[0]=kind;
        next.plan.board=web::tiers::Text(board);
        auto u=AtlasUrl(next,"tools",0,true);
        u.replace(u.rfind('#')+1,string::npos,section);
        return u;
    }
    string TierFrom(int reviewer,const web::sources::facts::Sheet& sheet) const {
        namespace rt=web::ratings;
        if (!data.matches) return {};
        std::map<int,std::vector<int>> order;
        std::set<int> used;
        for (auto& row:sheet.rows) {
            if (row[1]=="—") continue;
            int level=rt::Level(row[1]);
            auto* h=readings::RatedHero(*data.matches,rt::SourceOf(reviewer).site,row[0]);
            if (h && level>=0 && used.insert(h->id).second) order[level].push_back(h->id);
        }
        if (order.empty() || order.size()>8) return {};
        web::tiers::Board b;
        for (auto& [level,ids]:order) {
            auto row=web::tiers::NewBand(int(b.size()));
            row.title=rt::tiers[level]; row.members=std::move(ids); b.push_back(std::move(row));
        }
        return TierURL(1,b);
    }
    string TierDesk() const {
        namespace tr=web::tiers;
        auto v=f.plan.calculated?f.plan.values:toolbox::Initial(toolbox::tierPlan);
        int kind=v[0],part=v[1];
        bool pet=kind==2;
        tr::Board b;
        if (!tr::Read(kind,f.plan.board,b)) return {};
        std::set<int> used,present;
        for (auto& row:b) for (int id:row.members) used.insert(id);
        ListByName groups;
        std::vector<int> pool;
        auto add=[&](int id,int group,string tag,bool match) {
            if (!tr::Entity(kind,id) || !present.insert(id).second) return;
            if (group && std::none_of(groups.begin(),groups.end(),[&](auto& x){return x.second==group;}))
                groups.emplace_back(tag,group);
            if (!used.contains(id) && (!part || part==group) && match) pool.push_back(id);
        };
        if (pet) {
            for (auto& p:atlas::All(data.pets,f.region)) {
                bool match=Match(PetTitle(p.id)) || Match(to_string(p.id)) || Match(p.number);
                if (!match) for (auto& a:atlas::Aliases(data.pets,p.id)) if (Match(a.name)) {match=true;break;}
                add(p.id,p.stage>0?p.stage:6,p.stage>0?to_string(p.stage)+say(" 阶"," 階"," 段階"):
                    say("其他","其他","その他"),match);
            }
        } else {
            auto* battles=Battles();
            auto found=web::heroes::List(data.heroes,false,language,f.q,f.region);
            std::set<int> ids;
            for (auto& r:found) ids.insert(r.id);
            for (auto& r:web::heroes::List(data.heroes,false,language,{},f.region)) {
                auto job=battles && battles->heroes.contains(r.id)?battles->heroes.at(r.id).career:0;
                add(r.id,job,job?BattleLabel(combat::Profession,job):""s,ids.contains(r.id));
            }
            if (data.matches) for (auto& [key,subject]:data.matches->objects) {
                if (key.first!="hero" || present.contains(key.second) || !Preferred(subject,"wiki")) continue;
                add(key.second,0,{},Match(subject.search)||Match(TierName(key.second))||Match(to_string(key.second)));
            }
        }
        std::sort(groups.begin(),groups.end(),[](auto& l,auto& r){return l.second<r.second;});
        const int n=int(b.size());
        string title=Label(pet?"kibo":"hero")+" · "+TierTitle(), share=TierURL(kind,b);
        string out="<section id=tiers><h2>"+TierTitle()+"</h2><nav class=atlas-links>"+
            Choice(pet?TierURL(1):share,Label("hero"),!pet)+
            Choice(pet?share:TierURL(2),Label("kibo"),pet)+
            Choice(RateURL(),RatingTitle(),false)+
            Choice(ToolAddress(pet?"duel":"squad"),pet?DuelName():SquadName(),false)+"</nav>";
        out+="<p>"+say("先在候选区或榜内选中一个或多个头像，再点目标档。也可将头像拖入档位。点击名字查看图鉴。",
            "先在候選區或榜內選取一個或多個頭像，再按目標檔。也能把頭像拖入指定檔。點名字查看圖鑑。",
            "候補か表のアイコンを複数選択し、移動先の段を押します。ドラッグで移動、名前で図鑑を開けます。")+"</p>";
        auto item=[&](int id) {
            auto name=TierName(id);
            auto art=pet?Portrait(f,id,56,true):!web::PortraitSources(data,id).empty()?
                Photo("/icons/"+to_string(id)+".webp",56):""s;
            auto label=Escape(name);
            return "<li data-tile><label draggable=true title=\""+label+"\"><input type=checkbox name=card value="+
                to_string(id)+" aria-label=\""+label+"\"><span>"+(art.empty()?"◇"s:art)+"</span></label>"+
                (present.contains(id)?Choice(AtlasUrl(f,pet?"kibo":"hero",id),label,false):"<span>"+label+"</span>")+"</li>";
        };
        auto button=[&](int op,const string& caption,string extra="") {
            return "<button type=submit name=arrange value="+to_string(op)+extra+">"+caption+"</button>";
        };
        out+="<form id=tier-maker action=\"/atlas#my-board\" method=get>"+ToolInputs("tiers")+
            Hidden("kind",to_string(kind))+Hidden("board",tr::Text(b))+
            "<button type=submit hidden name=arrange value=0 formaction=\"/atlas#candidates\"></button>"+
            "<article id=my-board><header><h3>"+title+"</h3><small>"+to_string(used.size())+" / "+
            to_string(present.size())+"</small></header>";
        for (int i=0;i<n;++i) {
            auto& row=b[i];
            out+="<section class=tier-band style=\"--ink:#"+row.ink+"\">"+
                button(i+1,Escape(row.title)," data-move")+"<ul class=tier-cards>";
            for (int id:row.members) out+=item(id);
            if (row.members.empty()) out+="<li class=vacant>"+say("待放入","待放入","空き")+"</li>";
            out+="</ul></section>";
        }
        out+="</article>";
        if (used.empty() && !pet) out+="<p class=atlas-meta>"+say("也可以到角色分榜选现成的评价，带入这里再调整。",
            "也可以到角色分榜選既有的評價，帶入這裡再調整。","評価の比較から元の表を選んで編集することもできます。")+"</p>";
        out+="<div class=tier-bar><a href=#candidates>"+say("选头像","選頭像","候補へ")+"</a>";
        for (int i=0;i<n;++i)
            out+=button(i+1,Escape(b[i].title)," style=\"--ink:#"+b[i].ink+"\" data-move");
        out+=button(n+1,say("移回候选","移回候選","候補に戻す"))+"</div>";
        out+="<div class=tier-options>"+button(40,say("往前一位","往前一位","一つ前へ"))+
            button(41,say("往后一位","往後一位","一つ後へ"))+
            "<button type=reset>"+say("取消选择","取消選擇","選択解除")+"</button></div>";
        out+="<details class=tier-controls><summary>"+say("档名、颜色与顺序","檔名、顏色與順序","段の名前・色・順番")+
            "</summary><p>"+say("档名不超过 10 个字，可用中日文、字母和数字。分享时会显示档名，请勿填写个人信息。删除一档会把其中的头像移回候选区。",
            "檔名不超過 10 個字，可用中日文、字母和數字。分享時會顯示檔名，請勿填入個人資料。刪除時頭像會回到候選區。",
            "名前は日本語・英数字など 10 文字以内。共有するため個人情報は入力しないでください。段を削除すると中身は候補に戻ります。")+"</p>";
        for (int i=0;i<n;++i) {
            auto s=to_string(i),nr=to_string(i+1);
            out+="<div><label>"+nr+"<input required maxlength=10 name=band"+s+" value=\""+Escape(b[i].title)+
                "\" aria-label=\""+say("档名","檔名","段の名前")+nr+"\"></label>"+
                "<input type=color name=ink"+s+" value=\"#"+b[i].ink+"\" aria-label=\""+say("颜色","顏色","色")+nr+"\">";
            if (i) out+=button(30+i,"↑"," aria-label=\""+say("上移","上移","上に移動")+nr+"\"");
            if (n>1) out+=button(20+i,say("删除","刪除","削除"));
            out+="</div>";
        }
        out+="<div>"+button(0,say("应用","套用","適用"))+(n<8?button(10,say("增加一档","增加一檔","段を追加")):""s)+
            Choice(TierURL(kind),say("全部重置","全部重設","全てリセット"),false)+"</div></details>";
        out+="<nav class=tier-options><a data-share href=\""+share+"\">"+say("分享当前榜单","分享目前榜單","共有用リンク")+"</a>"+
            "<button type=button hidden data-board-png>"+say("保存为图片","儲存為圖片","画像で保存")+"</button>"+
            "<button type=button hidden data-board-save>"+say("本机保存","本機儲存","この端末に保存")+"</button>"+
            "<a hidden data-board-open>"+say("打开已存","開啟已存","保存分を開く")+"</a>"+
            "<button type=button hidden data-board-forget>"+say("删除已存","刪除已存","保存を解除")+"</button></nav>"+
            "<p class=atlas-meta role=status data-board-result data-copy=\""+say("分享链接已复制","分享連結已複製","リンクをコピーしました")+
            "\" data-saved=\""+say("已在本机保存","已在本機儲存","保存しました")+"\" data-removed=\""+
            say("已删除本机存档","已刪除本機存檔","保存分を削除しました")+"\" data-picture=\""+
            say("图片已生成。个别头像无法导出时保留名字。","圖片已生成。無法匯出的頭像會保留名字。","画像を作成しました。読み込めない画像は名前で表示します。")+
            "\">"+say("分享会生成独立链接，可复制链接或收藏。保存只记录已应用的排行。","分享會產生獨立連結，可複製或收藏。儲存只記錄已套用的排行。",
            "共有用リンクはコピーやブックマークが可能です。適用済みの並びだけが保存対象です。")+"</p>";
        out+="<section id=candidates><h3>"+say("候选","候選","候補")+" · "+to_string(pool.size())+"</h3>"+
            "<div class=tier-find><input type=search name=q maxlength=24 value=\""+Escape(f.q)+"\" placeholder=\""+
            say("名字或编号","名字或編號","名前・番号")+"\" aria-label=\""+say("搜索候选","搜尋候選","候補検索")+"\">"+
            DraftSelect("narrow",part,pet?say("进阶","進階","段階"):say("职责","職責","役割"),groups,say("全部","全部","すべて"))+
            button(0,say("筛选","篩選","検索")," formaction=\"/atlas#candidates\"")+
            Choice(TierURL(kind,b,"candidates"),say("清除筛选","清除篩選","絞り込み解除"),false)+"</div>";
        if (pool.empty()) out+="<p>"+say("当前没有候选。可以清除筛选，或将榜内头像移回。","目前沒有候選。可清除篩選，或將榜內頭像移回。","候補がありません。絞り込みを解除するか、表から候補へ戻してください。")+"</p>";
        constexpr std::size_t batch=36;
        for (std::size_t i=0;i<pool.size();i+=batch) {
            auto end=std::min(i+batch,pool.size());
            if (pool.size()>batch) out+=string("<details class=tier-folio")+(i?"":" open")+"><summary>"+
                to_string(i+1)+"–"+to_string(end)+" · "+Escape(TierName(pool[i]))+" … "+Escape(TierName(pool[end-1]))+"</summary>";
            out+="<ul class=tier-cards>";
            for (auto j=i;j<end;++j) out+=item(pool[j]);
            out+="</ul>";
            if (pool.size()>batch) out+="</details>";
        }
        out+="</section></form><small class=atlas-meta>アズプロ.com · "+say("自选排序","自選排序","自由な並び順")+"</small>";
        return out+"</section><script defer src=\"/assets/map.js?v="+web::MapRevision()+"\"></script>";
    }
