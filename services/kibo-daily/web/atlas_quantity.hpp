#pragma once

#include <charconv>
#include <string>
#include <string_view>

namespace kibo::web::fixed {
using View=std::string_view;
using Text=std::string;
inline int Count(View token,int maximum) {
    int n=-1;
    if (token.empty() || token.size()>7 || token.find_first_not_of("0123456789")!=View::npos) return -1;
    auto f=std::from_chars(token.data(),token.data()+token.size(),n);
    if (f.ec!=std::errc{} || n<0 || n>maximum) return -1;
    return n;
}
inline int Score(View token) {
    auto point=token.find('.');
    auto whole=Count(token.substr(0,point),10000);
    if (whole<0) return -1;
    if (point==View::npos) return whole*100;
    auto tail=token.substr(point+1);
    auto q=Count(tail,99);
    if (q<0 || tail.size()>2 || (whole==10000 && q)) return -1;
    return whole*100+(tail.size()==1?10*q:q);
}
inline Text Figure(int value) {
    if (value<0) return "—";
    auto text=std::to_string(value/100);
    if (value%100) {
        text+='.';text+=char('0'+value/10%10);
        if (value%10) text+=char('0'+value%10);
    }
    return text;
}
} // namespace kibo::web::fixed
