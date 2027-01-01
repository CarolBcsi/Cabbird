#pragma once
#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

namespace kibo::web::effect {

using Text = std::string_view;

// This check only decides whether a published translation can be shown.
// It must never change a recipe, an odds table or a stored numeric value.
inline std::vector<std::string> Quantities(Text input) {
    std::string s(input);
    const auto change=[&](Text before,Text after){
        for(std::size_t p=0;(p=s.find(before,p))!=s.npos;p+=after.size())
            s.replace(p,before.size(),after);
    };
    change("六次孵化","6次孵化");
    change("双倍产物","2倍产物");
    change("概率翻倍","概率2倍");
    change("返还一个基础材料","返还1个基础材料");
    change("％","%");
    change("−","-");
    std::vector<std::string> out;
    const Text text=s;
    for(std::size_t i=0;i<s.size();){
        if(s[i]<'0'||s[i]>'9'){++i;continue;}
        const auto start=i;
        while(i<s.size()&&s[i]>='0'&&s[i]<='9')++i;
        if(i+1<s.size()&&s[i]=='.'&&s[i+1]>='0'&&s[i+1]<='9'){
            ++i;
            while(i<s.size()&&s[i]>='0'&&s[i]<='9')++i;
        }
        auto token=s.substr(start,i-start);
        if(token.find('.')!=token.npos){
            while(token.back()=='0')token.pop_back();
            if(token.back()=='.')token.pop_back();
        }
        const auto before=text.substr(0,start),after=text.substr(i);
        if(before.ends_with("-")||before.ends_with("降低")||before.ends_with("下降")||before.ends_with("减少")||
           after.starts_with("%短縮")||after.starts_with("%減少")||after.starts_with("%低下")||
           after.starts_with("%まで減少")||after.starts_with("低下")||after.starts_with("減少"))
            token.insert(0,"-");
        else if(before.ends_with("+"))token.insert(0,"+");
        if(after.starts_with("%"))token+='%';
        else if(after.starts_with("秒"))token+='s';
        else if(after.starts_with("倍"))token+='x';
        else if(after.starts_with("次")||after.starts_with("回"))token+='n';
        else if(after.starts_with("层")||after.starts_with("層")||after.starts_with("スタック"))token+='l';
        else if(after.starts_with("个基础材料")||after.starts_with("つ返還"))token+='m';
        // Both directions use a shared numeral for a stated pair of stats.
        if((before.ends_with("がそれぞれ")||before.ends_with("超限强度及暴击伤害提高"))&&token.ends_with('%'))
            out.push_back(token);
        out.push_back(std::move(token));
    }
    return out;
}

inline bool Equivalent(Text left,Text right) {
    if(left.empty()||right.empty())return false;
    auto a=Quantities(left),b=Quantities(right);
    if(a==b)return true;
    // For the opening buff, Chinese puts duration before the two stats,
    // Japanese puts it after them. Do not reorder arbitrary effect lists.
    if(left.starts_with("戦闘開始時")&&right.starts_with("战斗开始"))std::swap(a,b);
    else if(!(right.starts_with("戦闘開始時")&&left.starts_with("战斗开始")))return false;
    return a.size()==3&&b.size()==3&&a[0].ends_with('s')&&a[1].ends_with('%')&&
           a[1]==a[2]&&a[1]==b[0]&&a[2]==b[1]&&a[0]==b[2];
}
} // namespace kibo::web::effect
