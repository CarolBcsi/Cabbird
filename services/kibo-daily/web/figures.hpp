#pragma once

#include <algorithm>
#include <charconv>
#include <cmath>
#include <string>
#include <string_view>

// Normalized coordinates for the journal plots.
namespace kibo::web::figures {
using std::string;
using std::string_view;
using namespace std::string_literals;

inline string Coord(double x) {
    char text[48];
    auto end=std::to_chars(text,text+sizeof(text),x,std::chars_format::fixed,3).ptr;
    while (end>text && end[-1]=='0') --end;
    if (end>text && end[-1]=='.') --end;
    return {text,end};
}

// One interval per consecutive pair. Position and level are independent
// of viewport size. The stylesheet projects the same edge onto each face.
inline string Interval(int slot,double from,double to) {
    return "<em style=\"--slot:"+std::to_string(slot)+";--a:"+Coord(from)+
           "%;--b:"+Coord(to)+"%\"></em>";
}

} // namespace kibo::web::figures
