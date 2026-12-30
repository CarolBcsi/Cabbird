#pragma once

#include <algorithm>
#include <array>
#include <charconv>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace kibo::web::tiers {
using V=std::string_view;
struct Band {
    std::string title,ink;
    std::vector<int> members;
};
using Board=std::vector<Band>;
inline constexpr std::array<V,8> paints{"af4751","b16724","827023","257068","3d6896","735c9e","994e85","495a6c"};
inline Band NewBand(int i) {
    return {std::string(1,"SABCDEFG"[i]),std::string(paints[i]),{}};
}
inline bool Number(V v,int& out) {
    if (v.empty() || v.size()>7 || (v.size()>1 && v.front()=='0')) return false;
    auto [end,ec]=std::from_chars(v.data(),v.data()+v.size(),out);
    return ec==std::errc{} && end==v.data()+v.size() && out>=0;
}
inline bool Entity(int kind,int id) {
    return kind==1 ? id>=100000 && id<200000 : kind==2 && id>=500000 && id<600000;
}
inline bool Paint(V v) {
    return v.size()==6 && v.find_first_not_of("0123456789abcdefABCDEF")==v.npos;
}
inline bool Name(V v) {
    if (v.empty() || v.size()>40 || v.find_first_not_of(' ')==v.npos) return false;
    int count=0;
    for (std::size_t i=0;i<v.size();) {
        unsigned c=static_cast<unsigned char>(v[i++]);
        if (++count>10) return false;
        if (c<128) {
            if (!(c>='0' && c<='9') && !(c>='A' && c<='Z') && !(c>='a' && c<='z') &&
                V(" +-.!?_/()").find(char(c))==v.npos) return false;
            continue;
        }
        if (c<0xc2 || c>0xf4) return false;
        const int bytes=c<0xe0?1:c<0xf0?2:3;
        c&=0x3fu>>bytes;
        for (int j=0;j<bytes;++j) {
            if (i==v.size() || (v[i]&0xc0)!=0x80) return false;
            c=(c<<6)|(v[i++]&0x3f);
        }
        if ((bytes==2 && c<0x800) || (bytes==3 && c<0x10000)) return false;
        if (!((c>=0xa1 && c<=0x2af && c!=0xad) || (c>=0x2460 && c<=0x27bf) ||
              (c>=0x3001 && c<=0x30ff) || (c>=0x3400 && c<=0x9fff) ||
              (c>=0xac00 && c<=0xd7a3) || (c>=0xff01 && c<=0xff60) ||
              (c>=0x1f300 && c<=0x1faff))) return false;
    }
    return true;
}
// Three URL-safe characters per catalog ID. The kind is part of the code so
// a hero cannot silently become a pet by changing the filter on a shared link.
inline constexpr V alphabet="0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ-_";
inline std::string Text(const Board& b) {
    std::string token;
    for (auto& row:b) {
        if (!token.empty()) token+='|';
        token+=row.title+":"+row.ink;
        if (!row.members.empty()) token+='~';
        for (int id:row.members) {
            const int code=id-(id<200000?100000:400000);
            for (int shift:{12,6,0}) token+=alphabet[(code>>shift)&63];
        }
    }
    return token;
}
inline bool Read(int kind,V token,Board& out) {
    out.clear();
    if (kind!=1 && kind!=2) return false;
    if (token.empty()) {
        for (int i=0;i<5;++i) out.push_back(NewBand(i));
        return true;
    }
    if (token.size()>3100 || token.back()=='|') return false;
    std::set<int> seen;
    while (!token.empty()) {
        auto end=token.find('|');
        auto row=token.substr(0,end);
        token=end==token.npos?V{}:token.substr(end+1);
        auto p=row.find(':');
        if (out.size()>=8 || p==row.npos || !Name(row.substr(0,p)) || !Paint(row.substr(p+1,6))) return false;
        out.push_back({std::string(row.substr(0,p)),std::string(row.substr(p+1,6)),{}});
        row.remove_prefix(p+7);
        if (row.empty()) continue;
        if (row.front()!='~' || row.size()<4 || (row.size()-1)%3) return false;
        row.remove_prefix(1);
        while (!row.empty()) {
            int value=0;
            for (char c:row.substr(0,3)) {
                auto digit=alphabet.find(c);
                if (digit==V::npos) return false;
                value=value*64+int(digit);
            }
            int id=value+(value<100000?100000:400000);
            if (!Entity(kind,id) || !seen.insert(id).second || seen.size()>384) return false;
            out.back().members.push_back(id);
            row.remove_prefix(3);
        }
    }
    return !out.empty();
}
// The URL contains the last completed arrangement. One GET applies one edit,
// so refreshing a result never appends duplicates or repeats a move.
template<class Params>
inline bool Change(Params& params,int kind,std::string& token) {
    Board b;
    auto take=[&](std::string key,std::string& dst) {
        auto it=params.find(key);
        if (it==params.end()) return false;
        dst=it->second;params.erase(it);return true;
    };
    take("board",token);
    if (!Read(kind,token,b)) return false;
    const int n=static_cast<int>(b.size());
    for (int i=0;i<n;++i) {
        std::string title,color;
        if (take("band"+std::to_string(i),title)) {
            if (!Name(title)) return false;
            b[i].title=title;
        }
        if (take("ink"+std::to_string(i),color)) {
            if (!color.starts_with('#') || !Paint(V(color).substr(1))) return false;
            b[i].ink=color.substr(1);
        }
    }
    std::string action,v;
    int op=0;
    if (take("arrange",action) && !Number(action,op)) return false;
    std::set<int> picked;
    std::vector<int> ids;
    while (take("card",v)) {
        int id{};
        if (!Number(v,id) || !Entity(kind,id) || !picked.insert(id).second || ids.size()>=384) return false;
        ids.push_back(id);
    }
    if (op>=1 && op<=n+1) {
        for (auto& row:b) std::erase_if(row.members,[&](int id){return picked.contains(id);});
        if (op<=n) b[op-1].members.insert(b[op-1].members.end(),ids.begin(),ids.end());
    } else if (op==10 && n<8) {
        b.push_back(NewBand(n));
    } else if (op>=20 && op<20+n && n>1) {
        b.erase(b.begin()+(op-20));
    } else if (op>=31 && op<30+n) {
        std::swap(b[op-30],b[op-31]);
    } else if (op==40 || op==41) {
        for (auto& row:b) {
            auto& m=row.members;
            if (op==41) std::reverse(m.begin(),m.end());
            for (std::size_t i=1;i<m.size();++i)
                if (picked.contains(m[i]) && !picked.contains(m[i-1])) std::swap(m[i],m[i-1]);
            if (op==41) std::reverse(m.begin(),m.end());
        }
    } else if (op!=0) return false;
    token=Text(b);
    return Read(kind,token,b);
}
} // namespace kibo::web::tiers
