#include "../TravelerWoW112Dll/loot_retry.h"
#include <cassert>
int main() {
    assert(LootRetry::trigger(true, 4.5f, true));
    assert(!LootRetry::trigger(true, 4.5f, false));
    assert(!LootRetry::trigger(true, 4.6f, true));
    assert(LootRetry::trigger(true, 3.0f, false));
    assert(!LootRetry::lateResponseGrace(true, false, 399));
    assert(LootRetry::lateResponseGrace(true, false, 400));
    assert(LootRetry::lateResponseGrace(true, false, 599));
    assert(!LootRetry::lateResponseGrace(true, false, 600));
    assert(!LootRetry::lateResponseGrace(true, true, 500));
    assert(LootRetry::withinInteractionRange(true, 3.0f));
    assert(!LootRetry::withinInteractionRange(true, 3.01f));
    assert(LootRetry::withinInteractionRange(false, 4.5f));
    assert(LootRetry::responseTimeout(true, false) == 400);
    assert(LootRetry::responseTimeout(true, true) == 3000);
    assert(LootRetry::responseTimeout(false, false) == 3000);
    const LootRetry::Failure quick{1000, 3.0f, LootRetry::cooldown("no_loot_response")};
    assert(!LootRetry::ready(quick, 1099, 3.0f));
    assert(LootRetry::ready(quick, 1100, 3.0f));
    assert(LootRetry::cooldown("out_of_range") == 100);
    assert(LootRetry::cooldown("loot_window_blocked") == 2000);
    const LootRetry::Failure failure{1000, 4.5f};
    assert(!LootRetry::ready(failure, 1249, 2.0f));
    assert(LootRetry::ready(failure, 1250, 3.5f));
    assert(!LootRetry::ready(failure, 1250, 3.6f));
    assert(!LootRetry::ready(failure, 2999, 4.5f));
    assert(LootRetry::ready(failure, 3000, 4.5f));
    for (const auto* reason : {"out_of_range", "no_loot_response", "loot_window_blocked", "interaction_failed", "disappeared", "game_error", "closed_with_items"})
        assert(LootRetry::temporary(reason));
    for (const auto* reason : {"inventory_full", "bind_confirmation_required", "stopped", "character_changed"})
        assert(!LootRetry::temporary(reason));
}
