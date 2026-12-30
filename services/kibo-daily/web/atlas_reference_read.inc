// Only small, named factual projections. Never ingest discussion, ratings
// text, launch-era balance values or tentative translations as official names.
using Lines=std::vector<std::vector<Text>>;
inline Lines Cells(View raw) {
    Lines result;
    for (auto p=Next(raw,"tr",0);p!=View::npos && result.size()<=600;p=Next(raw,"tr",p+1)) {
        auto row=Inside(raw,"tr",p);
        std::vector<Text> values;
        for (std::size_t j=0;j<row.size() && values.size()<16;++j) {
            auto tag=Tag(row,j,"th")?"th":Tag(row,j,"td")?"td":nullptr;
            if (tag) values.push_back(Plain(Inside(row,tag,j)));
        }
        if (!values.empty()) result.push_back(std::move(values));
    }
    return result;
}
inline void Reference(Guide& g,View host,View subject,View raw) {
    auto lines=Cells(raw);
    if (lines.size()<2 || lines.size()>600) return;
    auto& head=lines.front();
    if (host=="kibosoku" && subject=="archives/nenmatsu-kisei-smartphone")
        for (auto& row:lines) for (auto& value:row)
            for (auto p=value.find("、");p!=Text::npos;p=value.find("、")) value.replace(p,View("、").size()," · ");
    auto label=View(head[0]);
    auto each=[&](auto fn){ for (std::size_t j=1;j<lines.size();++j) fn(lines[j]); };
    auto save=[&](Sheet& s,std::vector<Text> names) {
        if (names.size()==s.columns.size() && std::all_of(names.begin(),names.end(),[](auto& n){
            return Cell(n) && !Blocked(n) && n.find("http")==Text::npos;
        }) && std::find(s.rows.begin(),s.rows.end(),names)==s.rows.end()) s.rows.emplace_back(std::move(names));
    };
    auto project=[&](Text heading,std::vector<Text> columns,std::vector<int> indices) {
        Sheet s{heading,columns,{}};
        each([&](auto& row) {
            std::vector<Text> cells;
            for (int i:indices) if (std::size_t(i)<row.size()) cells.push_back(row[i]);
            save(s,std::move(cells));
        });
        Add(g,std::move(s));
    };
    if (host=="kibosoku") {
        if (subject=="archives/kibo-list" && head.size()==6 && label=="No." && head[5]=="中国版名") {
            Sheet list{"キボ · 図鑑番号",{"No.","中国版名","キボ","属性","種族","成長段階"},{}};
            each([&](auto& r) {
                if (r.size()!=6 || !Numeric(r[0]) || r[5]=="—") return;
                auto title=r[1].find("仮")!=Text::npos?"—":r[1];
                save(list,{r[0],r[5],title,r[2],r[3],r[4]});
            });
            if (list.rows.size()>=200) Add(g,std::move(list));
        } else if (subject=="archives/character-list" && head.size()==6 && label=="キャラクター" &&
                   head[1]=="所属" && head[3]=="CV") {
            for (auto& r:lines) if (r.size()==6 && r[1]=="？？？") r[1]="—";
            project("キャラクター · CV",{"キャラ","所属","種族","CV"},{0,1,2,3});
        } else if (subject=="archives/character-list" && label=="キャラクター" && head.size()>2 && head[1]=="所属") {
            project("キャラクター · 所属",{"キャラ","所属"},{0,1});
        } else if (label=="アタッカー" && head.size()==3 && head[1]=="組む2人") {
            Sheet s{"パーティ",{"キャラ 1","キャラ 2","キャラ 3"},{}};
            each([&](auto& row) {
                if (row.size()!=3) return;
                auto p=row[1].find("・");
                if (p==Text::npos || p!=row[1].rfind("・")) return;
                save(s,{row[0],row[1].substr(0,p),row[1].substr(p+View("・").size())});
            });
            Add(g,std::move(s));
        } else if (head.size()==4 && label=="OS" && head[3]=="空き容量")
            project("スマートフォン",head,{0,1,2,3});
        else if (head.size()==3 && label=="項目" && head[1]=="iOS" && head[2]=="Android")
            project("iOS · Android",head,{0,1,2});
        else if (head.size()==3 && label=="アイテム" && head[1]=="種類" && head[2]=="対象")
            project("アイテム",head,{0,1,2});
        else if (head.size()==4 && label=="地域" && head[2]=="対応プラットフォーム")
            project("サービス地域",{head[0],head[1],head[2]},{0,1,2});
        else if (head.size()==3 && label=="端末" && head[1]=="確認できた容量")
            project("ダウンロード",{"端末","容量"},{0,1});
        else if (head.size()==2 && label=="ガチャ" && head[1]=="限定の対象")
            project("観測",head,{0,1});
        else if (head.size()==3 && ((label=="キャラ" && head[1]=="対象") || (label=="対象" && head[1]=="スキル")))
            project("12/17 · "+head[2],{head[0],head[1]},{0,1});
        return;
    }
    if (host=="gamerch") {
        if (subject=="1036512" && head.size()==3 && label=="火力" && head[1]=="支援") {
            Sheet group{"パーティ",{"キャラ 1","キャラ 2","キャラ 3"},{}};
            each([&](auto& row){
                if (row.size()<3 || row.size()>7 || (row.size()>3 && head[2].find("最後の1枠")==Text::npos)) return;
                for (std::size_t i=2;i<row.size();++i) save(group,{row[0],row[1],row[i]=="主人公"?"星臨者":row[i]});
            });
            if (group.rows.empty()) return;
            if (!g.sheets.empty() && g.sheets.back().name==group.name) {
                for (auto& row:group.rows) save(g.sheets.back(),row);
            } else Add(g,std::move(group));
        } else if (subject=="1036679" && label=="序章") {
            Sheet s{"解放条件",{"章","機能","時期"},{}};
            Text chapter(label);
            each([&](auto& row){
                if (row.size()==1 && Cell(row[0])) {chapter=row[0];return;}
                if (row.size()!=2) return;
                auto p=row[1].find("時期：");
                if (p==Text::npos) return;
                auto when=row[1].substr(p+View("時期：").size());
                save(s,{chapter,row[0]=="ログインボーナス"?"日次報酬":row[0],when});
            });
            Add(g,std::move(s));
        } else if (subject=="1036355" && head.size()==2 && label=="キボ") {
            Sheet s{"御三家",{"キボ","おすすめ度"},{}};
            each([&](auto& row){
                if (row.size()!=2 || row[1].find("おすすめ度")==Text::npos) return;
                auto pos=row[1].find("★");
                if (pos==Text::npos) return;
                Text marks;
                for (;row[1].substr(pos).starts_with("★");pos+=View("★").size()) marks+="★";
                save(s,{row[0],marks});
            });
            Add(g,std::move(s));
        } else if (subject=="1037402" && label=="その他効率の良い作物") {
            Sheet s{"農園",{"作物","分類"},{}};
            each([&](auto& row){
                if (row.size()!=1) return;
                for (Text crop:{"月光麻","クモノワタ"}) if (row[0].find(crop)!=Text::npos) save(s,{crop,"農園 Lv."});
            });
            Add(g,std::move(s));
        }
        return;
    }
    if (host!="hub") return;
    if (subject=="guides/kibo-capture-and-raising" && head.size()==3 && One(label,{"Starter","첫 단계"}))
        project(head[0]+" → "+head[2],head,{0,1,2});
    else if (subject=="guides/minamoto-chiyo-build" && head.size()==3 &&
             One(head[1],{"Acquisition path","入手経路","획득 경로","取得途徑","获取途径"})) {
        Sheet s{head[1],{head[0],head[1]},{}};
        each([&](auto& row){
            if (row.size()!=3) return;
            auto via=row[1];
            for (auto at=via.find("！");at!=Text::npos;at=via.find("！")) via.replace(at,View("！").size(),"·");
            std::replace(via.begin(),via.end(),'!',' ');
            save(s,{row[0],via});
        });
        Add(g,std::move(s));
    } else if (subject=="guides/tushan-xiaoyu-build" && head.size()==4 && One(label,{"Team Variant","編成案","파티 구성","阵容方案","陣容方案"})) {
        Sheet s{head[0],{"1 · "+head[0],"2 · Team","3 · Team"},{}};
        auto split=[](View value,View delimiter){
            std::vector<Text> parts;
            for (;;) {
                auto at=value.find(delimiter);
                parts.emplace_back(value.substr(0,at));
                if (at==View::npos) return parts;
                value.remove_prefix(at+delimiter.size());
            }
        };
        each([&](auto& row){
            if (row.size()!=4 || !Token(row[0],96)) return;
            View line=row[0];
            line=line.substr(0,line.find(" ("));line=line.substr(0,line.find("（"));
            auto names=split(line,label=="Team Variant"?" + ":" ＋ ");
            if (names.size()!=3) return;
            auto alt=label=="Team Variant"?" or ":(label=="編成案" || label=="陣容方案")?"／":"/";
            auto slot2=split(names[1],alt),slot3=split(names[2],alt);
            if (slot2.size()*slot3.size()>5) return;
            for (auto& b:slot2) for (auto& c:slot3) save(s,{names[0],b,c});
        });
        Add(g,std::move(s));
    }
}
