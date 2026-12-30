    using Spot=maps::Pin;
    using Entries=std::vector<const Spot*>;
    using Names=std::map<int,string>;

    string MapLayer(int n) const {
        switch(n) {
        case maps::Kibo:return Label("kibo");
        case maps::Eggs:return Label("egg");
        case maps::Gather:return WhereKind(web::world::Gather);
        case maps::Chest:return Landmark(2);
        case maps::Discovery:return say("探索收集","探索收集","探索・収集");
        case maps::Service:return say("设施与首领","設施與首領","施設・ボス");
        case maps::Land:return say("探索","探索","探索");
        default:return say("全部","全部","すべて");
        }
    }
    string SubLayer(int layer,string_view k) const {
        if (k=="wood") return say("木材","木材","木材");
        if (k=="herb") return say("草药","草藥","薬草");
        if (k=="ore") return say("矿石","礦石","鉱石");
        if (k=="crop") return say("作物","作物","作物");
        if (k=="collect") return say("采集物","採集物","採集物");
        if (k=="sight") return say("观景点","觀景點","眺望地点");
        if (k=="foe") return Label("enemy");
        if (k=="story") return say("故事","故事","物語");
        if (k=="move") return say("传送","傳送","転送");
        if (k=="shop") return say("商店","商店","ショップ");
        if (k=="habitat") return say("栖息地","棲息地","生息地");
        if (k=="feed") return FeedTitle();
        if (k=="nest") return say("巢穴","巢穴","巣");
        if (k=="boss") return Landmark(1);
        if (k=="fixed") return say("非随机","非隨機","ランダム以外");
        if (k=="day") return say("白天","白天","昼");
        if (k=="night") return say("夜间","夜間","夜");
        if (k=="any") return say("全天","全天","終日");
        if (k=="roam") return say("游走","遊走","徘徊");
        if (k=="random") return say("随机候选","隨機候選","抽選候補");
        if (k=="challenge") return Landmark(3);
        if (k=="puzzle") return Landmark(8);
        if (k=="pairs") return say("成对出现","成對出現","ペア出現");
        if (k=="pickups") return say("拾取","拾取","拾得");
        if (k=="rotating") return say("轮换","輪換","ローテーション");
        if (k=="chest") return say("常规宝箱","一般寶箱","通常宝箱");
        if (k=="quest") return say("任务","任務","任務");
        if (k=="locked") return say("上锁","上鎖","施錠");
        if (k=="hidden") return say("隐藏","隱藏","隠し");
        if (k=="starRhythm") return say("星律","星律","星の律動");
        if (k=="umi") return Landmark(5);
        if (k=="repair") return say("修复","修復","修復");
        if (k=="readable") return Landmark(6);
        if (k=="photo") return say("拍照点","拍照點","撮影スポット");
        int id=readings::Number(k);
        if (layer==maps::Land) return Landmark(id);
        if (layer==maps::Service) {
            if (id==2) return say("星脉节点","星脈節點","星脈ノード");
            if (id==3) return say("行商","行商","行商人");
            if (id==9) return Landmark(12);
            if (id==11) return Landmark(1);
            if (id==15) return say("首领副本","首領副本","ボスダンジョン");
            if (id==16) return Landmark(7);
            if (id==19) return say("区域任务","區域任務","エリア任務");
            if (id==40) return say("奇波对战","奇波對戰","キボバトル");
            if (id==44) return say("基础节点","基礎節點","基本ノード");
            if (id==96) return say("幻境挑战","幻境挑戰","幻境チャレンジ");
            if (id==201) return say("遗迹高塔","遺跡高塔","遺跡の塔");
        }
        return MapLayer(layer);
    }
    static string MapURL(Filter next) {
        next.book="map";next.collection.clear();next.reference.clear();
        next.atlasPick=0;
        auto href=AtlasUrl(next,"map",next.entry,true);
        href.replace(href.rfind('#'),string::npos,"#entries");
        return href;
    }
    string MapTarget(string_view layer={},int id=0,string_view base={}) const {
        auto next=f;
        next.survey={};next.survey.base=base;next.survey.layer=layer;
        next.entry=id;next.page=1;next.q.clear();
        return MapURL(next);
    }
    const maps::Sheet* JapaneseMap() const {
        bool original=lang!=3;
        auto& editions=data.maps.editions;
        return (editions[original]?editions[original]:editions[!original]).get();
    }
    const maps::Sheet* KoreanMap() const {
        return data.maps.korea ? &data.maps.korea->sheet : nullptr;
    }
    string KrTrip(string_view key) const {
        auto dest=f;
        dest.survey={};dest.survey.base="kr";dest.survey.course=key;
        dest.entry=0;dest.q.clear();dest.page=1;
        auto url=MapURL(dest);
        url.replace(url.rfind('#'),string::npos,"#course");
        return url;
    }
    string CourseOptions(string_view active) const {
        auto& korea=data.maps.korea;
        if (!korea || korea->paths.empty()) return {};
        string list;
        for (auto cat:{"reset","sparkle","farm","other"}) {
            string choices;
            for (auto& [id,route]:korea->paths) {
                auto prefix=string_view(id).substr(0,id.find('-'));
                if (!readings::One(prefix,{"reset","sparkle","farm"})) prefix="other";
                if (prefix!=cat) continue;
                choices+=Choice(KrTrip(id),Escape(route.name)+" <small>"+to_string(route.stops.size())+"</small>",active==id);
            }
            if (choices.empty()) continue;
            auto title=string_view(cat)=="farm"?say("采集与家园","採集與家園","採集・農園"):
                string_view(cat)=="sparkle"?say("闪光路线","閃光路線","きらめき探索"):
                string_view(cat)=="reset"?say("循环路线","循環路線","周回ルート"):say("其他路线","其他路線","その他のルート");
            list+="<h4>"+title+"</h4><nav class=atlas-links>"+choices+"</nav>";
        }
        return "<details class=map-courses id=trips><summary>"+say("现成路线","現成路線","おすすめルート")+" · "+
            to_string(korea->paths.size())+"</summary>"+list+"</details>";
    }
    string RouteMap(const Filter& current) const {
        auto selected=current;
        auto& m=selected.survey;
        auto& kr=*data.maps.korea;
        auto found=kr.paths.find(m.course);
        auto all=MapTarget({},0,"kr");
        if (found==kr.paths.end()) return "<p>"+say("这条路线已更新，请重新选择。","這條路線已更新，請重新選擇。",
            "経路が更新されました。選び直してください。")+Choice(all,Label("map")+" →",false)+"</p>";
        auto& route=found->second;
        m.plane=route.plane;
        m.route=true;
        maps::Set stops;
        for (auto index:route.stops) maps::Include(stops,kr.sheet.pins[index]);
        string heading="<div id=course class=map-course><h3>"+Escape(route.name)+"</h3><nav class=atlas-links>"+
            Choice(all,say("返回地图","返回地圖","地図に戻る"),false);
        if (m.start) heading+=Choice(KrTrip(m.course),say("恢复推荐顺序","恢復推薦順序","推奨順に戻す"),false);
        return heading+"</nav></div>"+MapDeck(selected,&kr.sheet,stops,&route);
    }
    string MapLinks(string_view section,int id) const {
        const auto layer=maps::LayerIndex(section);
        string out;
        auto* jp=JapaneseMap();
        if (section!="place" && jp && std::any_of(jp->pins.begin(),jp->pins.end(),[&](auto& p){
            return p.layer==layer && maps::Associated(jp,p,id);
        })) out+=Choice(MapTarget(section,id,"jp"),Icon(Glyph::Compass)+Label("map")+" · JP",false);
        if (auto* ko=KoreanMap();ko && section=="kibo" && id &&
            std::any_of(ko->pins.begin(),ko->pins.end(),[&](auto& p){return p.layer==layer && p.object==id;}))
            out+=Choice(MapTarget(section,id,"kr"),Icon(Glyph::Compass)+Label("map")+" · KR",false);
        if (data.world && Spots(section).contains(id))
            out+=Choice(MapTarget(section,id,"cn"),Icon(Glyph::Compass)+Label("map")+" · CN",false);
        return out;
    }
    std::vector<Spot> ChinaMap() const {
        std::vector<Spot> items;
        if (!data.world) return items;
        items.reserve(10000);
        for (int layer:{maps::Kibo,maps::Eggs,maps::Gather,maps::Land}) {
            for (auto& [id,sites]:Spots(maps::layers[layer])) for (auto& m:sites) {
                auto it=data.world->planes.find(m.plane);
                if (it==data.world->planes.end()) continue;
                auto xy=Project(m,it->second);
                if (!OnSheet(xy)) continue;
                Spot p;
                p.plane=m.plane;p.layer=layer;p.region=m.region;p.object=id;
                p.x=int(std::llround((xy.first+.5)*10000));p.y=int(std::llround((xy.second+.5)*10000));
                p.kind=layer==maps::Land ? to_string(id) : m.kind==web::world::Boss?"boss":"cn";
                p.key=to_string(m.x)+"."+to_string(m.z)+"."+to_string(m.y);
                p.facts.push_back({"position","X "+WorldNumber(m.x)+" · Z "+WorldNumber(m.z)+" · Y "+WorldNumber(m.y)});
                if (m.conditional) p.facts.push_back({"conditional","~"});
                items.emplace_back(std::move(p));
            }
        }
        return items;
    }
    string MapTitle(const Spot& p,const maps::Sheet* series) const {
        if (p.layer==maps::Land) return Landmark(p.object);
        if (p.layer==maps::Discovery && p.kind=="readable" && data.matches)
            for (const auto& v:p.facts) if (v.tag=="reading" && v.id) {
                auto* item=data.matches->Get("reading",v.id);
                if (item && !item->Name(lang).empty()) return string(item->Name(lang));
            }
        if (p.object && p.layer<=maps::Gather) {
            auto title=PlaceTitle(maps::layers[p.layer],p.object);
            if (!title.starts_with('#') || p.name.empty()) return title;
        }
        if (p.layer==maps::Gather && lang<2) {
            for (auto& fact:maps::Group(series,p))
                if (fact.tag=="item" && fact.id && Linked(library::Item,fact.id)) return PlaceTitle("item",fact.id);
        }
        if (p.layer==maps::Chest && lang<2) {
            string tier;
            for (auto& fact:p.facts) if (fact.tag=="tier") {
                if (fact.value=="Gold") tier="金";
                if (fact.value=="Iron") tier=Ink("铁");
                if (fact.value=="Silver") tier=Ink("银");
                if (fact.value=="Wooden") tier="木";
                break;
            }
            return tier+Landmark(2);
        }
        if (series && series==KoreanMap() && !p.name.empty()) return p.name;
        if (p.name.empty() || ((p.layer==maps::Discovery || p.layer==maps::Service) && lang<2)) return SubLayer(p.layer,p.kind);
        return p.name;
    }
    string FactName(string_view field) const {
        if (field=="height") return say("高度","高度","高さ");
        if (field=="position") return say("坐标","座標","座標");
        if (field=="quota") return say("出现数 / 候选","出現數 / 候選","出現数 / 候補");
        if (field=="quest") return say("前置任务","前置任務","前提任務");
        if (field=="condition" || field=="conditional") return say("条件","條件","条件");
        if (field=="phase") return say("阶段","階段","段階");
        if (field=="type") return say("类别","類別","分類");
        if (field=="inferred") return say("推定","推定","推定");
        if (field=="respawn") return say("刷新组","刷新組","再出現グループ");
        if (field=="level") return say("等级","等級","レベル");
        if (field=="unlock" || field=="activate") return say("解锁","解鎖","解放");
        if (field=="slot") return say("位置","位置","位置");
        if (field=="target") return say("通往","通往","移動先");
        if (field=="reward") return say("奖励","獎勵","報酬");
        if (field=="choice") return say("候选","候選","候補");
        if (field=="made") return say("产出","產出","生産");
        if (field=="cost") return say("消耗","消耗","消費");
        if (field=="drop" || field=="box") return say("掉落","掉落","ドロップ");
        if (field=="mimicDrop") return say("宝箱怪掉落","寶箱怪掉落","宝箱モンスター");
        if (field=="mimic") return say("宝箱怪","寶箱怪","宝箱モンスター");
        if (field=="tier") return say("品质","品質","品質");
        if (field=="seconds") return say("补充间隔","補充間隔","補充間隔");
        if (field=="difficulty") return say("难度","難度","難易度");
        if (field=="near") return say("附近","附近","周辺");
        if (field=="container") return say("容器","容器","容器");
        if (field=="element") return say("属性","屬性","属性");
        if (field=="event") return Landmark(3);
        if (field=="hidden") return SubLayer(0,"hidden");
        if (field=="boss" || field=="random") return SubLayer(0,field);
        return Label(field);
    }


    string MapFacts(const maps::Facts& facts,const maps::Sheet* series,bool inlineDrop=false) const {
        string list,more,photo;
        for (const auto& v:facts) {
            const auto& key=v.tag;
            string value=Escape(v.value);
            if (key=="photo") {
                if (v.value.starts_with("/images/ui/texture/explore/tex_explore_icon_photo") &&
                    v.value.find("..")==string::npos && v.value.ends_with(".webp"))
                    photo+="<figure class=map-photo>"+Photo(string(web::guideHost)+v.value,200)+"</figure>";
                continue;
            }
            if (key=="egg" || key=="kibo" || key=="item" ||
                key=="cost" || key=="reward" || key=="made" || key=="drop") {
                string group=key=="kibo"?"kibo":key=="egg"?"egg":"item";
                if (v.id && (group=="kibo" ? bool(atlas::Find(data.pets,v.id,f.region)) : !!Linked(Kind(group),v.id))) {
                    auto q=v.value.find(" · "),t=v.value.find(" × ");
                    auto end=std::min(q,t);
                    value=Choice(AtlasUrl(f,group,v.id),Escape(PlaceTitle(group,v.id)),false)+
                        (end==string::npos?""s:Escape(v.value.substr(end)));
                }
            } else if (key=="reading" && v.id && data.matches && data.matches->Get("reading",v.id)) {
                auto title=data.matches->Get("reading",v.id)->Name(lang);
                value=Choice(Link("reading",0,"guide",to_string(v.id)),title.empty()?value:Escape(title),false);
            } else if (key=="target" && v.id && series && series->names.contains(v.id)) {
                auto next=f;next.survey={};next.survey.base="jp";next.survey.plane=v.id;
                next.entry=0;next.page=1;next.q.clear();
                value=Choice(MapURL(next),Escape(series->names.at(v.id)),false);
            } else if (key=="seconds" && readings::Number(v.value)>0) {
                int secs=readings::Number(v.value);
                value=secs%3600==0 ? to_string(secs/3600)+" h":to_string(secs)+" s";
            } else if (key=="mimic") {
                if (v.id) value=FactName("difficulty")+" "+to_string(v.id)+" · "+value;
            } else if (key=="phase") {
                if (v.value=="after") value=say("完成后","完成後","完了後");
                if (v.value=="before") value=say("完成前","完成前","完了前");
            } else if (key=="conditional") value=say("有前置要求","有前置要求","前提条件あり");
            else if (key=="inferred") value=say("来源标注为推测","來源標註為推測","出典による推定");
            else if (key=="activate") value=say("需要激活","需要啟動","有効化が必要");
            else if (key=="hidden") value=say("游戏地图未标出","遊戲地圖未標出","マップに非表示");
            if (key=="difficulty" && more.empty()) more="<details class=map-sub><summary>"+
                say("按难度看蛋池","依難度看蛋池","難易度別のタマゴ")+"</summary><dl>";
            if (!inlineDrop && series && v.id && (key=="box" || key=="tier" || key=="mimicDrop")) {
                auto it=series->drops.find(v.id);
                if (it!=series->drops.end() && !it->second.empty()) {
                    list+="<dt>"+FactName(key)+"</dt><dd><details class=map-sub><summary>"+
                         (value.empty()?"#"+to_string(v.id):value)+" · "+to_string(it->second.size())+
                         "</summary>"+MapFacts(it->second,series,true)+"</details></dd>";
                    continue;
                }
                if (value.empty()) value="#"+to_string(v.id);
            }
            if (!value.empty()) (more.empty()?list:more)+="<dt>"+FactName(key)+"</dt><dd>"+value+"</dd>";
        }
        return photo+(list.empty()?""s:"<dl>"+list+"</dl>")+(more.empty()?""s:more+"</dl></details>");
    }
    string SpotLinks(const Spot& p,const maps::Sheet* series) const {
        string links;
        auto append=[&](string_view topic,int id) {
            if (topic=="kibo" ? !atlas::Find(data.pets,id,f.region) : !Linked(Kind(topic),id)) return;
            links+=Choice(AtlasUrl(f,topic,id),Escape(PlaceTitle(topic,id))+" →",false);
            if (topic=="egg" || topic=="kibo") {
                auto report=TopicFilter(f,topic=="kibo"?3:-5);
                if (topic=="kibo") report.species=id;
                else report.egg=id;
                links+=Choice(Url(report,"view"),SourceName(report),false);
            }
            if (topic=="kibo") {
                auto hatches=TopicFilter(f,-5);hatches.species=id;
                links+=Choice(Url(hatches,"view"),SourceName(hatches),false);
            }
            if (data.world && Spots(topic).contains(id)) links+=Choice(FieldURL(topic,id),Label("field")+" · CN",false);
        };
        if (p.layer<=maps::Gather && p.object) append(maps::layers[p.layer],p.object);
        if (p.layer==maps::Gather && !p.object)
            for (auto& item:maps::Group(series,p)) if (item.tag=="item" && item.id) append("item",item.id);
        if (p.layer==maps::Land) links+=Choice(FieldURL("place",p.object),Label("field"),false);
        return links.empty()?""s:"<nav class=atlas-links>"+links+"</nav>";
    }
    string MapPhoto(const Spot& p,const maps::Sheet* series) const {
        if (p.layer==maps::Kibo && p.object) return Portrait(f,p.object,40,true);
        if (p.layer==maps::Gather || p.layer==maps::Eggs) {
            int id=p.object;
            if (!id && p.layer==maps::Gather)
                for (auto& v:maps::Group(series,p)) if (v.tag=="item" && v.id) {id=v.id;break;}
            auto type=p.layer==maps::Gather?library::Item:library::Egg;
            if (id) if (auto* row=Linked(type,id)) return Photo(IconPath(type,id,*row),40);
        }
        return {};
    }
    string Zone(const maps::Sheet* s,int id,bool plane=false) const {
        if (!id) return {};
        if (s && s==KoreanMap()) {
            const auto& pool=plane?s->names:s->places;
            if (auto title=pool.find(id);title!=pool.end()) return title->second;
            return {};
        }
        if (data.world && (plane?data.world->planes.contains(id):data.world->regions.contains(id)) && (lang!=3 || !s))
            return Location(id,plane);
        if (s) {
            if (plane && s->names.contains(id)) return s->names.at(id);
            if (!plane && s->places.contains(id)) {
                const auto& title=s->places.at(id);
                if (lang<2 && data.world && s==data.maps.editions[1].get()) {
                    // Local place numbers differ. Only use a translation if
                    // every identical original district name agrees.
                    string translated;
                    for (const auto& [key,both]:data.world->regions) if (both[1]==title && !both[0].empty()) {
                        if (!translated.empty() && translated!=both[0]) return title+" (JP)";
                        translated=both[0];
                    }
                    if (!translated.empty()) return Ink(translated);
                    return title+" (JP)";
                }
                return title;
            }
            if (!plane && s->regions.contains(id)) return s->regions.at(id);
        }
        return "#"+to_string(id);
    }
    string MapSearch(const Filter& selected,const maps::Sheet* sheet,const Names& areas,
                     const std::map<string,string>& types) const {
        const auto& queryMap=selected.survey;
        string out="<form class=map-find action=\"/atlas#entries\" method=get>"+
            Hidden("book","map")+Hidden("base",queryMap.base)+Hidden("region",f.region)+ViewFields(f);
        if (!f.edition.empty()) out+=Hidden("edition",f.edition);
        if (f.language=="zh-CN" && (f.edition=="zh-TW" || f.edition=="ja-JP")) out+=Hidden("lang",f.language);
        if (f.period!=7) out+=Hidden("period",to_string(f.period));
        if (!f.day.empty()) out+=Hidden("day",f.day);
        if (!queryMap.layer.empty()) out+=Hidden("layer",queryMap.layer);
        if (f.entry) out+=Hidden("entry",to_string(f.entry));
        if (queryMap.plane) out+=Hidden("plane",to_string(queryMap.plane));
        auto option=[](const string& key,const string& title,bool active) {
            return "<option value=\""+Escape(key)+"\""+(active?" selected"s:""s)+">"+Escape(title)+"</option>";
        };
        auto choose=[&](const string& param,const string& title,const string& choices) {
            if (!choices.empty()) out+="<label>"+title+"<select name="+param+">"+option("",MapLayer(0),false)+choices+"</select></label>";
        };
        string zones,filters,when;
        for (auto& [id,name]:areas) zones+=option(to_string(id),name,queryMap.area==id);
        for (auto& [key,title]:types) filters+=option(key,title,queryMap.kind==key);
        if (sheet) for (auto key:maps::windows) {
            bool pet=queryMap.layer=="kibo" || queryMap.layer.empty() || queryMap.layer=="all";
            if (sheet==KoreanMap() && (key!="boss" || !pet)) continue;
            if (key=="any" || (!pet && key!="fixed" && key!="random" && key!="boss")) continue;
            when+=option(string(key),SubLayer(0,key),queryMap.when==key);
        }
        choose("area",say("区域","區域","エリア"),zones);
        choose("marker",say("细分","細分","分類"),filters);
        choose("when",say("出现条件","出現條件","出現条件"),when);
        out+="<label>"+say("查找","查找","検索")+"<input type=search name=q maxlength=80 value=\""+Escape(f.q)+
            "\" placeholder=\""+say("名称或编号","名稱或編號","名前・番号")+"\"></label><button type=submit>"+
            say("筛选","篩選","絞り込み")+"</button>";
        return out+Choice(MapTarget({},0,queryMap.base),say("重置","重設","リセット"),false)+"</form>";
    }

#include "atlas_explore_deck.inc"

    string Explore() const {
        auto selected=f;
        auto& m=selected.survey;
        selected.book="map";
        const bool kr=m.base=="kr";
        bool jp=m.base.empty()?f.region!="cn":m.base=="jp" || kr;
        if (m.base.empty() && !(jp?bool(JapaneseMap()):bool(data.world))) jp=!jp;
        m.base=kr?"kr":jp?"jp":"cn";
        auto* sheet=kr ? KoreanMap() : jp ? JapaneseMap():nullptr;
        if (m.layer.empty()) m.layer="all";
        int layer=maps::LayerIndex(m.layer);
        auto dataset=[&](string_view base) {
            auto next=selected;next.survey={};next.survey.base=base;next.page=1;next.q.clear();
            if (layer<=maps::Gather && !(base=="kr" && layer!=maps::Kibo && next.entry)) next.survey.layer=m.layer;
            else next.entry=0;
            return Choice(MapURL(next),base=="kr"?say("韩服","韓服","韓国版"):base=="jp"?say("日服","日服","日本版"):say("国服","國服","中国版"),base==m.base);
        };
        auto out="<section class=survey><div class=map-title><h2>"+Label("map")+
                 "</h2><div>"+dataset("jp")+dataset("cn")+dataset("kr")+Choice(FieldURL("kibo"),Label("field")+" →",false)+"</div></div>";
        if ((!jp && !data.world) || (jp && !sheet)) {
            return out+"<p class=atlas-meta>"+say("该版本正在获取，先选另一版或查静态图。","此版本擷取中，請先選另一版或查靜態圖。",
                "このバージョンは準備中です。ほかの版や静的なマップもご利用ください。")+"</p></section>";
        }
        if (kr) {
            out+="<p class=atlas-meta>KR · 아주르 수첩 · "+to_string(sheet->pins.size())+
                say(" 条标注。附近地名按距离估算，按本服实际情况核对。"," 條標註。附近地名依距離估算，請以所在伺服器為準。",
                    " 件のマーカー。地名は近くの目印です。サーバーにより差があります。")+"</p>"+CourseOptions(m.course);
            if (!m.course.empty()) return out+RouteMap(selected)+"</section>";
        }
        auto cn=jp?std::vector<Spot>{}:ChinaMap();
        const auto& pins=jp?sheet->pins:cn;
        std::map<int,int> totals,results;
        std::array<std::size_t,8> counts{};
        Entries matched;
        std::map<std::pair<int,int>,bool> hit;
        auto search=[&](const Spot& p) {
            if (query.empty() || Match(p.name) || Match(p.kind) || Match(p.key) || Match(to_string(p.object)) ||
                Match(Zone(sheet,p.plane,true)) || Match(Zone(sheet,maps::Area(p))) || Match(SubLayer(p.layer,p.kind))) return true;
            if (p.object && p.layer<=maps::Gather) {
                auto code=std::pair{p.layer,p.object};
                if (!hit.contains(code)) hit[code]=Match(MapTitle(p,sheet));
                if (hit[code]) return true;
            }
            for (auto& fact:p.facts) {
                if (Match(fact.value)) return true;
                if (fact.tag=="reading" && fact.id && data.matches) {
                    if (auto* item=data.matches->Get("reading",fact.id);item &&
                        (Match(item->Name(lang)) || Match(to_string(fact.id)))) return true;
                }
            }
            for (auto& v:maps::Group(sheet,p)) {
                if (Match(v.value) || (v.id && Match(to_string(v.id)))) return true;
                if (v.tag=="item" && v.id) {
                    auto code=std::pair{int(maps::Gather),v.id};
                    if (!hit.contains(code)) hit[code]=Match(PlaceTitle("item",v.id));
                    if (hit[code]) return true;
                }
            }
            return false;
        };
        for (auto& p:pins) {
            ++totals[p.plane];
            if (layer && p.layer!=layer) continue;
            if ((f.entry && layer==maps::Discovery ? !HasBook(p,f.entry) : !maps::Associated(sheet,p,f.entry)) ||
                !search(p)) continue;
            ++results[p.plane];
            matched.push_back(&p);
        }
        if (!m.plane || !totals.contains(m.plane)) {
            auto& options=results.empty()?totals:results;
            if (!options.empty()) m.plane=std::max_element(options.begin(),options.end(),
                [](auto& a,auto& b){return a.second<b.second;})->first;
        }
        for (auto& p:pins) if (m.plane==p.plane) {++counts[0];++counts[p.layer];}
        if (!kr && (m.plane==100000 || m.plane==101000)) {
            auto area=!jp && m.area?m.area:m.plane;
            out+="<nav class=atlas-links>"+Choice(ExploreBook(area),RegionTitle()+" →",false)+
                Choice(TrailURL(m.plane),WalkTitle()+" →",false)+"</nav>";
        }
        auto edition=jp?"JP "+to_string(sheet->version):"APC "+Escape(data.world->version);
        string pub=jp?Attribution(sheet==data.maps.editions[1].get()?"https://promilia.ennead.cc/ja/map":
                      "https://promilia.ennead.cc/map","Ennead"):
                     Attribution("https://github.com/X-Zero-L/AzurPromiliaData","X-Zero-L");
        if (!kr) out+="<p class=atlas-meta>"+edition+" · "+pub+" · "+to_string(pins.size())+
            say(" 条标注"," 條標註"," 件")+(f.region!=m.base ? " · "+say("跨服参考","跨服參考","別サーバーの参考情報"):""s)+"</p>";
        string floors;
        for (auto& [id,n]:totals) {
            auto next=selected;
            next.survey.plane=id;next.survey.area=0;next.page=1;
            next.survey.kind.clear();next.survey.tile.clear();next.survey.start=0;
            auto name=Escape(Zone(sheet,id,true));
            if (!results[id] && (f.entry || !query.empty())) continue;
            floors+=Choice(MapURL(next),name+" <small>"+to_string(results[id])+"</small>",m.plane==id);
        }
        if (!floors.empty()) out+="<nav class=map-floors>"+floors+"</nav>";
        out+="<nav class=map-keys>";
        for (std::size_t i=0;i<counts.size();++i) {
            if (!counts[i] && int(i)!=layer) continue;
            auto next=selected;
            next.survey.layer=maps::layers[i];next.entry=0;next.page=1;
            next.survey.kind.clear();next.survey.when.clear();next.survey.tile.clear();next.survey.start=0;
            next.survey.area=0;next.q.clear();
            out+=Choice(MapURL(next),"<i class=map-t"+to_string(i)+"></i>"+MapLayer(int(i))+" <small>"+
                        to_string(counts[i])+"</small>",layer==int(i));
        }
        out+="</nav>";
        Names areas;
        std::map<string,string> types;
        maps::Set spots;
        maps::Frame frame(m.tile);
        for (const auto* p:matched) if (p->plane==m.plane) {
            if (auto area=maps::Area(*p);area && !areas.contains(area)) areas[area]=Zone(sheet,area);
            if (layer && p->kind!="cn" && !types.contains(p->kind))
                types[p->kind]=p->layer==maps::Gather?MapTitle(*p,sheet):SubLayer(layer,p->kind);
            if (m.area && m.area!=maps::Area(*p)) continue;
            if (!m.kind.empty() && m.kind!=p->kind) continue;
            if (!maps::Window(*p,m.when) || !frame.Has({p->x,p->y})) continue;
            maps::Include(spots,*p);
        }
        if (f.entry && (layer<=maps::Gather || layer==maps::Land || layer==maps::Discovery)) {
            auto name=Escape(PlaceTitle(m.layer,f.entry));
            if (layer==maps::Discovery) {
                name="#"+to_string(f.entry);
                if (auto* item=data.matches?data.matches->Get("reading",f.entry):nullptr)
                    name=Choice(Link("reading",0,"guide",to_string(f.entry)),"← "+Escape(item->Name(lang)),false);
            }
            auto next=selected;next.entry=0;next.page=1;next.survey.tile.clear();next.survey.start=0;
            out+="<p class=map-filter"+(layer==maps::Discovery?" id=book-marks"s:""s)+">"+name+" "+Choice(MapURL(next),say("取消限定","取消限定","解除")+" ×",false)+"</p>";
        }
        out+=MapSearch(selected,sheet,areas,types);
        if (spots.empty()) return out+"<p>"+say("这里没有符合条件的标记。","這裡沒有符合條件的標記。",
            "該当するマーカーがありません。")+Choice(MapTarget({},0,m.base),say("返回全图","返回全圖","全体に戻る"),false)+"</p></section>";
        out+=MapDeck(selected,sheet,spots);
        return out+"<p class=atlas-meta>"+say(
            "数量按所选资料中的标注计算。同位置可有多个对象。候选点受昼夜、剧情和轮换影响，实际出现情况以游戏为准。",
            "數量依所選資料中的標註計算。同位置可有多個對象。候選點受晝夜、劇情和輪換影響，實際出現以遊戲為準。",
            "同じ場所に複数の対象がある場合があります。出現は昼夜・ストーリー・抽選などで変わります。")+"</p></section>";
    }
