#pragma once

#include "directory.hpp"

#include <algorithm>
#include <array>
#include <string>
#include <string_view>

namespace kibo::web::bulletin {
using Text=std::string;
using View=std::string_view;

// Only facts carried by an official post. Never persist, interpret or
// render a publisher's HTML, free-form text, tracking tags or outbound URLs.
inline bool MediaId(View code) {
    return code.size()==11 && code.find_first_not_of(
        "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_-0123456789")==View::npos;
}
inline void Add(std::vector<Text>& rows,View label) {
    if (rows.size()<12 && !label.empty() && label.size()<=116 && label.find_first_of("&<>/\\@\r\n\"'")==View::npos &&
        std::find(rows.begin(),rows.end(),label)==rows.end()) rows.emplace_back(label);
}
inline Text Plain(View fragment) {
    Text result;
    if (fragment.size()>512*1024) return {};
    result.reserve(fragment.size());
    while (!fragment.empty()) {
        if (fragment.front()=='<') {
            auto pos=fragment.find('>');
            if (pos==View::npos) break;
            const auto tag=fragment.substr(1,pos-1);
            if (tag=="/p" || tag.starts_with("br") || tag=="/li" || tag=="/div") result+='\n';
            fragment.remove_prefix(pos+1);
        } else if (fragment.starts_with("&nbsp;")) {
            fragment.remove_prefix(6);result+=' ';
        } else {
            result+=fragment.front();
            fragment.remove_prefix(1);
        }
    }
    return result;
}
inline bool Number(char x) {return x>='0' && x<='9';}
inline View Strip(View s) {
    const auto a=s.find_first_not_of(" \t\r\n");
    if (a==View::npos) return {};
    return s.substr(a,s.find_last_not_of(" \t\r\n")-a+1);
}
inline void Pick(NewsItem& item,View fragment,bool jp) {
    if (jp) {
        for (View prefix:{"https://youtube.com/live/","https://www.youtube.com/live/",
                         "https://www.youtube.com/watch?v=","https://youtu.be/"}) {
            auto offset=fragment.find(prefix);
            if (offset==View::npos) continue;
            auto dest=fragment.substr(offset+prefix.size());
            auto key=dest.substr(0,dest.find_first_of("?&\"'<> \n\r"));
            if (MediaId(key)) {item.stream=key;break;}
        }
    }
    const auto text=Plain(fragment);
    View rest=text;
    while (!rest.empty()) {
        auto stop=rest.find('\n');
        auto line=Strip(rest.substr(0,stop));
        if (stop==View::npos) rest={}; else rest.remove_prefix(stop+1);
        if (line.empty()) continue;
        auto multi=line.find("×");
        if (multi!=View::npos && multi>0 && multi<=55 && line.size()<=106 &&
            std::any_of(line.begin()+multi+2,line.end(),Number) &&
            line.find("。")==line.npos && line.find("！")==line.npos && line.find("？")==line.npos) Add(item.quantities,line);
        if (line.starts_with("▘ ") && (line.find("种族")!=View::npos || line.find("属性")!=View::npos) &&
            line.size()<58) Add(item.quantities,line.substr(4));
        // Date-only lines are kept together with their zone, endpoints and
        // maintenance conditions. Do not pair unrelated dates or assume 04:00.
        if (line.size()<113 && Number(line[0]) && line.find("月")!=View::npos &&
            line.find("日")!=View::npos && (line.find(':')!=View::npos || line.find("～")!=View::npos) &&
            line.find("。")==View::npos) Add(item.schedule,line);
        for (auto marker:{View("「"),View("『")}) {
            auto field=line;
            while (!field.empty()) {
                auto a=field.find(marker);
                if (a==View::npos) break;
                field.remove_prefix(a+marker.size());
                auto b=field.find(marker=="「"?"」":"』");
                if (b==View::npos) break;
                if (b>=6 && b<=56) Add(item.terms,field.substr(0,b));
                field.remove_prefix(b+3);
            }
        }
    }
}
} // namespace kibo::web::bulletin
