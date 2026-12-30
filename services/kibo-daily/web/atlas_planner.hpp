#pragma once

#include "atlas_station.hpp"
#include "atlas_weave.hpp"
#include "atlas_tiers.hpp"
#include "atlas_farmplan.hpp"
#include "atlas_observation.hpp"
#include <memory>
#include <algorithm>
#include <array>
#include <cstdint>
#include <span>
#include <map>
#include <cmath>
#include <string>
#include <string_view>

namespace kibo::web::planner {
struct Input { const char* key;int initial,minimum,maximum;bool decimal{}; };
inline std::string Display(Input spec,int value) {
    if (spec.initial==-1 && value==-1) return {};
    return spec.decimal?fixed::Figure(value):std::to_string(value);
}
inline constexpr std::array budget{
    Input{"copies",1,0,20},Input{"count",0,0,999},Input{"tickets",0,0,999999},Input{"limit",90,1,999},
    Input{"animas",0,0,20},Input{"built",0,0,999},Input{"passes",0,0,999999},Input{"ceiling",80,1,999},
    Input{"wallet",0,0,999999999},Input{"unit",160,1,99999},Input{"daily",0,0,999999},Input{"days",0,0,366}
};
inline constexpr std::array observing{
    Input{"gpool",1,1,5},Input{"gpity",0,0,89},Input{"gfloor",0,0,9},
    Input{"tries",30,0,900},Input{"passes",0,0,999999},Input{"crystal",0,0,999999999},
    Input{"copies",1,1,10},Input{"gprev",0,0,999999},Input{"gchoice",1,1,99},
    Input{"groll",0,0,900},Input{"gseed",0,0,999999999},Input{"gpage",1,1,90},
    Input{"gorder",0,0,1},Input{"gstep",0,0,100}
};
inline constexpr std::array capture{
    Input{"kcode",126,1,999999},Input{"card",9,1,9},Input{"zone",0,0,1},
    Input{"world",4,1,7},Input{"explore",1,1,10},Input{"meal",0,0,1},Input{"foelv",50,1,200},
    Input{"hp",30,0,100},Input{"bond",50,0,999},Input{"survey",1,1,10},
    Input{"toss",1,1,999},Input{"goal",90,1,99},Input{"supply",10,1,999}
};
inline constexpr std::array growth{
    Input{"pet",500258,1,999999},Input{"fromlv",1,1,240},Input{"tolv",50,1,240},
    Input{"xpnow",0,0,999999999},Input{"pulse",0,0,120},Input{"nodes",0,0,120},
    Input{"grade",5,0,9},Input{"rated",0,0,99999999},Input{"apt",1,1,9},
    Input{"step",1,1,9},Input{"gap",0,0,150}
};
inline constexpr std::array potential{
    Input{"pet",500114,500000,599999},Input{"level",60,1,240},Input{"goal",60,1,240},
    Input{"basis",2,0,2},
    Input{"hp",-1,0,9999999},Input{"atk",-1,0,9999999},Input{"def",-1,0,9999999},
    Input{"brk",-1,0,9999999},Input{"crit",-1,0,100000,true},Input{"ex",-1,0,9999999},
    Input{"hpgoal",3,1,9},Input{"atkgoal",3,1,9},Input{"defgoal",3,1,9},
    Input{"brkgoal",3,1,9},Input{"critgoal",3,1,9},Input{"exgoal",3,1,9}
};
inline constexpr std::array placement{
    Input{"world",4,1,7},Input{"role",0,0,12},Input{"member",0,0,599999},Input{"scenario",0,0,3}
};
inline constexpr std::array routinePlan{
    Input{"sheet",0,0,9},Input{"tide",80,0,9999},Input{"capacity",0,0,2000},
    Input{"step",0,0,60},Input{"goal",240,0,9999},Input{"away",12,0,720},Input{"mins",0,0,59},
    Input{"passed",0,0,59},Input{"keybag",0,0,500},Input{"visits",0,0,100},
    Input{"rank",1,1,999},Input{"want",30,1,999},Input{"levelxp",1000,1,100000},
    Input{"have",0,0,99999999},Input{"thisweek",0,0,1000000},Input{"dailies",7,0,7},
    Input{"weekly",1,0,1},Input{"bonus",0,0,1000000},Input{"weeks",0,0,60},
    Input{"clock",0,0,5},Input{"reset",0,0,24},Input{"insight",10,1,999},Input{"runs",1,1,999}
};
inline constexpr std::array elements{
    Input{"mark",1,1,9},Input{"arena",0,0,1},Input{"who",0,0,2},
    Input{"atk1",0,0,1},Input{"atk2",0,0,1},Input{"atk3",0,0,1},
    Input{"atk4",0,0,1},Input{"atk5",0,0,1},Input{"atk6",0,0,1},
    Input{"atk7",0,0,1},Input{"atk8",0,0,1},Input{"atk9",0,0,1},
    Input{"def1",0,0,1},Input{"def2",0,0,1},Input{"def3",0,0,1},
    Input{"def4",0,0,1},Input{"def5",0,0,1},Input{"def6",0,0,1},
    Input{"def7",0,0,1},Input{"def8",0,0,1},Input{"def9",0,0,1},
    Input{"give",0,0,599999},Input{"spend",0,0,599999},Input{"swap",0,0,1},Input{"matchmode",0,0,2}
};
inline constexpr std::array breed{
    Input{"pet",500258,0,999999},Input{"shell",0,0,999999999},Input{"gene",0,0,999999999},
    Input{"star",0,0,20},Input{"family",0,0,100},Input{"extra1",0,0,999999999},Input{"extra2",0,0,999999999},
    Input{"atlevel",0,0,240},Input{"leaf",1,1,100}
};
inline constexpr std::array rates{
    Input{"section",0,0,7},Input{"sheet",0,0,31},Input{"score",30,1,1000}
};
inline constexpr std::array hatch{
    Input{"pet",0,0,999999999},Input{"shell",0,0,999999999},Input{"tries",12,1,10000},
    Input{"slots",1,1,100},Input{"minutes",0,0,525600},Input{"aim",90,1,99},
    Input{"pet2",0,0,999999999},Input{"pet3",0,0,999999999}
};
inline constexpr std::array squad{
    Input{"h1",0,0,199999},Input{"k1",0,0,599999},Input{"a1",0,0,99999},
    Input{"h2",0,0,199999},Input{"k2",0,0,599999},Input{"a2",0,0,99999},
    Input{"h3",0,0,199999},Input{"k3",0,0,599999},Input{"a3",0,0,99999},
    Input{"h4",0,0,199999},Input{"k4",0,0,599999},Input{"a4",0,0,99999},
    Input{"h5",0,0,199999},Input{"k5",0,0,599999},Input{"a5",0,0,99999},
    Input{"seat",1,1,5},Input{"kind",0,0,2},Input{"element",0,0,999},Input{"role",0,0,99999},
    Input{"job",0,0,9999},Input{"weapon",0,0,9999},Input{"foe",0,0,999},Input{"lookup",0,0,1},Input{"foe2",0,0,999}
};
inline constexpr std::array names{
    Input{"domain",0,0,11},Input{"spelling",0,0,10},Input{"translation",0,0,10},Input{"literal",0,0,1}
};
inline constexpr std::array souls{
    Input{"ess",10123,10000,99999},Input{"other",0,0,99999},Input{"fromlv",1,1,100},
    Input{"tolv",100,1,100},Input{"wearer",0,0,199999},Input{"echo",1,1,5},Input{"progressxp",0,0,9999999}
};
inline constexpr std::array contest{
    Input{"track",1,1,6},Input{"zone",0,0,2},Input{"stagelevel",0,0,200},Input{"matchno",0,0,600},
    Input{"want1",0,0,599999},Input{"want2",0,0,599999},Input{"avoid1",0,0,599999},Input{"avoid2",0,0,599999},
    Input{"league",0,0,5},Input{"tactic",0,0,7},Input{"fee",0,0,99},Input{"kind",0,0,9},
    Input{"batch",1,1,100},Input{"score",0,0,99999999},Input{"sorting",0,0,3},Input{"arena_role",0,0,9999}
};
inline constexpr std::array duel{
    Input{"d1",0,0,599999},Input{"d2",0,0,599999},Input{"d3",0,0,599999},Input{"d4",0,0,599999},
    Input{"d5",0,0,599999},Input{"d6",0,0,599999},Input{"d7",0,0,599999},Input{"d8",0,0,599999},
    Input{"cap",30,1,999},Input{"lead",1,1,8},Input{"seat",1,1,8},Input{"element",0,0,999},
    Input{"style",0,0,9999},Input{"ability",0,0,9999},Input{"price",0,0,99},Input{"foe",0,0,999},
    Input{"lookup",0,0,1},Input{"fees",0,0,2}
};
inline constexpr std::array shoppingList{
    Input{"cycle",1,0,2},Input{"slot",0,0,999999999},Input{"funds",0,0,999999999},
    Input{"bought",0,0,1000000},Input{"want",0,0,1000000},Input{"rank",0,0,1000},
    Input{"until",0,0,20991231},Input{"realm",0,0,3}
};
inline constexpr std::array market{
    Input{"goods",0,0,999999999},Input{"units",1,1,10000},Input{"offer",0,0,999999999},
    Input{"tag",0,0,999999999},Input{"bonus",501,0,501},Input{"round",0,0,1},
    Input{"family",0,0,999999999},Input{"sort",0,0,8},Input{"only",0,0,4},
    Input{"uses",0,0,999999999},Input{"quota",0,0,999999999},Input{"minutes",0,0,525600},
    Input{"factory",0,0,999999999},Input{"income",0,0,999999999},
    Input{"quote",0,0,3},Input{"realm",0,0,3},Input{"asof",0,0,20991231},
    Input{"desk",0,0,4},Input{"already",0,0,999999999},Input{"pieces",0,0,100000000},
    Input{"retain",0,0,100},Input{"quality",0,0,5},Input{"unprocessed",0,0,1},Input{"method",0,0,5},
    Input{"duration",1,1,7},Input{"weekend",0,0,1},Input{"dish",0,0,5},
    Input{"raise114",0,0,1},Input{"raise115",0,0,1},Input{"raise116",0,0,1},
    Input{"raise117",0,0,1},Input{"raise118",0,0,1},Input{"raise119",0,0,1},
    Input{"raise120",0,0,1},Input{"raise121",0,0,1},Input{"raise122",0,0,1},
    Input{"raise123",0,0,1},Input{"raise124",0,0,1},Input{"raise125",0,0,1},
    Input{"raise126",0,0,1},Input{"raise127",0,0,1},Input{"raise128",0,0,1}
};
inline constexpr std::size_t firstRaise=27;
inline constexpr std::array mounts{
    Input{"ride",0,0,599999},Input{"other",0,0,599999},Input{"move",0,0,999},
    Input{"order",0,0,3},Input{"fixed",0,0,2},Input{"area",0,0,99999},Input{"basis",0,0,2},
    Input{"fullness",100,0,100},Input{"observed",0,0,150000}
};
inline constexpr std::array training{
    Input{"h1",0,0,199999},Input{"h2",0,0,199999},Input{"h3",0,0,199999},
    Input{"first",1,1,12},Input{"last",6,1,12},Input{"scope",0,0,2}
};
inline constexpr std::array production{
    Input{"recipe",1000001,1,999999999},Input{"method",6,0,15},Input{"quantity",1,1,1000000},
    Input{"directed",0,0,1},Input{"deep",0,0,1},Input{"opt1",0,0,64},Input{"opt2",0,0,64},
    Input{"opt3",0,0,64},Input{"opt4",0,0,64},Input{"opt5",0,0,64},Input{"opt6",0,0,64},
    Input{"opt7",0,0,64},Input{"opt8",0,0,64},Input{"component",0,0,999999999}
};
inline constexpr std::array research{
    Input{"goal",0,0,999999999},Input{"goal2",0,0,999999999},Input{"goal3",0,0,999999999},
    Input{"have",0,0,999999999}
};
inline constexpr std::array experience{
    Input{"startlv",30,1,999},Input{"endlv",40,1,999},Input{"xpnow",0,0,999999999},
    Input{"needxp",0,0,999999999},Input{"xp4",0,0,9999999},Input{"xp3",0,0,9999999},
    Input{"xp2",0,0,9999999},Input{"xp1",0,0,9999999}
};
inline constexpr std::array ratingPlan{
    Input{"reviewer",7,1,31},Input{"against",8,0,31},Input{"focus",0,0,999999},Input{"position",0,0,999999},
    Input{"element",0,0,10},Input{"classrank",0,0,3}
};
inline constexpr std::array tierPlan{
    Input{"kind",1,1,2},Input{"narrow",0,0,999999}
};
inline constexpr std::array farmRoster{
    Input{"pen",0,0,2},Input{"goods",0,0,9},Input{"forge",0,0,1},Input{"water",0,0,1},
    Input{"plot",0,0,1},Input{"first",0,0,100020001},
    Input{"haveore",0,0,999},Input{"haverock",0,0,999},Input{"haveseed",0,0,999},Input{"havefeed",0,0,999},
    Input{"havefruit",0,0,999},Input{"havefire",0,0,999},Input{"havesmith",0,0,999},Input{"haveeggs",0,0,999},
    Input{"havehoney",0,0,999},Input{"havescale",0,0,999},Input{"havemilk",0,0,999},Input{"havehorn",0,0,999},
    Input{"haveorefire",0,0,999},Input{"havesoil",0,0,999},Input{"haveparts",0,0,999},Input{"havesand",0,0,999}
};
inline constexpr std::array deliveryPlan{
    Input{"product",0,0,999999999}
};
inline constexpr std::array verification{
    Input{"test",1,1,3},Input{"vary",1,1,3},
    Input{"cardone",-1,0,10000,true},Input{"weakone",-1,0,10000,true},Input{"starone",-1,0,10000,true},Input{"seenone",-1,0,10000,true},
    Input{"cardtwo",-1,0,10000,true},Input{"weaktwo",-1,0,10000,true},Input{"startwo",-1,0,10000,true},Input{"seentwo",-1,0,10000,true},
    Input{"heroone",-1,1,9999999},Input{"soulone",0,0,9999999},Input{"atkone",0,0,100000,true},Input{"plusone",0,0,9999999},Input{"panelone",-1,1,99999999},
    Input{"herotwo",-1,1,9999999},Input{"soultwo",0,0,9999999},Input{"atktwo",0,0,100000,true},Input{"plustwo",0,0,9999999},Input{"paneltwo",-1,1,99999999},
    Input{"slevel",-1,1,999},Input{"spower",-1,1,9999999},Input{"sscale",-1,1,1000000,true},Input{"scount",1,1,999},
    Input{"selem",10000,1,100000,true},Input{"sbonus",10000,1,100000,true},Input{"scrit",10000,1,100000,true},Input{"sbreak",10000,1,100000,true},
    Input{"sflat",0,0,9999999},Input{"srate",0,0,10000,true},Input{"splus",0,0,9999999},Input{"sobserved",-1,0,999999999},Input{"sdef",-1,0,1000000,true},
    Input{"negativea",0,0,1},Input{"negativeb",0,0,1}
};
inline constexpr std::array particlePlan{
    Input{"target",700,700,708},Input{"need",10,1,1000000},Input{"usefirst",0,0,708},
    Input{"own0",0,0,1000000},Input{"own1",0,0,1000000},Input{"own2",0,0,1000000},Input{"own3",0,0,1000000},Input{"own4",0,0,1000000},Input{"own5",0,0,1000000},Input{"own6",0,0,1000000},Input{"own7",0,0,1000000},Input{"own8",0,0,1000000},
    Input{"keep0",0,0,1000000},Input{"keep1",0,0,1000000},Input{"keep2",0,0,1000000},Input{"keep3",0,0,1000000},Input{"keep4",0,0,1000000},Input{"keep5",0,0,1000000},Input{"keep6",0,0,1000000},Input{"keep7",0,0,1000000},Input{"keep8",0,0,1000000}
};
inline constexpr std::array weavePlan{
    Input{"pattern",1467911,1,99999999},Input{"smith",0,0,100},Input{"quality",4,2,5},Input{"crafts",1,1,9999}
};
inline constexpr std::array healPlan{
    Input{"skilllv",1,1,5},Input{"basehp",10000,0,9999999},Input{"baseatk",1000,0,9999999},
    Input{"missing",500,0,9999999},Input{"duration",10,0,10}
};
inline constexpr std::array tidePlan{
    Input{"essence",1600031,1600031,1600035},Input{"need",18,0,1000000},Input{"stocked",0,0,1000000},
    Input{"unlocked",6,1,6},Input{"current",90,0,9999}
};
inline constexpr std::array startPlan{
    Input{"progress",1,1,4},Input{"aim",2,1,3},Input{"available",0,0,3},Input{"cycle",25,1,600},
    Input{"free",60,0,1440},Input{"chances",0,0,900}
};
inline constexpr std::array islandPlan{
    Input{"part",1,1,15},Input{"subset",0,0,6},Input{"order",0,0,3},
    Input{"before",0,0,999999},Input{"more",1,0,999999}
};
inline constexpr std::array devices{
    Input{"client",0,0,8},Input{"platform",1,1,4},Input{"system",0,0,2},Input{"processor",0,0,3},
    Input{"graphics",0,0,3},Input{"ram",0,0,4096},Input{"space",0,0,999999},Input{"direct",0,0,3},
    Input{"check",0,0,1}
};
inline constexpr std::array regions{
    Input{"sector",100001,1,9999999},Input{"reached",0,0,100},Input{"earned",0,0,999999},
    Input{"stareye",0,0,100},Input{"eyes",0,0,99999}
};
inline constexpr std::array walks{
    Input{"zone",100000,1,9999999},Input{"difficulty",1,1,15},Input{"seeking",40003001,1,999999999},
    Input{"feeds",0,0,1},Input{"beginat",0,0,99999999},Input{"laps",1,1,1000},
    Input{"skip1",0,0,1},Input{"skip2",0,0,1},Input{"skip3",0,0,1},Input{"skip4",0,0,1},
    Input{"skip5",0,0,1},Input{"skip6",0,0,1},Input{"skip7",0,0,1},Input{"skip8",0,0,1},
    Input{"skip9",0,0,1},Input{"skip10",0,0,1},Input{"skip11",0,0,1},Input{"skip12",0,0,1},
    Input{"skip13",0,0,1},Input{"skip14",0,0,1},Input{"skip15",0,0,1},Input{"skip16",0,0,1},
    Input{"skip17",0,0,1},Input{"skip18",0,0,1},Input{"skip19",0,0,1},Input{"skip20",0,0,1},Input{"depart",0,0,32}
};
inline constexpr std::array fitting{
    Input{"actor",109002,100000,199999},Input{"rank",100,1,100},Input{"spirit",10071,0,99999},
    Input{"spiritlv",100,1,100},Input{"awaken",1,1,5},Input{"abilitylv",12,1,12},
    Input{"enemy",400106,1,99999999},Input{"monsterlv",100,1,110},Input{"cracked",0,0,1},
    Input{"trigger",0,0,2},Input{"inspect",1,1,5},Input{"rarity",4,0,4},
    Input{"pin1",0,0,99999999},Input{"pin2",0,0,99999999},Input{"pin3",0,0,99999999},
    Input{"pin4",0,0,99999999},Input{"pin5",0,0,99999999},Input{"enhance",16,1,16},
    Input{"stars",6,0,6},Input{"owner",0,0,199999},
    Input{"cast1",-1,0,99},Input{"cast2",-1,0,99},Input{"cast3",-1,0,99},Input{"cast4",-1,0,99},
    Input{"cast5",-1,0,99},Input{"cast6",-1,0,99},Input{"cast7",-1,0,99},Input{"cast8",-1,0,99},
    Input{"cast9",-1,0,99},Input{"cast10",-1,0,99},Input{"cast11",-1,0,99},Input{"cast12",-1,0,99},
    Input{"cast13",-1,0,99},Input{"cast14",-1,0,99},Input{"cast15",-1,0,99},Input{"cast16",-1,0,99},
    Input{"cast17",-1,0,99},Input{"cast18",-1,0,99},Input{"cast19",-1,0,99},Input{"cast20",-1,0,99},
    Input{"cast21",-1,0,99},Input{"cast22",-1,0,99},Input{"cast23",-1,0,99},Input{"cast24",-1,0,99}
};
inline constexpr std::array strike{
    Input{"actor",101003,100000,199999},Input{"rank",100,1,100},Input{"bless",12,0,12},
    Input{"favor",10,0,10},Input{"abilitylv",12,1,12},Input{"node",0,0,6},
    Input{"raid",400106,0,99999999},Input{"enemy",400106,0,99999999},Input{"monsterlv",90,1,110},
    Input{"pressure",0,0,1},Input{"cracked",0,0,1},Input{"ally1",0,0,199999},
    Input{"ally2",0,0,199999},Input{"spirit",0,0,99999},Input{"spiritlv",100,1,100},
    Input{"awaken",1,1,5},Input{"foodid",0,0,99999999},Input{"gear1",0,0,99999999},
    Input{"enhance1",0,0,16},Input{"quality1",0,0,6},Input{"gear2",0,0,99999999},
    Input{"enhance2",0,0,16},Input{"quality2",0,0,6},Input{"gear3",0,0,99999999},
    Input{"enhance3",0,0,16},Input{"quality3",0,0,6},Input{"gear4",0,0,99999999},
    Input{"enhance4",0,0,16},Input{"quality4",0,0,6},Input{"gear5",0,0,99999999},
    Input{"enhance5",0,0,16},Input{"quality5",0,0,6},Input{"baseatk",-1,1,99999999},
    Input{"basedef",-1,1,99999999},Input{"basehp",-1,1,99999999},Input{"ratecrit",-1,0,10000,true},
    Input{"ampcrit",-1,10000,100000,true},Input{"overload",-1,0,1000000},Input{"poise",-1,0,1000000},
    Input{"pen",0,0,10000,true},Input{"buff",0,0,100000,true},Input{"shred",0,0,10000,true},
    Input{"fragile",0,0,100000,true},Input{"weaken",0,0,100000,true},Input{"efficiency",0,0,100000,true},
    Input{"aselm",0,0,10},Input{"viewhit",0,0,999999999},Input{"subhit",0,0,100},
    Input{"fxkey",0,0,999999999},
    Input{"marks",0,0,5},Input{"startsp",100,0,100},Input{"engaged",1,0,1},
    Input{"cycle",0,0,2},Input{"hitpage",1,1,200},Input{"press",0,0,72}
};
inline constexpr std::array points{5000,2000,500,100};
// Size the scratch space from the form schemas, including submit actions.
using Values=std::array<int,std::max({budget.size(),observing.size(),capture.size(),rates.size(),growth.size(),
    breed.size(),elements.size(),routinePlan.size(),placement.size(),potential.size(),hatch.size(),squad.size(),duel.size(),contest.size(),names.size(),souls.size(),mounts.size(),
    market.size(),shoppingList.size(),training.size(),experience.size(),production.size(),research.size(),particlePlan.size(),weavePlan.size(),healPlan.size(),tidePlan.size(),startPlan.size(),verification.size(),deliveryPlan.size(),farmRoster.size(),tierPlan.size(),ratingPlan.size(),islandPlan.size(),devices.size(),regions.size(),walks.size(),fitting.size(),strike.size()})>;
using Inputs=std::span<const Input>;
inline constexpr Inputs Fields(std::string_view mode) {
    if (mode=="names") return names;
    if (mode=="rating") return ratingPlan;
    if (mode=="tiers") return tierPlan;
    if (mode=="roster") return farmRoster;
    if (mode=="delivery") return deliveryPlan;
    if (mode=="verify") return verification;
    if (mode=="particles") return particlePlan;
    if (mode=="weave") return weavePlan;
    if (mode=="heal") return healPlan;
    if (mode=="runs") return tidePlan;
    if (mode=="start") return startPlan;
    if (mode=="island") return islandPlan;
    if (mode=="device") return devices;
    if (mode=="regions") return regions;
    if (mode=="eggrun") return walks;
    if (mode=="fit") return fitting;
    if (mode=="strike") return strike;
    if (mode=="pull") return budget;
    if (mode=="observe" || mode=="drawlog") return observing;
    if (mode=="catch") return capture;
    if (mode=="rates") return rates;
    if (mode=="grow") return growth;
    if (mode=="breed") return breed;
    if (mode=="staff") return placement;
    if (mode=="iv") return potential;
    if (mode=="routine") return routinePlan;
    if (mode=="elements") return elements;
    if (mode=="hatch") return hatch;
    if (mode=="squad") return squad;
    if (mode=="duel") return duel;
    if (mode=="arena") return contest;
    if (mode=="soul") return souls;
    if (mode=="mount") return mounts;
    if (mode=="shops") return shoppingList;
    if (mode=="sell") return market;
    if (mode=="train") return training;
    if (mode=="xp") return experience;
    if (mode=="make") return production;
    if (mode=="tech") return research;
    return {};
}
struct Model {
    std::string mode;
    Values values{};
    bool calculated{};
    std::map<int,int> stock;
    std::shared_ptr<const station::Entry> staff{};
    std::map<int,int> prices{};
    bool privateStock{};
    std::string board{};
    std::string sequence{};
    std::string drawlog{};
    std::map<int,int> orders{};
};
inline constexpr Values Initial(Inputs fields=budget) {
    Values result{};
    for (std::size_t i=0;i<fields.size();++i) result[i]=fields[i].initial;
    return result;
}
// Work in a copy. A preset may place the lead in a different position if a
// player has already picked a support first. The lead keeps its Kibo. Never
// change a selection (including the avatar), either reserve, or foe filters.
inline bool FillParty(const Values& before,const std::array<int,9>& ids,bool swap,Values& after) {
    std::array<int,3> order{0,1,2};
    do {
        auto candidate=before;
        bool ok=true,changed=false;
        for (int i=0;i<3 && ok;++i) {
            int row=order[i],partner=swap && row ? 3-row:row;
            for (int j=0;j<3;++j) {
                const int pick=ids[j==0?row:j==1?3+partner:6+row];
                int& at=candidate[3*i+j];
                if (!pick || (at && at!=pick && !(j==0 && pick==199001 && at==199002))) {ok=false;break;}
                if (!at) {at=pick;changed=true;}
            }
        }
        if (ok && changed) {
            candidate[22]=0;
            after=candidate;
            return true;
        }
    } while (std::next_permutation(order.begin(),order.end()));
    return false;
}
// Direct XP input overrides the level estimate. The export is indexed by
// current level, not an accumulated XP table. Don't extrapolate past the end.
struct Experience {
    bool valid{};
    std::int64_t need{},have{},shortage{},extra{};
    std::array<std::int64_t,4> mix{};
};
inline Experience Crystals(const Values& v,std::span<const int> levels) {
    Experience r;
    if (v[3]>0) r.need=v[3];
    else {
        if (v[1]<=v[0] || v[0]<1 || std::size_t(v[1])>levels.size() ||
            v[2]>=levels[v[0]-1]) return r;
        for (int lv=v[0];lv<v[1];++lv) {
            if (levels[lv-1]<=0) return {};
            r.need+=levels[lv-1];
        }
        r.need-=v[2];
    }
    for (unsigned i=0;i<points.size();++i)
        r.have+=std::int64_t(points[i])*v[i+4];
    r.shortage=std::max<std::int64_t>(0,r.need-r.have);
    auto left=(r.shortage+99)/100*100;
    r.extra=left-r.shortage;
    for (unsigned i=0;i<points.size();++i) {
        r.mix[i]=left/points[i];
        left%=points[i];
    }
    r.valid=true;
    return r;
}
struct Need {
    std::int64_t gifts{},advance{};
    std::int64_t Total() const { return gifts+advance; }
};
using Requirements=std::map<int,Need>;
inline void AddSteps(const Values& v,std::span<const std::array<int,4>> rows,Requirements& result) {
    for (auto [stage,id,gifts,rank]:rows) {
        if (stage<v[3] || stage>v[4]) continue;
        if (v[5]==2) gifts=0;
        if (v[5]==1 || (v[5]==0 && stage==v[4])) rank=0;
        if (rank || gifts) {
            result[id].gifts+=gifts;
            result[id].advance+=rank;
        }
    }
}
struct Pool {
    int remaining{},uncovered{},unused{};
    bool valid{};
};
inline Pool Gap(int copies,int counter,int tickets,int ceiling) {
    if (copies && counter>=ceiling) return {};
    const int remaining=copies ? copies*ceiling-counter : 0;
    return {remaining,std::max(0,remaining-tickets),std::max(0,tickets-remaining),true};
}
struct Estimate {
    Pool hero,anima;
    std::int64_t available{},cost{},shortfall{},balance{};
};
inline Estimate Pulls(const Values& n) {
    const auto hero=Gap(n[0],n[1],n[2],n[3]);
    const auto anima=Gap(n[4],n[5],n[6],n[7]);
    // Independent counters and tickets. Only unspent shared currency can
    // move between pools. Round after combining, never spend the wallet twice.
    auto owned=std::int64_t(n[8])+std::int64_t(n[10])*n[11];
    auto cost=std::int64_t(hero.uncovered+anima.uncovered)*n[9];
    return {hero,anima,owned,cost,std::max<std::int64_t>(0,cost-owned),std::max<std::int64_t>(0,owned-cost)};
}
struct Hatch {
    std::int64_t batches{},seconds{};
    double single{},any{};
    std::int64_t forGoal{};
};
inline Hatch Attempts(const Values& v,int seconds,double single) {
    Hatch result;
    if (!(single>0 && single<=1) || v[2]<1 || v[3]<1 || v[5]<1 || v[5]>=100) return result;
    result.batches=(std::int64_t(v[2])+v[3]-1)/v[3];
    result.seconds=result.batches*(v[4]?v[4]*60:seconds);
    result.single=single;
    if (single==1) {result.any=1;result.forGoal=1;return result;}
    const double miss=std::log1p(-result.single);
    result.any=-std::expm1(miss*v[2]);
    auto n=std::max<std::int64_t>(1,static_cast<std::int64_t>(std::ceil(std::log1p(-.01*v[5])/miss)));
    // At exact boundaries, avoid taking the next integer because of roundoff.
    if (n>1 && -std::expm1(miss*(n-1))>=v[5]*.01-1e-14) --n;
    result.forGoal=n;
    return result;
}
static_assert(Initial()[3]==90 && Initial()[7]==80);
} // namespace kibo::web::planner
