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

// Orthographic projection of a cut ribbon. The two longitudinal edges
// converge at the measured coordinate. The ridge and the bottom bevel vary
// in depth inside the curve, without moving its endpoints or label.
inline string Ribbon(const string& id,double start,double end) {
    const auto a=Coord(start),b=Coord(end);
    const auto curve=[&](int near,int far,double z) {
        return "M0 "+a+"C"+std::to_string(near)+" "+Coord(start+z)+" "+
               std::to_string(far)+" "+Coord(end+z)+" 400 "+b;
    };
    // Offset across the slope, always toward the same lit face.
    // Moving the controls against the slope would fold a steep strip inside out.
    const int shift=static_cast<int>(std::round((end-start)/18.));
    const auto upper=curve(176+shift,222+shift,-15);
    const auto ridge=curve(176,222,1);
    const auto lower=curve(176-shift/2,222-shift/2,8);
    const auto back=[&](int near,int far,double z) {
        return "C"+std::to_string(far)+" "+Coord(end+z)+" "+
               std::to_string(near)+" "+Coord(start+z)+" 0 "+a+"Z";
    };
    return "<svg viewBox=\"0 0 400 400\" preserveAspectRatio=none><defs>"
        "<linearGradient id="+id+"-facet x2=\"100%\" y2=\"20%\">"
        "<stop stop-color=\"currentColor\"/><stop offset=\".22\" stop-color=\"var(--lit-edge)\"/>"
        "<stop offset=\".42\" stop-color=\"currentColor\"/><stop offset=\".68\" stop-color=\"var(--lit-edge)\"/>"
        "<stop offset=\".74\" stop-color=\"var(--glint)\"/><stop offset=\".98\" stop-color=\"currentColor\"/></linearGradient>"
        "<linearGradient id="+id+"-cut><stop stop-color=\"var(--shade)\"/><stop offset=\".48\" stop-color=\"currentColor\"/>"
        "<stop offset=\".82\" stop-color=\"var(--shade)\"/><stop offset=\"1\" stop-color=\"currentColor\"/></linearGradient>"
        "</defs><g class=facets>"
        "<path class=keel d=\""+lower+back(176-shift/2,222-shift/2,12)+"\"/>"
        "<path fill=\"url(#"+id+"-cut)\" d=\""+ridge+back(176-shift/2,222-shift/2,8)+"\"/>"
        "<path fill=\"url(#"+id+"-facet)\" d=\""+upper+back(176,222,1)+"\"/>"
        "<path class=lip d=\""+upper+"\"/><path class=ridge-line d=\""+ridge+"\"/>"
        "<path class=beam d=\""+ridge+"\" pathLength=\"100\"/>"
        "<path class=hit d=\""+ridge+"\"/></g></svg>";
}
}  // namespace kibo::web::figures
