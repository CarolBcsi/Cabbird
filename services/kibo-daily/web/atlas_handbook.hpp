#pragma once

#include <array>
#include <map>
#include <cstdint>
#include <utility>
#include <memory>
#include <string>
#include <vector>

namespace kibo::web::handbook {

// Names and platform instructions belong to one published edition. A reference
// between editions uses the numeric key, never a translated caption.
struct Lesson {
    std::string name,topic;
    std::array<std::string,3> steps;
    int section{},course{},position{};
    bool demonstration{},placeholder{};
};
struct Drop {
    int family{},item{},low{},high{},group{},weight{};
    std::string name;
};
struct DropList {
    std::vector<int> pools;
    std::vector<std::pair<int,int>> steps;
    bool operator==(const DropList&) const=default;
};
struct Ability {
    int id{},type{};
    std::string name;
};
struct Opponent {
    std::string name,overview;
    std::vector<int> elements;
    int family{},species{},threshold{},counter{};
    std::vector<Ability> actions;
    std::vector<DropList> variants;
};
struct Ride {
    std::string name,overview,kind,travel,features;
    int rank{};
};
struct Volume {
    std::map<int,Lesson> lessons;
    std::map<int,Opponent> enemies;
    std::map<int,Ride> vehicles;
    std::map<int,std::vector<Drop>> pools;
    std::map<int,std::string> headings;
};
struct Illustration {
    std::string name,path;
    std::int64_t next{};
};
struct Gallery {
    std::map<std::pair<std::string,int>,Illustration> images;
    std::int64_t resume{};
};
using Editions=std::array<std::shared_ptr<const Volume>,2>;

} // namespace kibo::web::handbook
