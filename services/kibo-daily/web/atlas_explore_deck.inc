    static string PinStyle(double x,double y) {
        return " style=\"--ux:"+Decimal(x,4)+"%;--uy:"+Decimal(y,4)+"%\"";
    }
    // Leaders move the number, not the data or path endpoints. Keep room
    // for a 26px touch label even on a 320px phone without a script.
    static Offset LabelOffset(double x,double y,const std::vector<Offset>& used,double ratio) {
        auto candidate=[&](double a,double b) {
            return a>=5.2 && a<=94.8 && b>=5.2/ratio && b<=100-5.2/ratio && std::none_of(used.begin(),used.end(),
                [&](auto& pt){return std::hypot(pt.first-a,(pt.second-b)*ratio)<10.3;});
        };
        if (candidate(x,y)) return {x,y};
        for (int radius=1;radius<110;++radius) {
            for (int i=0;i<32;++i) {
                auto angle=i*0.19634954084936207;
                double a=x+radius*std::cos(angle),b=y+radius*std::sin(angle);
                if (candidate(a,b)) return {a,b};
            }
        }
        return {std::clamp(x,5.2,94.8),std::clamp(y,5.2/ratio,100-5.2/ratio)};
    }
    string MapDeck(const Filter& selected,const maps::Sheet* sheet,const maps::Set& spots,
                   const maps::Trail* trip=nullptr) const {
        auto& m=selected.survey;
        const bool walking=selected.plan.mode=="eggrun" && trip;
        const bool kr=sheet && sheet==KoreanMap();
        const bool town=kr && m.plane==200;
        const bool farming=selected.plan.mode=="roster" && sheet;
        auto img=farming?"/icons/"+to_string(m.plane+8000000)+".webp":kr?"https://badagyeol.kr/"+data.maps.korea->images.at(m.plane):sheet?string(web::guideHost)+"/images/ui/texture/minimap/tex_minimap_"+to_string(m.plane)+".webp":
            "https://raw.githubusercontent.com/X-Zero-L/AzurPromiliaData/main/apc/map_textures/"+
            data.world->planes.at(m.plane).art+".webp";
        string pins,ledger,route,shared;
        std::set<int> pools;
        const auto where=Escape(Zone(sheet,m.plane,true));
        const double ratio=town?21.0/32:1.0;
        auto frame=trip ? maps::Fit(spots) : maps::Frame(m.tile);
        const auto u=[&](double v){return 100*(v*256-frame.x)/frame.side;};
        const auto v=[&](double z){return 100*(z*256-frame.y)/frame.side;};
        const bool dense=spots.size()>60 && m.tile.size()<4;
        string header="<nav class=map-caption><b>"+where+"</b><span>"+to_string(spots.size())+
            say(" 个位置"," 個位置"," 地点")+"</span>";
        if (!m.tile.empty()) {
            auto back=selected;back.survey.tile.pop_back();back.survey.start=0;back.page=1;
            header+=Choice(MapURL(back),say("上级区域","上層區域","ひとつ上へ"),false);
            if (!back.survey.tile.empty()) {
                back.survey.tile.clear();
                header+=Choice(MapURL(back),say("全图","全圖","全体"),false);
            }
        }
        if (!farming && !trip && !dense && spots.size()>=2 && spots.size()<=60) {
            auto next=selected;next.survey.route=!m.route;next.survey.start=0;
            header+=Choice(MapURL(next),m.route?say("收起路线","收起路線","ルートを隠す"):
                           say("生成路线","產生路線","ルート作成"),false);
        }
        header+="</nav>";
        if (dense) {
            auto groups=maps::Cluster(spots,frame);
            for (std::size_t i=0;i<groups.size();++i) {
                auto& g=groups[i];if (!g.places) continue;
                auto next=selected;next.page=1;next.survey.start=0;
                next.survey.tile+="0123456789abcdef"[i];
                auto target=MapURL(next);
                auto cell=string(1,char('A'+i%4))+to_string(i/4+1);
                auto title=cell+" · "+to_string(g.places)+say(" 个位置"," 個位置"," 地点");
                auto style=PinStyle(12.5+(i%4)*25,12.5+(i/4)*25);
                pins+="<a href=\""+target+"\" class=map-cloud data-loc="+cell+style+" aria-label=\""+title+
                      "\"><b>"+to_string(g.places)+"</b><small>"+cell+"</small></a>";
                ledger+="<li data-loc="+cell+"><a href=\""+target+"\"><b>"+cell+"</b><span>"+
                      to_string(g.places)+say(" 处"," 處"," か所")+" <small>"+to_string(g.entries)+
                      say(" 条标注"," 條標註"," 件")+"</small></span><i>→</i></a></li>";
            }
        } else {
            auto order=maps::Order(spots,m.route,m.start,ratio);
            if (trip && !m.start) {
                order.clear();
                for (auto index:trip->stops) {
                    const auto& pin=sheet->pins[index];
                    order.push_back(&spots.at({pin.x,pin.y}));
                }
            }
            auto page=std::min<std::size_t>(std::max(f.page,1),(order.size()+59)/60);
            std::size_t first=page ? (page-1)*60 : 0;
            double lastX=0,lastY=0;
            std::vector<Offset> labels;
            for (auto i=first;i<order.size() && i<first+60;++i) {
                const auto& stop=*order[i];
                auto n=to_string(i+1);
                auto x=u(stop.pos.first),y=v(stop.pos.second);
                const Spot& p=*stop.pins.front();
                auto title=Escape(MapTitle(p,sheet));
                const auto count=stop.pins.size();
                const auto number=count>1?" +"+to_string(count-1):""s;
                auto routeTitle=say("从这里出发","從這裡出發","ここから出発");
                if (m.route && order.size()<=60 && i) {
                    auto dx=x-lastX,dy=(y-lastY)*ratio;
                    route+="<i aria-hidden=true class=map-segment style=\"--ux:"+Decimal(lastX,4)+
                        "%;--uy:"+Decimal(lastY,4)+"%;width:"+Decimal(std::hypot(dx,dy),4)+
                        "%;--turn:"+Decimal(std::atan2(dy,dx),7)+"rad\"></i>";
                }
                lastX=x;lastY=y;
                auto [a,b]=LabelOffset(x,y,labels,ratio);
                labels.emplace_back(a,b);
                if (a!=x || b!=y) {
                    route+="<i class=map-pointer aria-hidden=true data-arrow="+n+" style=\"--ux:"+Decimal(x,4)+
                        "%;--uy:"+Decimal(y,4)+"%;width:"+Decimal(std::hypot(a-x,(b-y)*ratio),4)+
                        "%;--turn:"+Decimal(std::atan2((b-y)*ratio,a-x),7)+"rad\"></i>";
                }
                pins+="<a id=mark-"+n+" class=\"map-pin map-t"+to_string(p.layer)+"\" data-loc="+n+
                    PinStyle(a,b)+" data-at=\""+Decimal(x,4)+","+Decimal(y,4)+"\" title=\""+title+number+"\" aria-label=\""+n+" · "+title+number+
                    "\" href=\"#point-"+n+"\">"+n+(count>1?"<sup>+</sup>"s:""s)+"</a>";
                ledger+="<li data-loc="+n+" id=point-"+n+"><div class=map-legend><a href=\"#mark-"+n+
                        "\" class=map-id>"+n+"</a>"+MapPhoto(p,sheet)+"<a href=\"#mark-"+n+
                        "\" class=map-object>"+title+number+"</a></div>";
                for (auto* row:stop.pins) {
                    auto& spot=*row;
                    auto base=Escape(MapTitle(spot,sheet));
                    auto key=maps::Address(spot);
                    auto hash=to_string(ArticleNumber(m.base+key));
                    auto nearby=Escape(Zone(sheet,maps::Area(spot)));
                    auto type=spot.kind=="cn"?MapLayer(spot.layer):SubLayer(spot.layer,spot.kind);
                    string facts=MapFacts(spot.facts,sheet);
                    if (spot.layer==maps::Eggs && spot.section && sheet && sheet->pools.contains(spot.section)) {
                        auto anchor="egg-pool-"+to_string(spot.section);
                        auto title=say("候选蛋池","候選蛋池","候補タマゴ")+" #"+to_string(spot.section);
                        facts+=Choice("#"+anchor,title+" ↓",false);
                        if (pools.insert(spot.section).second)
                            shared+="<section id="+anchor+" class=map-pool><h3>"+title+"</h3>"+
                                MapFacts(maps::Group(sheet,spot),sheet)+Choice("#entries",Label("map")+" ↑",false)+"</section>";
                    } else facts+=MapFacts(maps::Group(sheet,spot),sheet);
                    ledger+="<div class=map-stop><label class=map-state><input type=checkbox autocomplete=off data-ink="+hash+
                        " aria-label=\""+say("淡化已看标记","淡化已看標記","確認済みにする")+" · "+n+" · "+base+
                        "\"><span>"+(count>1?base+" · ":""s)+type+(nearby.empty()?"":" · "+nearby)+"</span></label>";
                    auto links=SpotLinks(spot,sheet);
                    ledger+="<details class=map-tip><summary>"+say("详情与关联","詳情與關聯","詳細と関連情報")+
                        "</summary><small>"+Decimal(stop.pos.first*.01,2)+"%, "+Decimal(stop.pos.second*.01,2)+"%</small>";
                    if (!spot.name.empty() && Escape(spot.name)!=base) ledger+="<p>"+Escape(spot.name)+"</p>";
                    ledger+=facts+links+"</details></div>";
                }
                if (order.size()>1 && order.size()<=60) {
                    auto next=selected;next.survey.start=stop.node;next.survey.route=true;
                    auto address=farming?FarmStart(selected.plan.values,stop.node):walking?TrailStart(selected.plan.values,p):MapURL(next);
                    ledger+="<p class=map-origin>"+Choice(address,m.route && !i ?
                        say("路线起点","路線起點","スタート"):routeTitle,m.route && !i)+"</p>";
                }
                ledger+="</li>";
            }
            if (order.size()>60) header+=Pager("map",page,(order.size()+59)/60,f.entry);
        }
        auto label=walking ? say("按编号前进，点标记看位置和高度。连线不考虑地形，遇到悬崖请绕行。",
            "按編號前進，點標記看位置和高度。連線未計地形，遇到懸崖請繞行。",
            "番号順に移動し、マーカーで位置と高さを確認できます。地形によっては迂回が必要です。") :
            dense ? say("选一个区域查看点位","選取區域查看地點","エリアを選択してください") :
            trip && !m.start ? say("按原路线的点位顺序连线，可选新起点重新计算。","依原路線的點位順序連線，可選新起點重新計算。",
                                 "元のルート順です。出発地を選ぶと近い点から再計算します。"):
            m.route ? say("按直线距离依次连接，未考虑地形和障碍。","依直線距離依次連接，未考慮地形與障礙。",
                          "直線距離に基づく順路です。地形や障害物は考慮していません。"):
            say("选中编号定位，勾选清单淡化标记。","選取編號定位，勾選清單淡化標記。","番号で位置を確認。チェックで薄く表示。");
        auto controls="<div class=map-opt hidden><button type=button data-zoom=out aria-label=\""+
            say("缩小","縮小","縮小")+"\">−</button><button type=button data-zoom=in aria-label=\""+
            say("放大","放大","拡大")+"\">＋</button><button type=button data-zoom=home>"+
            say("复位","復位","リセット")+"</button><button type=button data-zoom=wide>"+
            say("全屏","全螢幕","全画面")+"</button></div>";
        auto scale=2560000.0/frame.side;
        auto scope=walking?" data-walk=\""+string(f.region)+"-"+to_string(m.plane)+"\"":""s;
        auto out=header+"<div class=\"map-deck"+(dense?" map-dense"s:""s)+"\""+scope+"><div class=map-pane>"+
            "<div class=map-window "+(town?"style=\"aspect-ratio:32/21\" "s:""s)+"tabindex=0 role=group aria-label=\""+where+"\">"+
            "<div class=map-scene><img alt=\""+where+"\" width=1024 height=1024 fetchpriority=high decoding=async draggable=false "
            "referrerpolicy=no-referrer src=\""+img+"\" style=\""+(town?"aspect-ratio:32/21;"s:""s)+"width:"+Decimal(scale*100,2)+"%;left:"+
            Decimal(u(0),2)+"%;top:"+Decimal(v(0),2)+"%\">"+route+pins+"</div></div>"+controls+
            "<p>"+label+"</p></div><div class=map-log>";
        out+="<ol class=map-list tabindex=0 aria-label=\""+where+"\">"+ledger+"</ol>";
        if (!dense) out+="<div class=map-memory><span>"+say("已看","已看","確認済み")+" <b></b></span>"+
            "<label><input type=checkbox data-fade>"+say("隐藏已看","隱藏已看","確認済みを隠す")+"</label>"+
            "<label hidden><input type=checkbox data-save>"+say("本机记住","本機記住","この端末に記憶")+"</label></div>";
        out+="</div></div>"+shared;
        if (!dense) out+="<p class=atlas-meta>"+say(
            "勾选只改变显示。启用本机记住后，标记保存在这个浏览器，取消后清除。不会写入游戏或上传到日报。",
            "勾選只改變顯示。啟用本機記住後，標記保存在這個瀏覽器，取消後清除。不會寫入遊戲或上傳到日報。",
            "チェックは表示専用です。記憶をオンにするとこのブラウザだけに保存し、オフで消去します。ゲームへの書き込みや日報への送信はありません。")+"</p>";
        return out+"<script defer src=\"/assets/map.js?v="+web::MapRevision()+"\"></script>";
    }
