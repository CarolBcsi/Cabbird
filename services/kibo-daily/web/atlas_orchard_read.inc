// Only the numbered staffing example and pasture sizes enter this tool.
// Capture positions come from independently indexed maps.
inline Guide FarmTable(View html) {
    namespace fp=farmplan;
    auto start=html.find("作業用キボ");
    auto grazing=html.find("放牧枠別の配置と集まる素材",start);
    if (start==View::npos || grazing==View::npos) return {};
    auto farm=html.substr(grazing);
    auto count=[](View text,View unit)->Text {
        auto at=text.find(unit);
        if (at==View::npos || !at) return {};
        auto first=at;
        while(first>0 && text[first-1]>='0' && text[first-1]<='9') --first;
        return Text(text.substr(first,at-first));
    };
    auto unlock=[&](View end)->Text {
        auto p=farm.find(end);
        if (p==View::npos) return {};
        auto before=farm.substr(0,p);
        auto n=before.rfind("Lv.");
        return n==View::npos?Text{}:Text(before.substr(n+3));
    };
    auto l1=unlock("で18枠"),l2=unlock("で36枠");
    Guide data{"农园分工与放牧",{}};
    Sheet table{"配置参考",{"キボ","担当・産物","個体数","18枠 Lv.","36枠 Lv.","X %","Y %"},{}};
    const auto map=html.find("/farm-kibo-locations/100.webp",grazing);
    auto second=html.find("/farm-kibo-locations/101.webp",map);
    if (map==View::npos || second==View::npos) return {};
    std::array<Text,16> x,y;
    constexpr std::array<int,16> positions{7,8,9,10,11,12,13,15,0,1,2,3,4,5,6,14};
    constexpr View ids="12345678ABCDEFGH";
    for (int zone:{0,1}) {
        auto block=zone?html.substr(second):html.substr(map,second-map);
        for (int i=zone*8;i<(zone+1)*8;++i) {
            auto p=block.find("left:");
            if (p==View::npos) return {};
            block.remove_prefix(p);
            auto element=block.substr(0,block.find("</span>"));
            if (element.size()>210 || element.back()!=ids[i]) return {};
            x[positions[i]]=Slice(element,"left:","%");
            y[positions[i]]=Slice(element,"top:","%");
            block.remove_prefix(element.size());
        }
        for (int i=zone*8;i<(zone+1)*8;++i) {
            auto key="/"+std::to_string(fp::units[positions[i]].id)+".png";
            auto p=block.find(key);
            if (p==View::npos || block.substr(0,p).find(".png")!=View::npos) return {};
            block.remove_prefix(p+key.size());
        }
    }
    std::size_t pos=start;
    for (std::size_t i=0;i<fp::units.size();++i) {
        if (i==fp::staff) pos=grazing;
        auto p=html.find(fp::units[i].jp,pos);
        if (p==View::npos || (i<fp::staff && p>=grazing)) return {};
        auto preceding=html.substr(pos,p-pos);
        auto idpath="/"+std::to_string(fp::units[i].id)+".png";
        if (preceding.find(idpath)==View::npos) return {};
        pos=p+fp::units[i].jp.size();
        Text block=Plain(html.substr(pos,std::min<std::size_t>(3000,html.size()-pos)));
        std::erase(block,' ');
        Text task=i>=fp::staff?Text(fp::goods[i-fp::staff]):Text("作業");
        auto num=block.find("体");
        if (num==Text::npos || num>70 ||
            (i>=fp::staff && block.substr(0,num).find(task)==Text::npos)) return {};
        table.rows.push_back({Text(fp::units[i].jp),task,count(block,"体"),l1,l2,x[i],y[i]});
    }
    if (!Add(data,std::move(table))) return {};
    fp::Profile check;
    return fp::Decode(data,check) ? data : Guide{};
}
