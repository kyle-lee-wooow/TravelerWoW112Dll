#pragma once
#include <cstdint>
#include <string>

namespace LootRetry {
struct Failure { uint64_t at; float distance; };
inline bool temporary(const std::string& reason) {
    return reason == "out_of_range" || reason == "no_loot_response"
        || reason == "loot_window_blocked" || reason == "interaction_failed"
        || reason == "disappeared" || reason == "game_error" || reason == "closed_with_items";
}
inline bool ready(const Failure& failure, uint64_t now, float distance) {
    const uint64_t elapsed = now - failure.at;
    return elapsed >= 2000 || (elapsed >= 250 && distance <= failure.distance - 1.0f);
}
}
