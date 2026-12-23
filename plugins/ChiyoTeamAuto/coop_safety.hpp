#pragma once

#include <cstddef>

namespace chiyo_team_auto {

enum class CoopState { Unknown, Solo, Multiplayer };

constexpr CoopState ObserveCoop(std::size_t otherPlayers, std::size_t presentPlayers, bool localPlayerPresent) noexcept {
    if (otherPlayers != 0 || presentPlayers > 1) return CoopState::Multiplayer;
    if (presentPlayers == 1 && localPlayerPresent) return CoopState::Solo;
    return CoopState::Unknown;
}

constexpr CoopState LatchCoop(CoopState previous, CoopState observed) noexcept {
    return previous == CoopState::Multiplayer ? previous : observed;
}

constexpr bool CoopActionsLocked(CoopState state) noexcept {
    return state != CoopState::Solo;
}

}  // namespace chiyo_team_auto
