#pragma once

namespace GuidCasting {
bool matches(uintptr_t address, const unsigned char* expected, size_t size) {
    unsigned char actual[16]{};
    return size <= sizeof(actual) && ReadHealingMemory(address, actual, size) && !memcmp(actual, expected, size);
}

int attackable(void* player, void* target) {
    // UnitCanAttack('player','target') resolves units, then calls this method.
    const unsigned char expected[] = {0x55,0x8B,0xEC,0x56,0x8B,0x75,0x08,0x8B,0x46,0x08};
    if (!matches(0x606980, expected, sizeof(expected))) return -1;
    __try {
        return reinterpret_cast<unsigned char(__thiscall*)(void*, void*)>(0x606980)(player, target) ? 1 : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return -1; }
}

bool select(uint64_t guid) {
    // TargetUnit's internal GUID wrapper pushes the uint64 and calls this ret-8 function.
    const unsigned char expected[] = {0x55,0x8B,0xEC,0x83,0xEC,0x20,0x53,0x56,0x57};
    if (!matches(0x493540, expected, sizeof(expected))) return false;
    __try {
        reinterpret_cast<void(__stdcall*)(uint64_t)>(0x493540)(guid);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

std::string command(const std::string& input) {
    const size_t first = input.find_first_not_of(" \t", 8);
    const size_t last = input.find_last_not_of(" \t\r\n");
    if (first == std::string::npos || last == std::string::npos) return "error: use castguid <spell> <decimal guid>";
    const size_t split = input.find_last_of(" \t", last);
    if (split == std::string::npos || split <= first) return "error: use castguid <spell> <decimal guid>";
    const size_t spellEnd = input.find_last_not_of(" \t", split);
    const std::string spell = input.substr(first, spellEnd - first + 1);
    const std::string id = input.substr(split + 1, last - split);
    if (spell.empty() || spell.size() > 256 || spell.find_first_of("\r\n") != std::string::npos
        || id.empty() || id.size() > 20 || id.find_first_not_of("0123456789") != std::string::npos)
        return "error: invalid spell or decimal guid";
    uint64_t guid = 0;
    std::istringstream number(id);
    if (!(number >> guid) || !guid) return "error: invalid decimal guid";
    if (!HealingRuntimeMatches() || !EnsureHealingObserver()) return "error: cast observer unavailable";
    void* player = GetLocalPlayer();
    void* target = HealingObjectByGuid(guid);
    uint32_t type = 0;
    if (!player || !target || !ReadHealingMemory(reinterpret_cast<uintptr_t>(target) + 0x14, &type, 4)
        || (type != 3 && type != 4)) return "error: target GUID unavailable or not a unit";
    const auto life = ReadCreatureLootState(target);
    if (!life.deadValid) return "error: target health unavailable";
    if (life.dead) return "error: target is dead";
    const int canAttack = attackable(player, target);
    if (canAttack < 0) return "error: target attackability unavailable";
    if (!canAttack) return "error: target cannot be attacked";
    if (!select(guid) || HealingUnitGuid("target") != guid) return "error: exact GUID selection failed";
    // Selecting a target can run addon events, so validate its identity and life again.
    target = HealingObjectByGuid(guid);
    const auto selectedLife = ReadCreatureLootState(target);
    if (!target || !selectedLife.deadValid || selectedLife.dead || attackable(GetLocalPlayer(), target) != 1)
        return "error: selected target became unavailable, dead or unattackable";
    const std::string script = "Traveler112GuidCastDispatch=0; local ok=pcall(function() "
        "if not UnitCanAttack('player','target') or UnitIsDead('target') then Traveler112GuidCastDispatch=-1; return end; "
        "if Traveler112BeginCast then Traveler112BeginCast(" + QuoteHealingLua(spell) + ") end; "
        "CastSpellByName(" + QuoteHealingLua(spell) + "); Traveler112GuidCastDispatch=1 end); "
        "if not ok then Traveler112GuidCastDispatch=-2 end";
    if (HealingUnitGuid("target") != guid) return "error: target changed before cast";
    if (!ExecuteLuaOnMainThread(script.c_str())) return "error: cast Lua dispatch failed";
    double dispatched = 0;
    if (!ReadHealingLuaGlobal("Traveler112GuidCastDispatch", &dispatched, nullptr, 0)) return "error: cast dispatch outcome unavailable";
    if (dispatched == -1) return "error: target rejected by client";
    if (dispatched != 1) return "error: cast dispatch rejected or Lua error";
    return "ok";
}
}
