// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <array>
#include <string>
#include <vector>

namespace damage_stats {
// Keys are stable across locale switches and list reordering. Only these
// identifiers can select a resource; config is not an arbitrary file path.
enum class Gallery { Travel, Grade, Summon, Essence };
struct Backdrop {
    Gallery group;
    unsigned id, label, variant;
    std::string path;
    std::string Key() const {
        constexpr const char* names[]{"travel/","grade/","summon/","essence/"};
        return names[static_cast<unsigned>(group)]+std::to_string(id);
    }
};

inline std::vector<Backdrop> ReportGallery() {
    std::vector<Backdrop> list;
    // tips_group.bg is shared across destinations. Assign each picture to
    // one of its real pools; the randomized tip text is not a picture title.
    const auto area=[&](unsigned scene,std::initializer_list<unsigned> pictures) {
        unsigned variant{};
        for (const auto id:pictures)
            list.push_back({Gallery::Travel,id,scene,pictures.size()>1 ? ++variant : 0u,
                "UI/Texture/Loading/tex_bg_loading_"+std::to_string(id)+".png"});
    };
    area(100,{101,103,105,119});
    area(101,{102,112,113,114,115,117});
    area(701,{106,107,109,110,118});
    area(102,{111});
    area(104,{104});
    list.push_back({Gallery::Travel,101010,101010,0,"UI/Texture/Loading/tex_bg_loading_cul101010.png"});
    list.push_back({Gallery::Travel,104001,104001,0,"UI/Texture/Loading/tex_bg_cul104001_loding_bg_01.png"});

    // HeroGrade unlocked background, not the locked or intermediate panels.
    // Standard clothing avatarTexture supplies the separate summon stills.
    constexpr unsigned heroes[]{101003,101007,101008,101010,101014,102001,103002,104001,
        107001,107002,107003,108001,108002,108003,108005,109001,109002,111001,112001,112002,
        199001,199002,199003,199008};
    for (const auto id:heroes)
        list.push_back({Gallery::Grade,id,id,0,"UI/Texture/HeroGrade/tex_hero_grade_"+std::to_string(id)+"_bg_unlock.png"});
    // The avatar table also lists two protagonist placeholders that are
    // absent from the shipped summon gallery. Their Grade pictures exist.
    for (const auto id:heroes) if (id!=199001 && id!=199002)
        list.push_back({Gallery::Summon,id,id,0,
            "UI/Texture/GachaHero/GachaHeroSR/tex_icon_hero_bgfull_"+std::to_string(id)+"__z81.png"});

    list.push_back({Gallery::Summon,1070011,1070011,0,
        "UI/Texture/GachaHero/GachaHeroSR/tex_icon_hero_bgfull_107001_p1__z81.png"});

    // soulessence.textureBg for items with a story. Neither the story ID
    // nor a video/Timeline reference can be passed to the texture reader.
    constexpr struct {unsigned item,hero;} stories[]{
        {10001,199003},{10008,107003},{10011,101007},{10018,108003},{10021,101008},
        {10032,108002},{10037,109001},{10044,108001},{10071,109002},{10076,111001},
        {10078,109001},{10083,101014},{10084,107001},{10094,109002},{10095,102001},
        {10098,109002},{10101,111001},{10107,108002},{10120,101014},{10121,101010},
        {10122,101010},{10123,101010},{10130,112001},{10132,107002},{10146,107002},
        {10147,107003},{10149,101003},{10154,103002},{10155,103002},{10170,108005},
        {10175,112002},{10200,199008},{10248,101008},{10255,112001}};
    for (const auto [item,hero]:stories)
        list.push_back({Gallery::Essence,item,item,0,"UI/Texture/SoulessenceBg/tex_icon_soulessence_bg_"+
            std::to_string(hero)+"_"+std::to_string(item).substr(2)+".png"});
    return list;
}
} // namespace damage_stats
