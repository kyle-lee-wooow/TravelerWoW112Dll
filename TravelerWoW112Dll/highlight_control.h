#pragma once
#include "highlight_observer.h"

namespace CreatureHighlight {
std::unordered_map<uint64_t, unsigned> marks;
ULONGLONG lastTick = 0;
uint64_t player = 0;
uintptr_t manager = 0;
uint32_t map = 0;

bool ensure() {
    double ready = 0;
    return HealingRuntimeMatches() &&
        ((ReadHealingLuaGlobal("Traveler112HighlightReady", &ready, nullptr, 0) && ready == 1)
        || ExecuteLuaOnMainThread(kHighlightLua));
}

bool plateGuid(uintptr_t frame, uint64_t& guid) {
    // NamePlateFrame.cpp constructor and unit-binding method in the local binary.
    // The Lua userdata can reference the frame or its CScriptObject subobject.
    uint32_t vtable = 0;
    if (!ReadHealingMemory(frame, &vtable, 4)) return false;
    if (vtable == 0x81DE24 && frame >= 0x24) frame -= 0x24;
    else if (vtable != 0x81DE50) return false;
    return ReadHealingMemory(frame + 0x4E8, &guid, 8) && guid != 0;
}

bool supported() {
    const unsigned char expected[] = {0xC7,0x06,0x50,0xDE,0x81,0x00};
    unsigned char actual[sizeof(expected)]{};
    return ReadHealingMemory(0x7CB29A, actual, sizeof(actual)) && !memcmp(actual, expected, sizeof(expected));
}

void tick() {
    if (marks.empty()) return;
    const ULONGLONG now = GetTickCount64();
    if (now - lastTick < 100) return;
    lastTick = now;
    uintptr_t currentManager = 0;
    uint32_t currentMap = 0;
    if (GetPlayerGuid() != player || !ReadHealingMemory(address_ObjectManager, &currentManager, 4)
        || !currentManager || currentManager != manager
        || !ReadHealingMemory(currentManager + 0xCC, &currentMap, 4) || currentMap != map) {
        marks.clear();
        ExecuteLuaOnMainThread("if Traveler112HighlightHide then Traveler112HighlightHide() end");
        return;
    }
    for (auto entry = marks.begin(); entry != marks.end();) {
        void* object = HealingObjectByGuid(entry->first);
        const auto state = ReadCreatureLootState(object);
        if (!object || !state.deadValid || state.dead) entry = marks.erase(entry);
        else ++entry;
    }
    if (!ensure() || !ExecuteLuaOnMainThread("Traveler112HighlightScan()")) return;
    double count = 0;
    if (!ReadHealingLuaGlobal("Traveler112HighlightCount", &count, nullptr, 0) || count < 0 || count > 128) return;
    std::string script;
    for (unsigned i = 1; i <= static_cast<unsigned>(count); ++i) {
        uintptr_t frame = 0;
        uint64_t guid = 0;
        if (!ReadHealingLuaGlobal(("Traveler112HighlightPtr" + std::to_string(i)).c_str(), nullptr, nullptr, 0, &frame)
            || !plateGuid(frame, guid)) continue;
        const auto mark = marks.find(guid);
        if (mark == marks.end()) continue;
        script += "Traveler112HighlightAttach(" + std::to_string(i) + "," + std::to_string(mark->second) + ");";
    }
    if (!script.empty()) ExecuteLuaOnMainThread(script.c_str());
}

std::string command(const std::string& input) {
    std::istringstream args(input);
    std::string name, id, icon, extra;
    args >> name >> id;
    if (id == "clear" && !(args >> extra)) {
        if (!ensure() || !ExecuteLuaOnMainThread("Traveler112HighlightHide()")) return "error: highlight UI unavailable";
        marks.clear();
        return "ok";
    }
    if (!(args >> icon) || (args >> extra) || id.empty() || id.size() > 20
        || id.find_first_not_of("0123456789") != std::string::npos)
        return "error: use highlight <decimal guid> <skull|star|circle|diamond|moon|triangle> or highlight clear";
    uint64_t guid = 0;
    std::istringstream number(id);
    if (!(number >> guid) || !guid) return "error: invalid creature guid";
    unsigned index = 0;
    if (icon == "star") index = 1;
    else if (icon == "circle") index = 2;
    else if (icon == "diamond") index = 3;
    else if (icon == "triangle") index = 4;
    else if (icon == "moon") index = 5;
    else if (icon == "skull") index = 8;
    else return "error: unsupported highlight icon";
    if (!supported()) return "error: unsupported nameplate client signature";
    void* object = HealingObjectByGuid(guid);
    uint32_t type = 0;
    const auto state = ReadCreatureLootState(object);
    if (!object || !ReadHealingMemory(reinterpret_cast<uintptr_t>(object) + 0x14, &type, 4) || type != 3
        || !state.deadValid || state.dead) return "error: living visible creature unavailable";
    if (marks.size() >= 64 && !marks.count(guid)) return "error: highlight limit 64 reached";
    uintptr_t currentManager = 0;
    uint32_t currentMap = 0;
    if (!ReadHealingMemory(address_ObjectManager, &currentManager, 4) || !currentManager
        || !ReadHealingMemory(currentManager + 0xCC, &currentMap, 4)) return "error: world unavailable";
    if (!ensure()) return "error: highlight UI unavailable";
    if (!marks.empty() && (player != GetPlayerGuid() || manager != currentManager || map != currentMap)) marks.clear();
    player = GetPlayerGuid(); manager = currentManager; map = currentMap;
    marks[guid] = index;
    // Local enemy nameplates provide the moving anchor even while solo.
    ExecuteLuaOnMainThread("if ShowNameplates then ShowNameplates() end");
    lastTick = 0;
    tick();
    return "ok";
}
}
