
    using Mark=web::world::Mark;

    string Local(const web::world::Name& names,int id) const {
        if (lang==2 && !names[1].empty()) return names[1];
        if (!names[0].empty()) return Ink(names[0]);
        if (!names[1].empty()) return names[1];
        return "#"+to_string(id);
    }
    string Location(int id,bool plane) const {
        if (!id) return {};
        if (plane) {
            auto it=data.world->planes.find(id);
            if (it!=data.world->planes.end()) return Local(it->second.name,id);
        } else {
            auto it=data.world->regions.find(id);
            if (it!=data.world->regions.end()) return Local(it->second,id);
        }
        return "#"+to_string(id);
    }
    string Landmark(int id) const {
        switch (id) {
        case 1:return say("世界首领","世界首領","ワールドボス");
        case 2:return say("宝箱","寶箱","宝箱");
        case 3:return say("探索挑战","探索挑戰","探索チャレンジ");
        case 4:return say("星原机关","星原機關","星原ギミック");
        case 5:return say("乌咪","烏咪","ウミ");
        case 6:return say("阅读物","閱讀物","読み物");
        case 7:return say("传送门","傳送門","ゲート");
        case 8:return say("奇波谜题","奇波謎題","キボの謎解き");
        case 9:return say("精灵谜题","精靈謎題","精霊の謎解き");
        case 10:return say("生物谜题","生物謎題","生き物の謎解き");
        case 11:return say("星节点","星節點","星の節点");
        case 12:return say("采集建筑","採集建築","採取施設");
        default:return {};
        }
    }
    string WhereKind(int kind) const {
        switch (kind) {
        case web::world::Wild:return say("野外","野外","野外");
        case web::world::Combat:return say("战斗","戰鬥","戦闘");
        case web::world::Boss:return say("首领","首領","ボス");
        case web::world::Egg:return Label("egg");
        case web::world::Gather:return say("采集","採集","採取");
        default:return say("探索","探索","探索");
        }
    }
    const web::world::Sites& Spots(string_view section) const {
        auto& s=*data.world;
        if (section=="egg") return s.eggs;
        if (section=="item") return s.items;
        if (section=="place") return s.sites;
        return s.pets;
    }
    string FieldURL(string_view section,int id=0) const {
        auto next=f;
        next.book="field";next.entry=id;next.page=1;next.collection=section;
        next.q.clear();next.reference.clear();
        return AtlasUrl(next,"field",id,true);
    }
    string Locate(string_view section,int id) const {
        if (!id) return {};
        auto links=MapLinks(section,id);
        if (!data.world) return links;
        auto& items=Spots(section);
        auto it=items.find(id);
        if (it==items.end()) return links;
        return links+Choice(FieldURL(section,id),Icon(Glyph::Compass)+
            say("地图位置","地圖位置","マップ")+" · "+to_string(it->second.size()),false);
    }
    string PlaceTitle(string_view section,int id) const {
        if (section=="place") return Landmark(id);
        if (section=="kibo") return PetTitle(id);
        if (auto row=Linked(Kind(section),id)) return TitleFor(Kind(section),id,*row);
        return "#"+to_string(id);
    }
    static string WorldNumber(int v) {
        auto n=std::abs(v);
        auto result=(v<0 ? "-" : "")+to_string(n/1000);
        if (n%1000) {
            auto part=to_string(n%1000+1000).substr(1);
            while (!part.empty() && part.back()=='0') part.pop_back();
            result+="."+part;
        }
        return result;
    }
    using Offset=std::pair<double,double>;
    struct Window {
        double x=0,y=0,span=1;
        bool zoom() const {return span<.99;}
    };
    static Offset Project(const Mark& m,const web::world::Plane& plane) {
        const auto dx=static_cast<double>(m.x-plane.x)/plane.width;
        const auto dz=static_cast<double>(m.z-plane.z)/plane.height;
        double u=dx,v=-dz;
        if (plane.rotation==180) {u=-dx;v=dz;}
        else if (plane.rotation==90) {u=dz;v=dx;}
        else if (plane.rotation==270) {u=-dz;v=-dx;}
        return {u,v};
    }
    static bool OnSheet(Offset p) {return std::abs(p.first)<=.5 && std::abs(p.second)<=.5;}
    static Window Frame(const std::vector<Mark>& rows,std::size_t start,std::size_t end,
                        const web::world::Plane& plane) {
        double left=.5,right=-.5,top=.5,bottom=-.5;
        for (auto j=start;j<end && rows[j].plane==rows[start].plane;++j) {
            auto p=Project(rows[j],plane);
            if (!OnSheet(p)) continue;
            left=std::min(left,p.first);right=std::max(right,p.first);
            top=std::min(top,p.second);bottom=std::max(bottom,p.second);
        }
        if (left>right) return {};
        // A lone discovery needs its surroundings. A group gets a closer
        // crop, while keeping all true locations inside the visible square.
        const auto span=std::max({(right-left)*1.32,(bottom-top)*1.32,
                                 right==left && top==bottom ? .46 : .116});
        if (span>.86) return {};
        auto center=[&](double a,double b) {return std::clamp((a+b)/2,(span-1)/2,(1-span)/2);};
        return {center(left,right),center(top,bottom),span};
    }
    static string MarkerPosition(Offset at,Window frame,std::vector<Offset>& labels,string prefix) {
        auto u=(at.first-frame.x)/frame.span,v=(at.second-frame.y)/frame.span;
        auto percent=[](double x){return WorldNumber(static_cast<int>(std::round((.5+x)*100000)))+"%";};
        // Lay out number labels on a virtual square, connected by fine
        // leaders. The ground coordinate itself never moves. Worst case is
        // 24 labels, so a 7 by 7 lattice has room even at phone width.
        auto free=[&](double x,double y) {
            if (std::abs(x)>.431 || std::abs(y)>.431) return false;
            for (auto [a,b]:labels)
                if (std::abs(a-x)<.132 && std::abs(b-y)<.116) return false;
            return true;
        };
        double x=std::clamp(u,-.424,.424),y=std::clamp(v,-.424,.424);
        if (!free(x,y)) {
            double best=5;
            for (int ix=-9;ix<=9;++ix) for (int iy=-9;iy<=9;++iy) {
                const auto nx=ix*.047,ny=iy*.047;
                auto distance=(nx-u)*(nx-u)+(ny-v)*(ny-v);
                if (distance<best && free(nx,ny)) { x=nx;y=ny;best=distance; }
            }
        }
        labels.emplace_back(x,y);
        const auto length=std::hypot(u-x,v-y);
        return prefix+"x:"+percent(x)+";"+prefix+"y:"+percent(y)+";"+
               prefix+"r:"+Decimal(100*length,4)+"cqw;"+prefix+"a:"+
               Decimal(std::atan2(v-y,u-x),5)+"rad";
    }

    string Gazetteer(string_view section,const std::vector<Mark>& sites) const {
        const auto title=Escape(PlaceTitle(section,f.entry));
        string out="<div class=atlas-trail>";
        if (section!="place")
            out+=Choice(AtlasUrl(f,section,f.entry),Label(section)+" · "+title+" →",false);
        out+="</div><h2 class=atlas-heading>"+title+" <small>"+to_string(sites.size())+
            say(" 处"," 處"," か所")+"</small></h2>";
        string caption;
        if (section=="kibo") {
            if (f.entry==500313) caption=say("每周特殊来源。","每週特殊來源。","週単位の特別な出現枠です。");
            caption+=say("战斗点表示该奇波在敌人编组中，能否捕捉以游戏为准。",
                         "戰鬥點表示該奇波在敵人編組中，能否捕捉以遊戲為準。",
                         "戦闘地点は敵編成に含まれる場所です。捕獲できるかはゲーム内で確認してください。");
        }
        out+="<p class=atlas-meta>"+caption+say("标有 ◇ 的地点有出现条件。选编号可对照坐标。",
              "標有 ◇ 的地點有出現條件。選編號可對照座標。","◇ は出現条件あり。番号で座標を確認できます。")+"</p>";
        constexpr std::size_t batch=24;
        auto pages=(sites.size()-1)/batch+1;
        auto page=std::min<std::size_t>(f.page,pages);
        auto start=(page-1)*batch,end=std::min(start+batch,sites.size());
        if (pages>1) out+=Pager("field",page,pages,f.entry);
        for (std::size_t i=start;i<end;) {
            const auto id=sites[i].plane;
            const auto it=data.world->planes.find(id);
            const bool mapped=it!=data.world->planes.end() && f.directory;
            const auto area=Escape(Location(id,true));
            string pins,rows,leaders;
            std::vector<Offset> labels,overview;
            Window frame;
            if (mapped) frame=Frame(sites,i,end,it->second);
            auto base=i;
            while (i<end && sites[i].plane==id) {
                auto& m=sites[i++];
                auto index=to_string(i);
                auto name=Escape(Location(m.region,false));
                if (name.empty()) name=area;
                string pos;
                if (mapped) {
                    auto at=Project(m,it->second);
                    if (OnSheet(at)) {
                        pos=MarkerPosition(at,frame,labels,"--p");
                        if (frame.zoom()) pos+=";"+MarkerPosition(at,{},overview,"--o");
                    }
                }
                if (!pos.empty()) leaders+="<i aria-hidden=true data-spot="+index+" style=\""+pos+"\"></i>";
                auto line=name+" · "+WhereKind(m.kind)+(m.conditional ? " ◇" : "");
                if (!pos.empty()) pins+="<a id=pin"+index+" data-spot="+index+
                    " style=\""+pos+"\" href=\"#site"+index+"\" title=\""+line+"\" aria-label=\""+
                    index+" · "+line+"\">"+index+"</a>";
                rows+="<li id=site"+index+" data-spot="+index+"><a href=\"#"+
                    (pos.empty() ? "entries" : "pin"+index)+"\"><em>"+index+"</em><span>"+line+
                    "<small>X "+WorldNumber(m.x)+"　Z "+WorldNumber(m.z)+"　Y "+WorldNumber(m.y)+"</small></span></a></li>";
            }
            out+="<h3>"+area+" <small>"+to_string(base+1)+"–"+to_string(i)+"</small></h3><div class=field-layout>";
            if (!pins.empty()) {
                const auto url="https://raw.githubusercontent.com/X-Zero-L/AzurPromiliaData/main/apc/map_textures/"+
                               it->second.art+".webp";
                string controls,offset;
                out+="<figure class=field-map>";
                if (frame.zoom()) {
                    const auto tag="wide-"+to_string(base+1);
                    auto wide=say("查看全图","檢視全圖","全体図");
                    auto close=say("放大点位","放大地點","拡大図");
                    out+="<input class=field-wide type=checkbox id="+tag+" aria-label=\""+wide+"\">";
                    controls="<label for="+tag+">"+Icon(Glyph::Compass)+"<span>"+wide+"</span><span>"+
                        close+"</span></label>";
                    offset=" style=\"--cx:"+Decimal(-100*(frame.x+.5-frame.span*.5),5)+
                        "%;--cy:"+Decimal(-100*(frame.y+.5-frame.span*.5),5)+
                        "%;--enlarge:"+Decimal(1/frame.span,6)+"\"";
                }
                out+="<div"+offset+"><img alt=\""+area+"\" decoding=async loading=lazy width=1024 height=1024 "
                    "referrerpolicy=no-referrer src=\""+url+"\">"+leaders+pins+"</div><figcaption>"+controls+
                    Outbound(url,say("打开原图","開啟原圖","原寸で見る")+" ↗")+"</figcaption></figure>";
            }
            out+="<ol class=field-rows>"+rows+"</ol></div>";
        }
        if (pages>1) out+=Pager("field",page,pages,f.entry);
        return out;
    }

    string Fields() const {
        if (!data.world) return "<div class=atlas-empty><p>"+
            say("暂时无法载入地图。可先去互动地图查找位置。","暫時無法載入地圖。可先去互動地圖查詢位置。",
                "マップを読み込めません。公開マップでも場所を確認できます。")+"</p>"+
            Outbound(lang==2 ? "https://promilia.wiki/ja/map" : "https://promilia.wiki/map",
                say("星原档案室 · 互动地图","星原檔案室 · 互動地圖","星原資料室 · マップ")+" ↗")+"</div>";
        string section=f.collection.empty()?"kibo":f.collection;
        const auto& sites=Spots(section);
        string out="<div class=atlas-locale><div>"+(f.entry?MapLinks(section,f.entry):
            Choice(MapTarget(),Icon(Glyph::Compass)+Label("map")+" →",false));
        for (auto key:{"kibo","egg","item","place"}) {
            auto title=key==string_view("place") ? WhereKind(web::world::Landmark) :
                key==string_view("item") ? WhereKind(web::world::Gather) : Label(key);
            out+=Choice(FieldURL(key),title+" "+to_string(Spots(key).size()),section==key);
        }
        out+="</div></div><p class=atlas-meta>"+
             say("国服静态点位，仅供其他服参考。已排除停用点。","國服靜態點位，僅供其他服參考。已排除停用點。",
                 "中国版の静的な位置情報です。無効な地点は除外済みです。")+
             " "+Outbound("https://github.com/X-Zero-L/AzurPromiliaData","APC "+Escape(data.world->version))+"</p>";
        if (f.entry) {
            auto it=sites.find(f.entry);
            return out+(it==sites.end()?Empty():Gazetteer(section,it->second));
        }
        std::vector<Card> rows;
        for (const auto& [id,marks]:sites) {
            auto title=PlaceTitle(section,id);
            bool found=Match(title) || Match(to_string(id));
            std::set<int> regions;
            string area;
            for (const auto& m:marks) {
                if (!found && (Match(Location(m.plane,true)) || Match(Location(m.region,false)) ||
                               Match(WhereKind(m.kind)))) found=true;
                if (regions.insert(m.plane).second) area+=(area.empty()?"":" · ")+Location(m.plane,true);
            }
            if (!found) continue;
            string picture;
            if (section=="kibo") picture=Portrait(f,id,64,true);
            else if (section!="place") {
                auto type=Kind(section);
                if (auto r=Linked(type,id)) picture=Photo(IconPath(type,id,*r));
            }
            auto next=f;next.collection=section;next.page=1;
            rows.push_back({AtlasUrl(next,"field",id,true),title,
                to_string(marks.size())+say(" 处 · "," 處 · "," か所 · ")+area,picture});
        }
        return out+Cards("field",rows);
    }
