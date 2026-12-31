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
std::string cameraFailure = "not_sampled";
HighlightProjection::Camera cameraSample{};
bool cameraSampleValid = false;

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

bool callFov(uintptr_t camera, uintptr_t getter, float& fov) {
    __try {
        fov = reinterpret_cast<float(__thiscall*)(void*)>(getter)(reinterpret_cast<void*>(camera));
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

bool readFov(uintptr_t camera, float& fov) {
    uintptr_t vtable = 0, getter = 0;
    if (!ReadHealingMemory(camera, &vtable, 4) || !vtable || !ReadHealingMemory(vtable, &getter, 4)) {
        cameraFailure = "fov_vtable_unavailable"; return false;
    }
    const unsigned char dynamic[] = {0xF6,0x81,0x90,0,0,0,0x08};
    const unsigned char fixed[] = {0xD9,0x41,0x40,0xC3};
    if (!((getter == 0x50D6D0 && signature(getter, dynamic, sizeof(dynamic)))
        || (getter == 0x50B220 && signature(getter, fixed, sizeof(fixed))))) {
        cameraFailure = "unsupported_fov_getter_" + std::to_string(getter); return false;
    }
    if (!callFov(camera, getter, fov)) { cameraFailure = "fov_call_fault"; return false; }
    if (!std::isfinite(fov)) { cameraFailure = "nonfinite_fov"; return false; }
    return true;
}

bool readCamera(HighlightProjection::Camera& result) {
    uintptr_t world = 0, camera = 0;
    result = {}; cameraSample = {}; cameraSampleValid = false;
    if (!supported()) { cameraFailure = "unsupported_camera_signature"; return false; }
    if (!ReadHealingMemory(0xB4B2BC, &world, 4) || !world) { cameraFailure = "world_frame_unavailable"; return false; }
    if (!ReadHealingMemory(world + 0x65B8, &camera, 4) || !camera) { cameraFailure = "camera_pointer_unavailable"; return false; }
    if (!(ReadHealingMemory(camera + 8, &result.position, sizeof(result.position))
        && ReadHealingMemory(camera + 0x14, &result.forward, sizeof(result.forward))
        && ReadHealingMemory(camera + 0x20, &result.left, sizeof(result.left))
        && ReadHealingMemory(camera + 0x2C, &result.up, sizeof(result.up)))) {
        cameraFailure = "camera_basis_read_failed"; return false;
    }
    // 0x6830C1 loads camera+0x44 for argument 2 (aspect) of 0x5C3CC0.
    // 0xC7B49C is argument 4 (far plane), not aspect.
    if (!ReadHealingMemory(camera + 0x44, &result.aspect, 4)) { cameraFailure = "aspect_read_failed"; return false; }
    if (!readFov(camera, result.fov)) return false;
    cameraSample = result;
    cameraSampleValid = true;
    if (!std::isfinite(result.aspect) || result.aspect <= 0.1f || result.aspect >= 10) {
        cameraFailure = "invalid_aspect"; return false;
    }
    if (!std::isfinite(result.fov) || result.fov <= 0.01f || result.fov >= 3.13f) {
        cameraFailure = "invalid_fov"; return false;
    }
    if (!HighlightProjection::valid(result)) { cameraFailure = "invalid_camera_basis"; return false; }
    cameraFailure = "ok";
    return true;
}

bool targetPosition(void* object, Vector3& position, bool& removed, float& lift) {
    removed = !object;
    if (!object) return false;
    const uintptr_t base = reinterpret_cast<uintptr_t>(object);
    uint32_t type = 0;
    if (!ReadHealingMemory(base + offset_ObjectType, &type, 4)) return false;
    if (type == kGameObjectType) {
        uintptr_t fields = 0;
        uint32_t objectType = 0, state = 0;
        if (!ReadHealingMemory(base + offset_ObjectDescriptor, &fields, sizeof(fields))
            || !fields || !ReadHealingMemory(fields + kGameObjectTypeField, &objectType, 4)
            || !ReadHealingMemory(fields + kGameObjectStateField, &state, 4))
            return false;
        // Vanilla chests are READY (1) before opening.
        removed = objectType == 3 && state != 1;
        lift = 1.0f;
        return !removed && ReadGameObjectPosition(fields, position);
    }
    if (type != 3) return false;
    const auto state = ReadCreatureLootState(object);
    removed = state.deadValid && state.dead;
    lift = 3.0f;
    return state.deadValid && !removed && ReadHealingPosition(object, position);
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
        Vector3 position{};
        bool removed = false;
        float lift = 0;
        const bool ready = targetPosition(object, position, removed, lift);
        std::string reason = !object ? "guid_missing" : removed ? "target_inactive"
            : !ready ? "position_unavailable" : "camera_unavailable";
        float u = 0, v = 0;
        if (ready && cameraReady) {
            const HighlightProjection::Point head{position.x, position.y, position.z + lift};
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
    if (marks.empty()) {
        HighlightProjection::Camera camera{};
        cameraReady = readCamera(camera);
        if (!cameraReady) failure = "camera_unavailable";
        else if (failure == "camera_unavailable") failure = "idle";
    }
    tick();
    const auto finiteNumber = [](float value) { return std::isfinite(value) ? std::to_string(value) : "null"; };
    return "{\"renderer\":\"world_projection\",\"registered\":" + std::to_string(marks.size())
        + ",\"projected\":" + std::to_string(projected) + ",\"displayed\":" + std::to_string(displayed)
        + ",\"camera_ready\":" + (cameraReady ? "true" : "false")
        + ",\"camera_error\":" + HealingJsonString(cameraFailure)
        + ",\"camera_aspect\":" + (cameraSampleValid ? finiteNumber(cameraSample.aspect) : "null")
        + ",\"camera_fov\":" + (cameraSampleValid ? finiteNumber(cameraSample.fov) : "null")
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
        return "error: use highlight <decimal guid> <skull|star|circle|diamond|moon|triangle|square> or highlight clear|status";
    uint64_t guid = 0;
    std::istringstream number(id);
    if (!(number >> guid) || !guid) return "error: invalid object guid";
    unsigned index = 0;
    if (icon == "star") index = 1;
    else if (icon == "circle") index = 2;
    else if (icon == "diamond") index = 3;
    else if (icon == "triangle") index = 4;
    else if (icon == "moon") index = 5;
    else if (icon == "square") index = 6;
    else if (icon == "skull") index = 8;
    else return "error: unsupported highlight icon";
    if (!supported()) return "error: unsupported camera client signature";
    HighlightProjection::Camera camera{};
    if (!readCamera(camera)) {
        cameraReady = false; failure = "camera_unavailable";
        return "error: camera unavailable (" + cameraFailure + "); use highlight status";
    }
    void* object = HealingObjectByGuid(guid);
    Vector3 position{};
    bool removed = false;
    float lift = 0;
    if (!targetPosition(object, position, removed, lift))
        return "error: visible highlight target unavailable";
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
