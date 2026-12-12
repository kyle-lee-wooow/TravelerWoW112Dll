#pragma once
#include <cstdint>
#include <string>

namespace LootRetry {
struct Failure { uint64_t at; float distance; uint64_t cooldown = 2000; };
inline uint64_t cooldown(const std::string& reason) {
    return reason == "no_loot_response" || reason == "out_of_range" || reason == "interaction_failed" ? 100 : 2000;
}
inline uint64_t responseTimeout(bool pass, bool opened) { return pass && !opened ? 400 : 3000; }
inline bool withinInteractionRange(bool pass, float distance) { return !pass || distance <= 3.0f; }
inline bool trigger(bool pass, float distance, bool approaching) {
    return withinInteractionRange(pass, distance) || (approaching && distance <= 4.5f);
}
inline bool lateResponseGrace(bool pass, bool opened, uint64_t elapsed) {
    return pass && !opened && elapsed >= 400 && elapsed < 600;
}
inline bool temporary(const std::string& reason) {
    return reason == "out_of_range" || reason == "no_loot_response"
        || reason == "loot_window_blocked" || reason == "interaction_failed"
        || reason == "disappeared" || reason == "game_error" || reason == "closed_with_items";
}
inline bool ready(const Failure& failure, uint64_t now, float distance) {
    const uint64_t elapsed = now - failure.at;
    return elapsed >= failure.cooldown || (elapsed >= 250 && distance <= failure.distance - 1.0f);
}
}
