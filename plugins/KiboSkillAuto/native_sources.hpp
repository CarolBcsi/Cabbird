// SPDX-License-Identifier: AGPL-3.0-only
// PR #353: z1364525045 | Native C++ port: CarolBicsi
#pragma once
#include "runtime.hpp"

namespace ksa {
// The book contains only copied table values. Inventory, player identity,
// eligibility and queue occupancy are always read from the current session.
class Inventory : public Backend {
    std::unique_ptr<const SourceBook>& book;
    static constexpr auto Matrix = "System.Collections.Generic.List<System.Collections.Generic.List<System.Int32>>";
    std::vector<std::vector<int>> Pairs(n::Object* row,std::string_view getter) {
        std::vector<std::vector<int>> result;
        for (auto* item : r.Items(Call(r,row,getter,Matrix),4096))
            result.push_back(r.Ints(item,16));
        return result;
    }
    SourceBook ReadBook() {
        SourceBook data;
        for (const auto& [id,task] : rows) if (task.condition == 13081 && !data.species.contains(task.species)) {
            const auto species = task.species;
            auto* pet = Row("TDPet",species);
            n::Require(Number<int>(r,pet,"get_id") == species,"Kibo source identity mismatch");
            auto& breed = data.species[species];
            breed.number = Number<int>(r,pet,"get_iconographyNum");
            breed.name = Name(pet);
            breed.kind = Origin(species,Text(r,Call(r,pet,"get_iconographyNumSuffix",String)));
            auto* row = Row("TDPetRank",species);
            n::Require(Number<int>(r,row,"get_petId") == species,"Kibo evolution identity mismatch");
            const int next = Number<int>(r,row,"get_nextPetId");
            if (next <= 0) continue;
            Rank rank{species,Number<int>(r,row,"get_levelNeed")};
            n::Require(!Number<int>(r,row,"get_rankBreakthroughCoin"),"Unsupported Kibo evolution currency");
            for (const auto& cost : Pairs(row,"get_rankBreakthroughItem")) {
                n::Require(cost.size()==3 && cost[0]==3 && cost[1]>0 && cost[2]>0,"Unsupported Kibo evolution material");
                rank.items.emplace_back(cost[1],cost[2]);
            }
            n::Require(data.ranks.emplace(next,std::move(rank)).second,"Ambiguous Kibo evolution parent");
        }
        for (const auto& point : kCapturePoints)
            if (ValidPoint(point) && data.species.contains(point.petId)) data.species.at(point.petId).world = true;

        // Some pool records are templates, not hatching items. Only join
        // records actually reachable from a TDPetEgg row.
        EachRow("TDPetEgg",[&](n::Object* egg) {
            const int id = Number<int>(r,egg,"get_id");
            data.eggs.emplace(id,Name(egg));
            auto* pool = Row("TDEggPoolitem",id);
            const int list = Number<int>(r,egg,"get_probList");
            auto* rate = Row("TDEggProbList",list);
            n::Require(Number<int>(r,pool,"get_id")==id && Number<int>(r,rate,"get_probList")==list,
                       "Kibo egg pool identity mismatch");
            const int odds[] = {
                Number<int>(r,rate,"get_probability_SSR"),
                Number<int>(r,rate,"get_probability_SR"),
                Number<int>(r,rate,"get_probability_R5")+Number<int>(r,rate,"get_probability_R4"),
                Number<int>(r,rate,"get_probability_R3")+Number<int>(r,rate,"get_probability_R2")+Number<int>(r,rate,"get_probability_R1")
            };
            int total{};
            for (int i = 0; i < 4; ++i) {
                if (!odds[i]) continue;
                const int key = Number<int>(r,pool,"get_kipopool"+std::to_string(i+1));
                auto* group = Row("TDEggPooltype",key);
                n::Require(Number<int>(r,group,"get_id")==key,"Kibo egg pool type mismatch");
                data.AddPool(id,odds[i],Pairs(group,"get_poolTypeProb"));
                total += odds[i];
            }
            n::Require(total == 10000,"Incomplete Kibo egg probability list");
        });
        // JP common_item 1600050 and drop 910027 list the exchange eggs.
        // Verify item type and ID instead of matching a translated name.
        auto* box = Row("TDCommonItem",1600050);
        const auto choices = "|" + Text(r,Call(r,box,"get_giftBagReward",String)) + "|";
        const auto boxName = Name(box);
        for (const auto& [id,name] : data.eggs)
            if (choices.find("|14#"+std::to_string(id)+"#1|") != std::string::npos)
                data.choices.emplace(id,boxName);
        return data;
    }
    n::Object* PetManager() { return Manager("get_petMgr","Azur.Gameplay.PlayerModule.PetManager"); }
    n::Object* Store() { return Call(r,PetManager(),"get_m_PetStore","Lens.Gameplay.UI.PetStore"); }
    n::Object* PetData(Guid guid) {
        bool create{};
        return Call(r,PetManager(),"GetPetItem","Lens.Gameplay.UI.PetData",{ULong,Bool},{&guid,&create});
    }
    int Stock(int item,n::Object* bag=nullptr) {
        if (!bag) bag = Manager("get_BagMgr","Azur.Gameplay.PlayerModule.BagManager");
        return r.Value<int>(Call(r,bag,"getItemNumByItemId",Int,{Int},{&item}));
    }
    bool Eligible(Guid guid,const Rank& rule,const std::vector<FormationSlot>& formation) {
        if (formation.empty() || std::any_of(formation.begin(),formation.end(),
                [guid](const auto& slot){return slot.pet==guid;})) return false;
        auto* data = PetData(guid);
        if (!data) return false;
        const auto pet = ReadPet(data);
        if (pet.guid != guid || pet.species != rule.parent || pet.working ||
            r.Read<int>(data,"lv",Int) < rule.level ||
            r.Read<bool>(data,"isLock",Bool) || r.Read<bool>(data,"canNotRelease",Bool) ||
            r.Read<Guid>(data,"heroId",ULong) || r.Read<std::uint32_t>(data,"favorLv",UInt) >= 2 ||
            r.Read<std::uint32_t>(data,"roulettePos",UInt) || r.Read<std::uint32_t>(data,"showBuildGuid",UInt) ||
            r.Read<std::uint32_t>(data,"color",UInt) ||
            r.Read<int>(data,"special","Protocal.Cs.PetSpecialType") != r.Enum("Protocal.Cs.PetSpecialType","PstNormal"))
            return false;
        auto* store = Store();
        for (const auto* flag : {"GetIsFlash","GetIsColor","GetIsSpecial"})
            if (r.Value<bool>(Call(r,store,flag,Bool,{ULong},{&guid}))) return false;
        for (auto [item,needed] : rule.items) if (Stock(item) < needed) return false;
        return r.Value<bool>(Call(r,store,"CanPetRankUp",Bool,{ULong},{&guid}));
    }
public:
    Inventory(n::Runtime& runtime,CatalogSync& catalog,std::map<int,TaskRow>& taskRows,
              double& lastPopup,std::unique_ptr<const SourceBook>& sourceBook)
        : Backend(runtime,catalog,taskRows,lastPopup),book(sourceBook) {}

    ScanResult Scan(bool exclude,bool preview) {
        auto result = Backend::Scan(exclude,preview);
        if (result.observedOnly || result.incomplete ||
            std::none_of(result.entries.begin(),result.entries.end(),[](const auto& e){return e.Missing();}))
            return result;
        try {
            if (!book) book = std::make_unique<SourceBook>(ReadBook());
            std::optional<std::vector<FormationSlot>> formation;
            result.acquisition = std::make_shared<const Acquisition>(Analyze(*book,result.entries,Eggs(),
                [&](Guid guid,const Rank& rule){
                    if (!formation) formation = Formation();
                    return Eligible(guid,rule,*formation);
                }));
        } catch (const std::exception& e) {
            // Failure of optional sources must leave the existing skill workflow usable.
            result.sourceError = e.what();
        }
        return result;
    }
    bool MissingNow(int species) {
        const auto account = Owner();
        const auto read = Live(account,{species},true);
        n::Require(read.incomplete.empty(),"Missing acquisition catalog task");
        if (Catalog(read.tasks,rows,{},false).at(0).done) return false;
        auto* owned = OwnPets();
        for (auto* pet : r.Items(owned,50000))
            if (r.Read<int>(pet,"configId",Int)==species) return false;
        return true;
    }
    bool Owns(Guid guid,int species) {
        auto* pet = PetData(guid);
        return pet && r.Read<Guid>(pet,"guid",ULong)==guid && r.Read<int>(pet,"configId",Int)==species;
    }
    void Evolve(Guid guid,int species) {
        n::Require(!Popup("pagePetEvo"),"Close the previous evolution result first");
        n::Require(book && Eligible(guid,book->ranks.at(species),Formation()),"Evolution candidate changed");
        Call(r,PetManager(),"ReqRankUpPet",Void,{ULong,Callback},{&guid,nullptr});
    }
    bool CloseEvolution() { return CloseResult("pagePetEvo"); }
    bool CloseResult(const char* page) {
        if (!Popup(page)) return false;
        bool immediate = true;
        r.Invoke(r.Method("Azur.Gameplay.UI.UIManager","Close",Void,
            {String,"Azur.Gameplay.UI.UIOptions","System.Action",Bool},true),
            nullptr,{r.String(page),nullptr,nullptr,&immediate});
        return true;
    }
    std::vector<Egg> Eggs() {
        auto* store = Store();
        auto* all = Call(r,store,"GetAllEgg","System.Collections.Generic.Dictionary<System.UInt32,Lens.Gameplay.UI.PetEggData>");
        n::Require(all,"Kibo egg inventory unavailable");
        const int normal = r.Enum("Protocal.Cs.PetEggHatchState","PehsNormal");
        const auto fallback = Number<std::uint32_t>(r,store,"GetDefaultCatchCardId");
        std::vector<Egg> result;
        for (auto* row : r.Items(all)) {
            Egg egg;
            egg.guid = r.Read<std::uint32_t>(row,"guid",UInt);
            egg.id = r.Read<std::uint32_t>(row,"configId",UInt);
            egg.card = r.Read<std::uint32_t>(row,"cardId",UInt);
            if (!egg.card) egg.card = fallback;
            egg.stake = r.Read<std::uint32_t>(row,"hatchBuildGuid",UInt);
            egg.idle = egg.guid && !egg.stake && !r.Read<bool>(row,"lockState",Bool) &&
                r.Read<int>(row,"hatchState","Protocal.Cs.PetEggHatchState") == normal;
            result.push_back(egg);
        }
        std::sort(result.begin(),result.end(),[](const auto& a,const auto& b){return a.guid < b.guid;});
        return result;
    }
    CardStock ReadCards() {
        CardStock stock;
        auto* bag = Manager("get_BagMgr","Azur.Gameplay.PlayerModule.BagManager");
        for (std::size_t i=0;i<CardIds.size();++i) stock[i]=Stock(static_cast<int>(CardIds[i]),bag);
        return stock;
    }
    bool HasCard(std::uint32_t id) { return id && id <= INT32_MAX && Stock(static_cast<int>(id)) > 0; }
    std::uint32_t FreeStake(const std::vector<Egg>& eggs) {
        constexpr auto home = "Lens.Gameplay.UI.Home.HomeStore";
        auto* store = r.Invoke(r.Method(home,"GetStore",home,{},true));
        auto* module = Call(r,store,"get_ProductModule","Lens.Gameplay.UI.Home.HomeStoreModule_Product");
        auto* buildings = Call(r,store,"GetBuildDatas","System.Collections.Generic.Dictionary<System.UInt32,Lens.Gameplay.UI.Home.HomeBuildData>");
        constexpr auto type = "Protocal.Cs.WorldMapBuildType";
        const int hatch = r.Enum(type,"WmbtHatch");
        std::uint32_t available{};
        bool found{};
        for (auto* data : r.Items(buildings,4096)) {
            if (r.Value<int>(Call(r,data,"GetBuildType",type),type) != hatch) continue;
            const auto guid = r.Read<std::uint32_t>(data,"guid",UInt);
            auto id = static_cast<int>(r.Read<std::uint32_t>(data,"buildId",UInt));
            const int maxQueue = r.Value<int>(Call(r,module,"GetMaxproduceQueueNum",Int,{Int},{&id}));
            if (!guid || maxQueue <= 0) continue;
            found = true;
            const auto queued = r.Items(r.Ref(data,"products","System.Collections.Generic.List<Lens.Gameplay.UI.Home.HomeBuildProductData>"),256);
            const auto held = std::count_if(eggs.begin(),eggs.end(),[&](const Egg& e){return e.stake==guid;});
            if (static_cast<int>(queued.size()) < maxQueue && held < maxQueue && (!available || guid < available))
                available = guid;
        }
        n::Require(found,"No active hatchery");
        return available;
    }
    void Hatch(std::uint32_t stake,std::uint32_t egg) {
        Call(r,PetManager(),"ReqHatchPetEgg",Void,{UInt,UInt,Callback},{&stake,&egg,nullptr});
    }
    bool Queued(std::uint32_t stake,std::uint32_t egg) {
        bool create{};
        auto* row = Call(r,Store(),"GetEggData","Lens.Gameplay.UI.PetEggData",{UInt,Bool},{&egg,&create});
        return row && r.Read<std::uint32_t>(row,"guid",UInt)==egg &&
               r.Read<std::uint32_t>(row,"hatchBuildGuid",UInt)==stake;
    }
};
} // namespace ksa
