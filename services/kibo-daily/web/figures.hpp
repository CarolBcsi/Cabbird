#pragma once

#include <algorithm>
#include <charconv>
#include <cmath>
#include <string>
#include <string_view>

// Geometry for the journal's inline figures. Only the projected outline travels
// over the wire. The browser can relight or lift a piece without another query.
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
}  // namespace kibo::web::figures
