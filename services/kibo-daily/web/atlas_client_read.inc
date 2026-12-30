// Only the storage and memory columns are transcribed automatically.
// A change to device families, API or OS requires reviewing the reference.
inline Guide Specs(View host,View html) {
    using namespace client;
    auto realm=Server(host);
    if (realm==Mainland) {
        auto at=html.find("Minimum (Windows):");
        if (at==View::npos) return {};
        html.remove_prefix(at);
        auto end=html.find("</p>",html.find("iOS:</strong>"));
        if (end==View::npos) return {};
        html=html.substr(0,end);
    }
    auto all=[&](std::initializer_list<View> keys) {
        for (auto key:keys) if (html.find(key)==View::npos) return false;
        return true;
    };
    if (!all({"Windows 10","i5-9400F","i7-10700K","GTX 1060","RTX 2060","iPhone 12 Pro","iPhone 13 Pro"})) return {};
    auto amount=[](View src,View prefix,View suffix,int plus=0) {
        auto at=src.find(prefix);
        if (at==View::npos) return 0;
        src.remove_prefix(at+prefix.size());
        auto n=src.find(suffix);
        if (!n || n>3 || src.substr(0,n).find_first_not_of("0123456789")!=View::npos) return 0;
        int value=Number(src.substr(0,n));
        return value?value+plus:0;
    };
    int space=0,ram=0,mobile=0,android=0,ios=0,low=0,high=0;
    if (realm==Korea) {
        // Two tables. Read the first storage value, not the installed size.
        std::vector<Text> vals;
        for (std::size_t n=0;n<html.size() && vals.size()<32;++n) {
            if (!Tag(html,n,"tr")) continue;
            auto line=Inside(html,"tr",n);
            Text row;
            for (std::size_t p=0;p<line.size();++p) {
                if (Tag(line,p,"td")) row+=" "+Plain(Inside(line,"td",p));
                else if (Tag(line,p,"th")) row+=" "+Plain(Inside(line,"th",p));
            }
            if (row.starts_with(" 메모리 ") || row.starts_with(" 저장 공간 ")) vals.emplace_back(row);
        }
        if (vals.size()!=4 || !all({"DirectX","Android 10","iOS 15","S20","S22+"})) return {};
        ram=amount(vals[0],"메모리 ","GB");
        space=amount(vals[1],"여유 ","GB");
        low=amount(vals[2],"메모리 ","GB");
        high=amount(vals[2],"GB 이상 ","GB");
        mobile=amount(vals[3],"저장 공간 ","GB");
        android=ios=mobile;
    } else {
        if (!all({"DirectX 11.1","Android 10","iOS 15","Snapdragon 855"})) return {};
        if (realm==Japan) {
            auto pc=Slice(html,"tiers call for ","</li>"),droid=Slice(html,"Android requires ","</li>");
            ram=amount(pc,""," GB of RAM");
            space=amount(pc,"at least "," GB of free");
            android=amount(droid,"later, "," GB or more");
            ios=amount(Slice(html,"iOS requires ","</li>"),"at least "," GB of free");
            low=amount(droid,"recommended ("," GB minimum");
            high=amount(droid,"storage, "," GB RAM recommended");
        } else {
            // The English source uses a strict greater-than boundary.
            auto pc=Slice(html,"Minimum (Windows):","</p>"),droid=Slice(html,"Android:</strong>","</p>");
            ram=amount(pc,"equivalent, "," GB RAM");
            space=amount(pc,"more than "," GB of free",1);
            android=amount(droid,"more than "," GB of free",1);
            ios=android;
            low=amount(droid,"990, "," GB of RAM");
            high=8;
        }
    }
    auto fmt=[](int n){return n?std::to_string(n):Text("—");};
    Sheet sheet{"安装条件",{"平台","可用空间 GB","最低内存 GB","建议内存 GB"},{
        {"Windows",fmt(space),fmt(ram),fmt(ram)},{"Android",fmt(android),fmt(low),fmt(high)},
        {"iOS",fmt(ios),fmt(realm==Korea?low:0),fmt(realm==Korea?high:0)}}};
    Guide g{"设备要求 · "+Text(realm==Korea?"한국":realm==Japan?"日本":"PC & Mobile"),{std::move(sheet)}};
    return Shape(realm,g)?g:Guide{};
}
