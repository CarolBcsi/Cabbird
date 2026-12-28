#pragma once

#include <string>

// Lucide Static 1.96.0, subset of the official icon font. See lucide.LICENSE.
namespace kibo::web {

enum class Glyph {
    Compass, Moon, Sun, Languages, ChartNoAxesCombined, Megaphone,
    CalendarDays, BookOpen, House, Egg, PawPrint, Sparkles,
    Gem, Play, ChevronDown, ArrowRight, ArrowUp, MapPin,
    Menu, Radio, ExternalLink, Film, Archive
};

inline std::string Icon(Glyph icon) {
    switch (icon) {
        case Glyph::Compass: return "<i class=ico aria-hidden=true data-icon=&#xe09b;></i>";
        case Glyph::Moon: return "<i class=ico aria-hidden=true data-icon=&#xe11e;></i>";
        case Glyph::Sun: return "<i class=ico aria-hidden=true data-icon=&#xe178;></i>";
        case Glyph::Languages: return "<i class=ico aria-hidden=true data-icon=&#xe0fe;></i>";
        case Glyph::ChartNoAxesCombined: return "<i class=ico aria-hidden=true data-icon=&#xe60c;></i>";
        case Glyph::Megaphone: return "<i class=ico aria-hidden=true data-icon=&#xe235;></i>";
        case Glyph::CalendarDays: return "<i class=ico aria-hidden=true data-icon=&#xe2b9;></i>";
        case Glyph::BookOpen: return "<i class=ico aria-hidden=true data-icon=&#xe05f;></i>";
        case Glyph::House: return "<i class=ico aria-hidden=true data-icon=&#xe0f5;></i>";
        case Glyph::Egg: return "<i class=ico aria-hidden=true data-icon=&#xe25d;></i>";
        case Glyph::PawPrint: return "<i class=ico aria-hidden=true data-icon=&#xe4f5;></i>";
        case Glyph::Sparkles: return "<i class=ico aria-hidden=true data-icon=&#xe412;></i>";
        case Glyph::Gem: return "<i class=ico aria-hidden=true data-icon=&#xe242;></i>";
        case Glyph::Play: return "<i class=ico aria-hidden=true data-icon=&#xe13c;></i>";
        case Glyph::ChevronDown: return "<i class=ico aria-hidden=true data-icon=&#xe06d;></i>";
        case Glyph::ArrowRight: return "<i class=ico aria-hidden=true data-icon=&#xe049;></i>";
        case Glyph::ArrowUp: return "<i class=ico aria-hidden=true data-icon=&#xe04a;></i>";
        case Glyph::MapPin: return "<i class=ico aria-hidden=true data-icon=&#xe111;></i>";
        case Glyph::Menu: return "<i class=ico aria-hidden=true data-icon=&#xe115;></i>";
        case Glyph::Radio: return "<i class=ico aria-hidden=true data-icon=&#xe142;></i>";
        case Glyph::ExternalLink: return "<i class=ico aria-hidden=true data-icon=&#xe0b9;></i>";
        case Glyph::Film: return "<i class=ico aria-hidden=true data-icon=&#xe0d0;></i>";
        case Glyph::Archive: return "<i class=ico aria-hidden=true data-icon=&#xe041;></i>";
    }
    return {};
}

} // namespace kibo::web
