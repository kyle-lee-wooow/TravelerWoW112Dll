#pragma once
#include "turning_math.h"

// Included after the main-thread memory/Lua helpers in dllmain.cpp.
namespace BackwardControl {
constexpr float tau = 6.283185307179586f;
bool active = false;
bool haveTarget = false;
bool explicitHeading = false;
uint64_t owner = 0;
uintptr_t ownerObject = 0;
Vector3 destination{};
float heading = 0;
float turnDegreesPerSecond = 30;
ULONGLONG lastTurn = 0;
Vector3 segmentStart{};
std::string status = "idle";
HHOOK inputHook = nullptr;
ULONGLONG startupAt = 0;
bool starting = false, startupVerified = false;
uint32_t flagsBefore = 0, flagsAfter = 0, actionTimestamp = 0;
bool beforeValid = false, afterValid = false, controllerValid = false;
uint32_t controllerFlags = 0;
bool controllerFlagsValid = false;
bool pressPending = false;
ULONGLONG pressedAt = 0;
uint32_t controllerFlagsBefore = 0;
bool controllerBeforeValid = false;

bool facing(float& value) {
    const unsigned char expected[] = {0xD9,0x86,0xC4,0x09,0,0};
    unsigned char actual[sizeof(expected)]{};
    return ReadHealingMemory(0x600CE3, actual, sizeof(actual))
        && !memcmp(expected, actual, sizeof(expected))
        && GetLocalPlayer()
        && ReadHealingMemory(reinterpret_cast<uintptr_t>(GetLocalPlayer()) + 0x9C4, &value, 4)
        && std::isfinite(value) && value >= 0 && value < tau;
}

bool setFacing(float value) {
    // Local client disassembly: CMovement at object+0x9A8, orientation at +0x1C.
    // This setter also notifies the movement system (0x7C5CD0).
    const unsigned char expected[] = {0x55,0x8B,0xEC,0x56,0x8B,0xF1,0xD9,0x46,0x1C};
    unsigned char actual[sizeof(expected)]{};
    if (!ReadHealingMemory(0x7C6F30, actual, sizeof(actual)) || memcmp(expected, actual, sizeof(expected))) return false;
    __try {
        void* player = GetLocalPlayer();
        if (!player) return false;
        reinterpret_cast<void(__thiscall*)(void*, float)>(0x7C6F30)(
            reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(player) + 0x9A8), value);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

bool backwardFlags(uint32_t& flags) {
    // Same authoritative CMovement pointer used by the client's 0x514DA0.
    uintptr_t movement = 0;
    return GetLocalPlayer()
        && ReadHealingMemory(reinterpret_cast<uintptr_t>(GetLocalPlayer()) + 0x118, &movement, sizeof(movement))
        && movement && ReadHealingMemory(movement + 0x40, &flags, 4);
}

bool nativeAction(uint32_t mask, bool pressed) {
    const unsigned char expected[] = {0x55,0x8B,0xEC,0x53,0x8B,0x5D,0x08,0x56};
    unsigned char actual[sizeof(expected)]{};
    if (!ReadHealingMemory(0x515090, actual, sizeof(actual)) || memcmp(expected, actual, sizeof(expected))) return false;
    __try {
        void* controller = *reinterpret_cast<void**>(0xBE1148);
        if (pressed) controllerValid = controller != nullptr;
        if (!controller || !GetLocalPlayer()) return false;
        const uint32_t timestamp = *reinterpret_cast<uint32_t*>(0xCF0BC8);
        if (pressed) actionTimestamp = timestamp;
        // MoveBackwardStart/Stop at 0x513E80/0x513EB0 use action mask 0x20.
        typedef void(__thiscall* Action)(void*, uint32_t, int, uint32_t, int);
        reinterpret_cast<Action>(0x515090)(controller, mask, pressed ? 1 : 0, timestamp, 0);
        if (pressed) controllerFlagsValid = ReadHealingMemory(reinterpret_cast<uintptr_t>(controller) + 4, &controllerFlags, 4);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

bool nativeBackward(bool pressed) { return nativeAction(0x20, pressed); }

void stop(const char* reason, bool forget = false) {
    const bool released = !active || nativeBackward(false);
    active = false;
    starting = false;
    pressPending = false;
    if (forget) haveTarget = false;
    status = reason;
    if (!released) status += ":native_stop_failed";
}

LRESULT CALLBACK input(int code, WPARAM wParam, LPARAM lParam) {
    if (code >= 0 && wParam == PM_REMOVE && active) {
        const MSG* message = reinterpret_cast<const MSG*>(lParam);
        if (message->message == WM_KEYDOWN || message->message == WM_SYSKEYDOWN) {
            const UINT key = static_cast<UINT>(message->wParam);
            char binding[64]{};
            if ((key >= 'A' && key <= 'Z') || (key >= '0' && key <= '9')) { binding[0] = static_cast<char>(key); }
            else if (key >= VK_F1 && key <= VK_F24) sprintf_s(binding, "F%u", key - VK_F1 + 1);
            else if (key >= VK_NUMPAD0 && key <= VK_NUMPAD9) sprintf_s(binding, "NUMPAD%u", key - VK_NUMPAD0);
            else if (key == VK_UP) strcpy_s(binding, "UP");
            else if (key == VK_DOWN) strcpy_s(binding, "DOWN");
            else if (key == VK_LEFT) strcpy_s(binding, "LEFT");
            else if (key == VK_RIGHT) strcpy_s(binding, "RIGHT");
            else if (key == VK_SPACE) strcpy_s(binding, "SPACE");
            if (binding[0]) {
                std::string name;
                if (GetKeyState(VK_CONTROL) & 0x8000) name += "CTRL-";
                if (GetKeyState(VK_MENU) & 0x8000) name += "ALT-";
                if (GetKeyState(VK_SHIFT) & 0x8000) name += "SHIFT-";
                name += binding;
                const std::string script = "local a=GetBindingAction(" + QuoteHealingLua(name) +
                    "); Traveler112ManualMove=(a=='MOVEFORWARD' or a=='MOVEBACKWARD' or a=='STRAFELEFT' or "
                    "a=='STRAFERIGHT' or a=='TURNLEFT' or a=='TURNRIGHT' or a=='JUMP' or a=='TOGGLEAUTORUN') and 1 or 0";
                double cancel = 0;
                if (ExecuteLuaOnMainThread(script.c_str())
                    && ReadHealingLuaGlobal("Traveler112ManualMove", &cancel, nullptr, 0) && cancel == 1)
                    stop("manual_input");
            }
        }
        if ((message->message == WM_LBUTTONDOWN && (GetKeyState(VK_RBUTTON) & 0x8000))
            || message->message == WM_RBUTTONDOWN || message->message == WM_KILLFOCUS)
            stop("manual_input");
    }
    return CallNextHookEx(inputHook, code, wParam, lParam);
}

std::string start(const std::string& inputText) {
    std::istringstream args(inputText);
    std::string command, extra;
    float x = 0, y = 0, requestedHeading = 0;
    args >> command;
    if (!(args >> x >> y) || !std::isfinite(x) || !std::isfinite(y)) return "error: use backto <x> <y> [facing]";
    args >> std::ws;
    const bool supplied = !args.eof();
    if (supplied && (!(args >> requestedHeading)
        || !std::isfinite(requestedHeading) || requestedHeading < 0 || requestedHeading >= tau))
        return "error: facing must be radians in [0, 2*pi)";
    float requestedSpeed = 30;
    args >> std::ws;
    if (!args.eof() && (!(args >> requestedSpeed) || !std::isfinite(requestedSpeed)
        || requestedSpeed < 30 || requestedSpeed > 90)) return "error: turn speed must be 30-90 degrees/sec";
    if (args >> extra) return "error: use backto <x> <y> [facing [turn_deg_per_sec]]";
    if (haveTarget && owner == GetPlayerGuid() && ownerObject == reinterpret_cast<uintptr_t>(GetLocalPlayer())
        && destination.x == x && destination.y == y
        && explicitHeading == supplied && (!supplied || std::fabs(requestedHeading - heading) < 0.00001f))
    {
        if (!active) return "error: backto stopped: " + status + "; use backto status";
        turnDegreesPerSecond = requestedSpeed;
        if (starting) return "pending: backward startup";
        uint32_t flags = 0;
        if (!backwardFlags(flags) || !(flags & 2)) {
            stop("backward_state_lost");
            return "error: backward state lost; use backto status";
        }
        return "ok";
    }
    Vector3 current{};
    float currentHeading = 0;
    if (!ReadHealingPosition(GetLocalPlayer(), current) || !facing(currentHeading)) return "error: player position or facing unavailable";
    if (!supplied) requestedHeading = currentHeading;
    const float dx = x - current.x, dy = y - current.y;
    const float distance = std::hypot(dx, dy);
    if (!std::isfinite(distance)) return "error: invalid destination";
    // Explicit headings permit short arc segments. Omitted heading remains a straight ray.
    const float lateral = std::fabs(dx * std::sin(requestedHeading) - dy * std::cos(requestedHeading));
    const float behind = -(dx * std::cos(requestedHeading) + dy * std::sin(requestedHeading));
    if (distance > 0.5f && (behind <= 0 || (!supplied && lateral > 0.5f)))
        return "error: destination must be behind the requested facing";
    const Vector3 goal{x, y, current.z};
    if (distance > 0.5f) {
        const int clear = EstimateHealingLos(current, goal);
        if (clear < 0) return "error: destination collision check unavailable";
        if (!clear) return "error: destination blocked by scene geometry";
    }
    if (g_playing.load() || g_fishing.load()) return "error: stop route playback and fishing first";
    if (!inputHook) inputHook = SetWindowsHookExW(WH_GETMESSAGE, input, nullptr, GetCurrentThreadId());
    if (!inputHook) return "error: manual-input hook unavailable";
    const bool continuing = active && owner == GetPlayerGuid()
        && ownerObject == reinterpret_cast<uintptr_t>(GetLocalPlayer());
    if (!continuing) {
        stop("replaced", true);
        uintptr_t controller = 0;
        controllerBeforeValid = ReadHealingMemory(0xBE1148, &controller, sizeof(controller)) && controller
            && ReadHealingMemory(controller + 4, &controllerFlagsBefore, 4);
        // A stale held bit makes 0x514840 ignore the next press entirely.
        // Release only our backward input; do not clear unrelated physical keys.
        if (!nativeBackward(false)) return "error: native backward reset failed";
        if (!ExecuteClickToMoveOnMainThread(ClickToMoveType::Stop, current) || !setFacing(currentHeading))
            return "error: movement or facing unavailable";
        lastTurn = GetTickCount64();
    }
    segmentStart = current;
    destination = {x, y, current.z}; heading = requestedHeading; explicitHeading = supplied;
    turnDegreesPerSecond = requestedSpeed;
    owner = GetPlayerGuid(); ownerObject = reinterpret_cast<uintptr_t>(GetLocalPlayer()); haveTarget = true;
    if (distance <= 0.5f) { stop("arrived"); return "ok"; }
    if (!continuing) {
        startupAt = GetTickCount64();
        startupVerified = false;
        beforeValid = backwardFlags(flagsBefore);
        afterValid = false;
        controllerValid = controllerFlagsValid = false;
    }
    if (!continuing) {
        // Let CTM stop drain before enqueueing backward, on a later game tick.
        pressPending = true;
        pressedAt = 0;
        starting = true;
    }
    active = true; status = starting ? "starting" : "moving";
    return starting ? "pending: backward startup" : "ok";
}

void tick() {
    if (!active) return;
    Vector3 current{};
    if (GetPlayerGuid() != owner || reinterpret_cast<uintptr_t>(GetLocalPlayer()) != ownerObject
        || !ReadHealingPosition(GetLocalPlayer(), current)) { stop("player_changed", true); return; }
    if (pressPending) {
        if (GetTickCount64() - startupAt < 40) return;
        if (!nativeBackward(true)) { stop("native_start_failed"); return; }
        pressPending = false;
        pressedAt = GetTickCount64();
        afterValid = backwardFlags(flagsAfter);
        return;
    }
    uint32_t flags = 0;
    const bool valid = backwardFlags(flags);
    if (starting) {
        const ULONGLONG elapsed = GetTickCount64() - startupAt;
        if (GetTickCount64() - pressedAt >= 20 && valid && (flags & 2)) {
            starting = false; startupVerified = true; status = "moving";
        } else if (elapsed >= 750) { stop("backward_state_not_set"); return; }
    } else if (!valid || !(flags & 2)) { stop("backward_state_lost"); return; }
    const float dx = destination.x - current.x, dy = destination.y - current.y;
    if (std::hypot(dx, dy) <= 0.5f) { stop("arrived"); return; }
    const float segmentX = destination.x - segmentStart.x;
    const float segmentY = destination.y - segmentStart.y;
    if (dx * segmentX + dy * segmentY <= 0) { stop("passed_waypoint"); return; }
    float actual = 0;
    if (!facing(actual)) { stop("facing_unavailable"); return; }
    const ULONGLONG now = GetTickCount64();
    const float seconds = static_cast<float>(now - lastTurn) / 1000.0f;
    lastTurn = now;
    const float next = TurningMath::advance(actual, heading, seconds, turnDegreesPerSecond);
    if (!setFacing(next)) stop("facing_failed");
}

std::string startupResult() {
    tick();
    if (starting) return "pending: backward startup";
    if (startupVerified && (active || status == "arrived" || status == "passed_waypoint")) return "ok";
    return "error: backto stopped: " + status + "; use backto status";
}

std::string snapshot() {
    tick();
    float actual = 0;
    uint32_t flags = 0;
    const bool valid = backwardFlags(flags);
    return "{\"active\":" + std::string(active ? "true" : "false")
        + ",\"destination\":" + (haveTarget ? "{\"x\":" + std::to_string(destination.x)
            + ",\"y\":" + std::to_string(destination.y) + "}" : "null")
        + ",\"heading\":" + (haveTarget ? std::to_string(heading) : "null")
        + ",\"turn_deg_per_sec\":" + std::to_string(turnDegreesPerSecond)
        + ",\"actual_facing\":" + (facing(actual) ? std::to_string(actual) : "null")
        + ",\"movement_flags\":" + (valid ? std::to_string(flags) : "null")
        + ",\"backward\":" + (valid ? (flags & 2 ? "true" : "false") : "null")
        + ",\"starting\":" + (starting ? "true" : "false")
        + ",\"startup_verified\":" + (startupVerified ? "true" : "false")
        + ",\"startup_started_ms\":" + std::to_string(startupAt)
        + ",\"startup_timeout_ms\":750"
        + ",\"press_pending\":" + (pressPending ? "true" : "false")
        + ",\"pressed_at_ms\":" + std::to_string(pressedAt)
        + ",\"controller_flags_before\":" + (controllerBeforeValid ? std::to_string(controllerFlagsBefore) : "null")
        + ",\"flags_before\":" + (beforeValid ? std::to_string(flagsBefore) : "null")
        + ",\"flags_after_call\":" + (afterValid ? std::to_string(flagsAfter) : "null")
        + ",\"controller_valid\":" + (controllerValid ? "true" : "false")
        + ",\"controller_flags_after_call\":" + (controllerFlagsValid ? std::to_string(controllerFlags) : "null")
        + ",\"action_mask\":32,\"action_timestamp\":" + std::to_string(actionTimestamp)
        + ",\"status\":" + HealingJsonString(status) + "}";
}
}
