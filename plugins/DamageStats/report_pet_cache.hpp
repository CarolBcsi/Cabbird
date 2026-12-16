// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "report_pet_frames.hpp"
#include <filesystem>
#include <fstream>

namespace damage_stats {
// Worker-only cache of the plugin's final transparent overlays. One file
// per track. Never use cached poses until the current renderer has produced
// the same baseline loop; this also invalidates changes to fit or colour.
inline auto PetCachePath(unsigned form) {
    return std::filesystem::temp_directory_path()/"Cabbird-DamageStats"/("pet-"+std::to_string(form)+".cache");
}
inline constexpr unsigned petFormat=0x50465402;
inline bool MatchPetLoop(const PetLoop& base,const PetLoop& full) {
    if (base.frames.empty() || full.duration!=base.duration ||
        full.frames.size()<=base.frames.size() || full.frames.size()%base.frames.size()) return false;
    const auto stride=full.frames.size()/base.frames.size();
    for (std::size_t i=0;i<base.frames.size();++i) {
        const auto& a=*base.frames[i];
        const auto& b=*full.frames[i*stride];
        if (a.w!=b.w || a.h!=b.h || a.runs!=b.runs || a.rgba!=b.rgba) return false;
    }
    return true;
}
inline std::shared_ptr<PetLoop> ReadPetLoop(const std::filesystem::path& path,unsigned form) {
    std::ifstream stream(path,std::ios::binary|std::ios::ate);
    if (!stream || stream.tellg()>192*1024*1024) return {};
    stream.seekg(0);
    const auto read=[&](auto& value) {
        return bool(stream.read(reinterpret_cast<char*>(&value),sizeof(value)));
    };
    unsigned version{},id{},count{};
    auto result=std::make_shared<PetLoop>();
    if (!read(version) || version!=petFormat || !read(id) || form!=id ||
        !read(count) || (count!=PetLoop::initial && count!=PetLoop::maximum) ||
        !read(result->duration) || !std::isfinite(result->duration) || result->duration<=0) return {};
    result->target=count;
    for (unsigned i=0;i<count;++i) {
        auto frame=std::make_shared<PetFrame>();
        constexpr unsigned area=petResolution*petResolution;
        unsigned length{},pixels{};
        if (!read(frame->w) || !read(frame->h) || frame->w!=petResolution || frame->h!=petResolution ||
            !read(length) || length>area/2) return {};
        frame->runs.resize(length);
        if (length && !stream.read(reinterpret_cast<char*>(frame->runs.data()),length*sizeof(PetFrame::Run))) return {};
        unsigned end=0;
        for (auto& run:frame->runs) {
            if (run.start<end || run.start>area || run.count>area-run.start) return {};
            end=run.start+run.count;
            pixels+=run.count;
        }
        frame->rgba.resize(4*(length ? pixels : area));
        if (!frame->rgba.empty() &&
            !stream.read(reinterpret_cast<char*>(frame->rgba.data()),frame->rgba.size())) return {};
        result->frames.push_back(std::move(frame));
    }
    if (stream.peek()!=std::char_traits<char>::eof()) return {};
    result->Finish();
    return result;
}
inline bool WritePetLoop(const std::filesystem::path& path,unsigned form,const PetLoop& loop) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream stream(path,std::ios::binary|std::ios::trunc);
    const auto write=[&](const auto& value) {
        stream.write(reinterpret_cast<const char*>(&value),sizeof(value));
    };
    write(petFormat);write(form);write(unsigned(loop.frames.size()));write(loop.duration);
    for (const auto& frame:loop.frames) {
        write(frame->w);write(frame->h);write(unsigned(frame->runs.size()));
        if (!frame->runs.empty()) stream.write(reinterpret_cast<const char*>(frame->runs.data()),
                                               frame->runs.size()*sizeof(PetFrame::Run));
        if (!frame->rgba.empty()) stream.write(reinterpret_cast<const char*>(frame->rgba.data()),frame->rgba.size());
    }
    stream.close();
    return bool(stream);
}
} // namespace damage_stats
