#pragma once
#include "highlight_observer.h"
#include "highlight_projection.h"

namespace CreatureHighlight {
std::unordered_map<uint64_t, unsigned> marks;
ULONGLONG lastTick = 0;
uint64_t player = 0;
uintptr_t manager = 0;
uint32_t map = 0;
unsigned projected = 0, displayed = 0;
std::string failure = "idle", details = "[]";
bool cameraReady = false;

bool ensure() {
    double ready = 0;
    return HealingRuntimeMatches() &&
        ((ReadHealingLuaGlobal("Traveler112HighlightReady", &ready, nullptr, 0) && ready == 2)
        || (ExecuteLuaOnMainThread(kHighlightLua)
            && ReadHealingLuaGlobal("Traveler112HighlightReady", &ready, nullptr, 0) && ready == 2));
}

bool signature(uintptr_t address, const unsigned char* bytes, size_t count) {
    unsigned char actual[32]{};
    return count <= sizeof(actual) && ReadHealingMemory(address, actual, count) && !memcmp(bytes, actual, count);
}

bool supported() {
    const unsigned char getter[] = {0xA1,0xBC,0xB2,0xB4,0,0x8B,0x80,0xB8,0x65,0,0,0xC3};
    const unsigned char perspective[] = {0x55,0x8B,0xEC,0xD9,0x45,0x08};
    return signature(0x4818F0, getter, sizeof(getter))
        && signature(0x5C3CC0, perspective, sizeof(perspective));
}

bool readFov(uintptr_t camera, float& fov) {
    uintptr_t vtable = 0, getter = 0;
    if (!ReadHealingMemory(camera, &vtable, 4) || !vtable || !ReadHealingMemory(vtable, &getter, 4)) return false;
    const unsigned char dynamic[] = {0xF6,0x81,0x90,0,0,0,0x08};
    const unsigned char fixed[] = {0xD9,0x41,0x40,0xC3};
    if (!((getter == 0x50D6D0 && signature(getter, dynamic, sizeof(dynamic)))
        || (getter == 0x50B220 && signature(getter, fixed, sizeof(fixed))))) return false;
    __try {
        fov = reinterpret_cast<float(__thiscall*)(void*)>(getter)(reinterpret_cast<void*>(camera));
        return std::isfinite(fov);
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

bool readCamera(HighlightProjection::Camera& result) {
    uintptr_t world = 0, camera = 0;
    return supported() && ReadHealingMemory(0xB4B2BC, &world, 4) && world
        && ReadHealingMemory(world + 0x65B8, &camera, 4) && camera
        && ReadHealingMemory(camera + 8, &result.position, sizeof(result.position))
        && ReadHealingMemory(camera + 0x14, &result.forward, sizeof(result.forward))
        && ReadHealingMemory(camera + 0x20, &result.left, sizeof(result.left))
        && ReadHealingMemory(camera + 0x2C, &result.up, sizeof(result.up))
        && ReadHealingMemory(0xC7B49C, &result.aspect, 4) && readFov(camera, result.fov)
        && HighlightProjection::valid(result);
}

void tick() {
    if (marks.empty()) return;
    const ULONGLONG now = GetTickCount64();
    if (lastTick && now - lastTick < 20) return;
    lastTick = now;
    projected = displayed = 0;
    cameraReady = false;
    uintptr_t currentManager = 0;
    uint32_t currentMap = 0;
    if (GetPlayerGuid() != player || !ReadHealingMemory(address_ObjectManager, &currentManager, 4)
        || !currentManager || currentManager != manager
        || !ReadHealingMemory(currentManager + 0xCC, &currentMap, 4) || currentMap != map) {
        marks.clear(); failure = "world_changed"; details = "[]";
        ExecuteLuaOnMainThread("if Traveler112HighlightHide then Traveler112HighlightHide() end");
        return;
    }
    if (!ensure()) { failure = "ui_unavailable"; return; }
    HighlightProjection::Camera camera{};
    cameraReady = readCamera(camera);
    failure = cameraReady ? "ok" : "camera_unavailable";
    std::string script = "Traveler112HighlightBegin();";
    std::ostringstream rows;
    rows << '[';
    bool first = true;
    for (auto entry = marks.begin(); entry != marks.end();) {
        const uint64_t guid = entry->first;
        void* object = HealingObjectByGuid(guid);
        const auto state = ReadCreatureLootState(object);
        const bool removed = !object || (state.deadValid && state.dead);
        std::string reason = !object ? "guid_missing" : state.deadValid && state.dead ? "dead"
            : !state.deadValid ? "health_unavailable" : !cameraReady ? "camera_unavailable" : "position_unavailable";
        Vector3 position{};
        float u = 0, v = 0;
        if (!removed && state.deadValid && cameraReady && ReadHealingPosition(object, position)) {
            // Base position is at the feet. A fixed 3-world-unit lift anchors above humanoid heads.
            const HighlightProjection::Point head{position.x, position.y, position.z + 3.0f};
            const auto result = HighlightProjection::project(camera, head, u, v);
            reason = result == HighlightProjection::Result::visible ? "projected"
                : result == HighlightProjection::Result::behind ? "behind_camera"
                : result == HighlightProjection::Result::offscreen ? "off_screen" : "invalid_projection";
            if (result == HighlightProjection::Result::visible) {
                ++projected;
                script += "Traveler112HighlightProject('" + std::to_string(guid) + "',"
                    + std::to_string(entry->second) + "," + std::to_string(u) + "," + std::to_string(v) + ");";
            }
        }
        if (!first) rows << ',';
        first = false;
        rows << "{\"guid\":\"" << guid << "\",\"reason\":" << HealingJsonString(reason)
            << ",\"screen_x\":" << (reason == "projected" ? std::to_string(u) : "null")
            << ",\"screen_y\":" << (reason == "projected" ? std::to_string(v) : "null") << '}';
        if (removed) entry = marks.erase(entry); else ++entry;
    }
    rows << ']'; details = rows.str();
    if (!ExecuteLuaOnMainThread(script.c_str())) { failure = "ui_update_failed"; return; }
    double visible = 0;
    if (!ReadHealingLuaGlobal("Traveler112HighlightVisible", &visible, nullptr, 0) || visible < 0 || visible > 64)
        failure = "ui_result_unavailable";
    else {
        displayed = static_cast<unsigned>(visible);
        if (displayed < projected) failure = "ui_not_visible";
    }
}

std::string status() {
    tick();
    return "{\"renderer\":\"world_projection\",\"registered\":" + std::to_string(marks.size())
        + ",\"projected\":" + std::to_string(projected) + ",\"displayed\":" + std::to_string(displayed)
        + ",\"camera_ready\":" + (cameraReady ? "true" : "false")
        + ",\"head_offset\":3,\"reason\":" + HealingJsonString(failure) + ",\"entries\":" + details + "}";
}

std::string command(const std::string& input) {
    std::istringstream args(input);
    std::string name, id, icon, extra;
    args >> name >> id;
    if (id == "status" && !(args >> extra)) return status();
    if (id == "clear" && !(args >> extra)) {
        if (!ensure() || !ExecuteLuaOnMainThread("Traveler112HighlightHide()")) return "error: highlight UI unavailable";
        marks.clear(); projected = displayed = 0; details = "[]"; failure = "cleared";
        return "ok";
    }
    if (!(args >> icon) || (args >> extra) || id.empty() || id.size() > 20
        || id.find_first_not_of("0123456789") != std::string::npos)
        return "error: use highlight <decimal guid> <skull|star|circle|diamond|moon|triangle> or highlight clear|status";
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
    if (!supported()) return "error: unsupported camera client signature";
    HighlightProjection::Camera camera{};
    if (!readCamera(camera)) {
        cameraReady = false; failure = "camera_unavailable";
        return "error: camera unavailable; use highlight status";
    }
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
    lastTick = 0;
    tick();
    return failure == "ok" ? "ok" : "error: highlight update failed; use highlight status";
}
}
