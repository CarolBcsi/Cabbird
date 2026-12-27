#pragma once
#include "cabbird/plugin_support/inventory_native.hpp"
#include "cabbird/plugin_support/native_reply.hpp"

#include <array>
#include <limits>

namespace kiboorganize {
namespace native = cabbird::plugins::native;
namespace inventory = cabbird::plugins::inventory;
using native::Object;
using native::Require;
using inventory::Call;

constexpr int SlotsPerBox = 30;
using Slots = std::array<std::uint64_t, SlotsPerBox>;

struct Position {
    int box{}, slot{};
    bool operator==(const Position&) const = default;

    bool Valid() const {
        return box > 0 && static_cast<std::uint32_t>(box) <= (UINT32_MAX - SlotsPerBox) / 100 &&
               slot >= 1 && slot <= SlotsPerBox;
    }
    std::uint32_t Id() const {
        Require(Valid(), "Invalid Kibo storage position");
        return static_cast<std::uint32_t>(box) * 100 + static_cast<std::uint32_t>(slot);
    }
};

// One game callback owns this view. Only scalar ids and copied labels leave it.
class Access final {
public:
    explicit Access(native::Runtime& runtime) : r(runtime) {}
    native::Runtime& r;
    Object *store{}, *boxes{}, *pets{};

    int Scene() {
        auto* world = inventory::Static(r, inventory::World, "get_Instance", inventory::World);
        return world ? r.Value<int>(Call(r, world, "get_CurWorldId", "System.Int32")) : 0;
    }

    void Open() {
        store = inventory::Store(r);
        Require(store != nullptr, "Kibo store unavailable");
        pets = inventory::OwnPets(r, store);
        Require(pets != nullptr, "Owned Kibo unavailable");
        boxes = r.Ref(store, "petBoxDict",
            "Lens.Gameplay.UI.ObservableDictionary<System.UInt32,Lens.Gameplay.UI.ObservableDictionary<System.UInt32,System.UInt64>>");
        Require(boxes != nullptr, "Kibo storage unavailable");
    }

    Position Location(Object* pet, std::uint64_t guid) {
        auto id = r.Read<std::uint32_t>(pet, "boxId", "System.UInt32");
        Position position{static_cast<int>(id / 100), static_cast<int>(id % 100)};
        if (!position.Valid()) return {};
        const auto index = r.Value<std::uint32_t>(Call(r, store, "GetPetBoxIdx", "System.UInt32",
                                                     {"System.UInt64"}, {&guid}));
        return index == static_cast<std::uint32_t>(position.box - 1) ? position : Position{};
    }

    Object* Owned(std::uint64_t guid) {
        if (!r.Value<bool>(Call(r, pets, "ContainsKey", "System.Boolean", {"System.UInt64"}, {&guid}))) return nullptr;
        auto* pet = Call(r, pets, "get_Item", "Lens.Gameplay.UI.PetData", {"System.UInt64"}, {&guid});
        Require(pet && r.Read<std::uint64_t>(pet, "guid", "System.UInt64") == guid, "Kibo identity mismatch");
        return pet;
    }

    Position Location(std::uint64_t guid) {
        auto* pet = Owned(guid);
        return pet ? Location(pet, guid) : Position{};
    }

    std::vector<int> BoxNumbers() {
        auto* dictionary = Call(r, boxes, "get_Value", "@ref");
        Require(dictionary != nullptr, "Kibo storage list unavailable");
        std::vector<int> result;
        for (auto* key : r.Keys(dictionary)) {
            const auto index = r.Value<std::uint32_t>(key);
            Require(index < INT32_MAX, "Invalid Kibo home number");
            result.push_back(static_cast<int>(index) + 1);
        }
        return result;
    }

    // Both dictionaries use zero-based keys. A missing slot in a readable
    // home is empty. Missing homes and failed reads never become free slots.
    Object* SlotTable(int box) {
        Require(Position{box, 1}.Valid(), "Invalid Kibo home number");
        auto index = static_cast<std::uint32_t>(box - 1);
        Require(r.Value<bool>(Call(r, boxes, "ContainsKey", "System.Boolean", {"System.UInt32"}, {&index})),
                "Target Kibo home unavailable");
        auto* inner = Call(r, boxes, "get_Item", "Lens.Gameplay.UI.ObservableDictionary<System.UInt32,System.UInt64>",
                           {"System.UInt32"}, {&index});
        auto* dictionary = Call(r, inner, "get_Value", "System.Collections.Generic.Dictionary<System.UInt32,System.UInt64>");
        Require(dictionary != nullptr, "Kibo home slots unavailable");
        return dictionary;
    }

    std::uint64_t ReadSlot(Position position) {
        Require(position.Valid(), "Invalid Kibo slot");
        auto* dictionary = SlotTable(position.box);
        auto index = static_cast<std::uint32_t>(position.slot - 1);
        if (!r.Value<bool>(Call(r, dictionary, "ContainsKey", "System.Boolean", {"System.UInt32"}, {&index})))
            return 0;
        return r.Value<std::uint64_t>(Call(r, dictionary, "get_Item", "System.UInt64", {"System.UInt32"}, {&index}));
    }

    Slots ReadBox(int box) {
        auto* dictionary = SlotTable(box);
        Slots slots{};
        for (auto* key : r.Keys(dictionary, slots.size())) {
            auto slot = r.Value<std::uint32_t>(key);
            Require(slot < slots.size(), "Invalid Kibo slot");
            slots[slot] = r.Value<std::uint64_t>(Call(r, dictionary, "get_Item", "System.UInt64",
                                                      {"System.UInt32"}, {&slot}));
        }
        return slots;
    }

    Object* Table(std::string_view table, int id) {
        if (id <= 0) return nullptr;
        const auto row = "Azur.Gameplay.Table." + std::string(table);
        bool errors = false;
        auto* value = r.Invoke(r.Method(row + "Table", "GetData", row, {"System.Int32", "System.Boolean"}, true),
                               nullptr, {&id, &errors});
        return value && r.Read<int>(value, "rowOffset", "System.Int32") > 0 ? value : nullptr;
    }

    std::string Name(Object* row, const char* getter = "get_name") {
        if (!row) return {};
        auto* lang = Call(r, row, getter, "Lens.Gameplay.Modules.BigWorld.Config.LangString");
        return lang ? inventory::ReadText(r, Call(r, lang, "get_value", "System.String")) : std::string{};
    }

    void Send(std::uint64_t guid, Position target, native::ReplyInbox& reply) {
        auto id = target.Id();
        auto* manager = inventory::Manager(r);
        Require(manager != nullptr, "Kibo manager unavailable");
        reply.Create(r);
        Call(r, manager, "ReqSetPetBox", "System.Void",
             {"System.UInt64", "System.UInt32", "Azur.Gameplay.Core.Net.OnNetMsgCallback"},
             {&guid, &id, reply.Callback(r)});
    }
};
} // namespace kiboorganize
