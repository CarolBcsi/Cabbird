#pragma once

#include "organize_filters.hpp"
#include "cabbird/sdk/localization.hpp"

namespace kiboorganize {

inline std::string FieldName(const cabbird::sdk::Localizer& text, Field f) {
    switch (f) {
    case Field::Home: return text.Text("field.home", "Source home");
    case Field::Element: return text.Text("field.element", "Element");
    case Field::Species: return text.Text("field.species", "Choose species");
    case Field::Race: return text.Text("field.race", "Race combination");
    case Field::RaceTag: return text.Text("field.racetag", "Contains race");
    case Field::BattleTag: return text.Text("field.battletag", "Battle role");
    case Field::DuelTag: return text.Text("field.dueltag", "Duel tags");
    case Field::GeneElement: return text.Text("field.geneelement", "Factor damage element");
    case Field::GeneLevel: return text.Text("field.genelevel", "Factor level");
    case Field::SkillLevel: return text.Text("field.skilllevel", "Skill level");
    case Field::FreeWork: return text.Text("field.freework", "Free labor");
    case Field::Satiety: return text.Text("field.satiety", "Satiety");
    case Field::State: return text.Text("field.state", "Current use");
    case Field::LevelBand: return text.Text("field.levelband", "Level");
    case Field::Stage: return text.Text("field.stage", "Stage");
    case Field::Labor: return text.Text("field.labor", "Labor");
    case Field::Form: return text.Text("field.form", "Exact form");
    case Field::StarColor: return text.Text("field.starcolor", "Starlit color");
    case Field::AltVariant: return text.Text("field.altvariant", "Alternate variant");
    case Field::HomeSize: return text.Text("field.homesize", "Home size class");
    case Field::Recommended: return text.Text("field.recommended", "Recommended for work");
    case Field::Feature: return text.Text("field.feature", "Individual trait");
    case Field::Skin: return text.Text("field.skin", "Outfit");
    case Field::Family: return text.Text("field.family", "Evolution family");
    case Field::Tier: return text.Text("field.tier", "Species tier");
    case Field::Evolves: return text.Text("field.evolves", "Next evolution");
    case Field::Catchable: return text.Text("field.catchable", "Catchable species");
    case Field::Mount: return text.Text("field.mount", "Mount species");
    case Field::Speed: return text.Text("field.speed", "Mount speed factor");
    case Field::Score: return text.Text("field.score", "Score");
    case Field::Rating: return text.Text("field.rating", "Overall rating");
    case Field::Health: return text.Text("field.health", "HP");
    case Field::Attack: return text.Text("field.attack", "Attack");
    case Field::Defense: return text.Text("field.defense", "Defense");
    case Field::Critical: return text.Text("field.critical", "Crit rate");
    case Field::Break: return text.Text("field.break", "Break");
    case Field::Overlimit: return text.Text("field.overlimit", "Overlimit");
    case Field::Fed: return text.Text("field.fed", "Fruit used");
    case Field::TalentCount: return text.Text("field.talentcount", "Talent count");
    case Field::LaborCount: return text.Text("field.laborcount", "Labor count");
    case Field::GeneCount: return text.Text("field.genecount", "Factor count");
    case Field::Favor: return text.Text("field.favor", "Affinity level");
    case Field::SoulStage: return text.Text("field.soulstage", "Soul stage");
    case Field::SoulNode: return text.Text("field.soulnode", "Soul node");
    case Field::Locked: return text.Text("field.locked", "Lock");
    case Field::Protected: return text.Text("field.protected", "Release restriction");
    case Field::Hero: return text.Text("field.hero", "Carried by hero");
    case Field::Roulette: return text.Text("field.roulette", "Mount wheel");
    case Field::Display: return text.Text("field.display", "On display");
    case Field::Work: return text.Text("field.work", "Assignment");
    case Field::Paused: return text.Text("field.paused", "Work paused");
    case Field::Hungry: return text.Text("field.hungry", "Hungry");
    case Field::CatchItem: return text.Text("field.catchitem", "Capture item");
    case Field::CatchLevel: return text.Text("field.catchlevel", "Suppression level");
    case Field::Mutates: return text.Text("field.mutates", "Factor mutation");
    case Field::Battle: return text.Text("field.battle", "Can battle");
    case Field::Mark: return text.Text("field.mark", "Includes");
    case Field::Talent: return text.Text("field.talent", "Talent and level");
    case Field::TalentGroup: return text.Text("field.talentgroup", "Talent name");
    case Field::TalentLevel: return text.Text("field.talentlevel", "Talent level");
    case Field::TalentLabor: return text.Text("field.talentlabor", "Talent labor");
    case Field::Gene: return text.Text("field.gene", "Battle factor");
    case Field::FlashGene: return text.Text("field.flashgene", "Shiny factor");
    case Field::GeneQuality: return text.Text("field.genequality", "Factor rarity");
    case Field::GeneType: return text.Text("field.genetype", "Factor type");
    case Field::Innate: return text.Text("field.innate", "Innate factor");
    case Field::Skill: return text.Text("field.skill", "Skill");
    default: return text.Text("filter.unknown", "Unknown");
    }
}

inline std::string FormName(const cabbird::sdk::Localizer& text, int type) {
    switch (type) {
    case 0: return text.Text("filter.normal", "Normal");
    case 1: return text.Text("filter.color", "Alternate color");
    case 2: return text.Text("filter.flash", "Shiny");
    case 3: return text.Text("filter.flash-color", "Shiny alternate");
    case 4: return text.Text("filter.star", "Starlit");
    case 5: return text.Text("filter.flash-star", "Shiny starlit");
    default: return text.Text("filter.unknown", "Unknown");
    }
}

// Same descriptive names as KiboReleaseSuite, in JP pet_color.starcolorId order.
inline std::string ColorName(const cabbird::sdk::Localizer& text, int id) {
    switch (id) {
    case 1001: return text.Text("star.color.1001", "Flame orange gold");
    case 1002: return text.Text("star.color.1002", "Crimson flame");
    case 1003: return text.Text("star.color.1003", "Amber gold");
    case 1004: return text.Text("star.color.1004", "Emerald green");
    case 1005: return text.Text("star.color.1005", "Spring green");
    case 1006: return text.Text("star.color.1006", "Aqua blue");
    case 1007: return text.Text("star.color.1007", "Sky blue");
    case 1008: return text.Text("star.color.1008", "Deep violet blue");
    case 1009: return text.Text("star.color.1009", "Ocean indigo");
    case 1010: return text.Text("star.color.1010", "Neon purple");
    case 1011: return text.Text("star.color.1011", "Aurora turquoise");
    case 1012: return text.Text("star.color.1012", "Scarlet flame");
    case 1013: return text.Text("star.color.1013", "Rose red");
    case 1014: return text.Text("star.color.1014", "Silver mist blue");
    case 1015: return text.Text("star.color.1015", "Sunset gold");
    default: return text.Text("filter.unknown", "Unknown");
    }
}

inline std::string WorkName(const cabbird::sdk::Localizer& text, int id) {
    switch (id) {
    case 0: return text.Text("filter.work.none", "Unassigned");
    case 1: return text.Text("filter.work.home-rest", "Resting at home");
    case 2: return text.Text("filter.work.home", "Working at home");
    case 3: return text.Text("filter.work.wild-rest", "Resting outdoors");
    case 4: return text.Text("filter.work.wild", "Working outdoors");
    case 5: return text.Text("filter.work.field", "Field work");
    case 6: return text.Text("filter.work.ranch", "Ranch work");
    case 7: return text.Text("filter.work.center", "Home hub");
    default: return text.Text("filter.unknown", "Unknown");
    }
}

inline std::string StateName(const cabbird::sdk::Localizer& text, int id) {
    switch (id) {
    case 0: return text.Text("filter.state.normal", "Normal");
    case 2: return text.Text("filter.state.hero", "With hero");
    case 3: return text.Text("filter.state.wheel", "Mount wheel");
    case 4: return text.Text("filter.state.ride", "Being ridden");
    case 5: return text.Text("filter.state.working", "Working");
    case 6: return text.Text("filter.state.rest", "Resting");
    case 7: return text.Text("filter.state.puzzle", "Puzzle wheel");
    case 8: return text.Text("filter.state.hub", "Home hub");
    default: return text.Text("filter.unknown", "Unknown");
    }
}

inline std::string QualityName(const cabbird::sdk::Localizer& text, int id) {
    switch (id) {
    case 1: return text.Text("filter.quality.dark-red", "Dark red");
    case 2: return text.Text("filter.quality.light-red", "Light red");
    case 3: return text.Text("filter.quality.blue", "Blue");
    case 4: return text.Text("filter.quality.purple", "Purple");
    case 5: return text.Text("filter.quality.gold", "Gold");
    case 6: return text.Text("filter.quality.shiny", "Shiny");
    default: return text.Text("filter.unknown", "Unknown");
    }
}

} // namespace kiboorganize
