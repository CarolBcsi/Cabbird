#pragma once

#include <algorithm>
#include <cstdint>
#include <cmath>

namespace kibo::web::measurement {

// All displayed percentages enter as hundredths of a percentage point.
struct Capture {
    int base{},bonus{},level{},shown{-1};
    int Total() const {return base+bonus+level;}
    int Preview() const {return std::clamp(Total(),0,10000);}
};
struct Attack {
    int character{},anima{},percent{},flat{},shown{-1};
    std::int64_t Base() const {return std::int64_t(character)+anima;}
    std::int64_t Units() const {return Base()*(10000+percent)+std::int64_t(flat)*10000;}
    std::int64_t Rounded() const {return (Units()+5000)/10000;}
};
struct Hit {
    int level{},attack{},ratio{},count{},element{},bonus{},critical{},broken{};
    int fixedPen{},ratioPen{},extra{},shown{};
    double Factor() const {return (level+100)*5.;}
    double Raw() const {
        return attack*(ratio/10000.)/count*(element/10000.)*(bonus/10000.)*(critical/10000.)*(broken/10000.);
    }
    double Effective(double defense) const {
        return std::max(0.,defense-fixedPen)*((10000-ratioPen)/10000.);
    }
    double Predict(double defense) const {
        return Raw()*Factor()/(Factor()+Effective(defense))+extra;
    }
    struct Bounds {
        bool possible{},positive{},unbounded{};
        double low{},high{};
    };
    Bounds Infer() const {
        // The observed integer D covers [D - .5, D + .5) before rounding.
        // The expression is monotone decreasing above flat penetration.
        const double lo=shown-extra-.5, hi=lo+1, value=Raw();
        if (hi<=0 || value<lo || value<=0) return {};
        if (ratioPen==10000) return {value<hi,false,true,0,0};
        auto inverse=[&](double y){return fixedPen+Factor()*(value/y-1)*10000./(10000-ratioPen);};
        return {true,value>=hi,lo<=0,value>=hi?inverse(hi):0,lo>0?inverse(lo):0};
    }
};

} // namespace kibo::web::measurement
