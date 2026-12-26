#pragma once

#include "cabbird/plugin_support/native_aura.hpp"
#include "cabbird/sdk/profile.hpp"

#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace cabbird::plugins::extermination {

struct ProfileIds {
    native_aura::Compatibility aura;
    std::vector<std::uint32_t> protectedPets;
};

inline ProfileIds ReadIds(const sdk::Profile& profile) {
    ProfileIds ids;
    ids.aura = {profile.Value("elementId", INT32_MAX), profile.Value("formulaId", INT32_MAX),
                profile.Value("blockedPetId", INT32_MAX), profile.Value("blockedConfigId", INT32_MAX),
                profile.Value("rarePetRarity", INT32_MAX)};
    if (!ids.aura.elementId || !ids.aura.formulaId)
        throw std::runtime_error("Missing element or formula in extermination profile");
    // Both contracts promise two protected species. An incomplete list must
    // never enable a run with weaker protection than the packaged rules.
    for (int index = 1; index <= 8; ++index) {
        const auto key = "protectedPet" + std::to_string(index);
        if (index > 2 && !profile.layout.contains(key)) continue;
        const auto pet = profile.Value(key, INT32_MAX);
        if (index <= 2 && (!pet || (index == 2 && pet == ids.protectedPets.front())))
            throw std::runtime_error("Incomplete protected species in extermination profile");
        if (pet) ids.protectedPets.push_back(pet);
    }
    return ids;
}

inline ProfileIds LoadIds(const CabbirdHostApiV1* host, std::string_view contract) {
    const auto profile = sdk::LoadProfile(sdk::Host(host), "compatibility.profile.json",
                                          {"ap", "GameAssembly.dll", "il2cpp", contract});
    if (!profile) throw std::runtime_error(profile.error());
    return ReadIds(profile.value());
}

}  // namespace cabbird::plugins::extermination
