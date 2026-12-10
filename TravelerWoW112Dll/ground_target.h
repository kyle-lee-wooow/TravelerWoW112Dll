#pragma once

namespace GroundTarget {
bool matches(uintptr_t address, const unsigned char* expected, size_t size) {
    unsigned char actual[32]{};
    return size <= sizeof(actual) && ReadHealingMemory(address, actual, size)
        && !memcmp(actual, expected, size);
}

bool runtimeMatches() {
    // Traced from the local client's SpellIsTargeting and terrain-click paths.
    const unsigned char targeting[] = {0x33,0xC0,0x66,0x39,0x05,0xC0,0xCA,0xCE,0x00};
    const unsigned char confirm[] = {0x66,0xA1,0xC0,0xCA,0xCE,0x00,0x66,0x85,0xC0};
    return matches(0x6E48A0, targeting, sizeof(targeting))
        && matches(0x6E60F0, confirm, sizeof(confirm));
}

bool projectGround(float x, float y, float referenceZ, Vector3& hit) {
    const unsigned char expected[] = {0x55,0x8B,0xEC,0x8B,0x45,0x14,0x50,0x8B,0x45,0x10};
    if (!matches(0x672170, expected, sizeof(expected))) return false;
    Vector3 top{x, y, referenceZ + 8.0f}, bottom{x, y, referenceZ - 40.0f};
    float fraction = 1.0f;
    __try {
        // ECX=start, EDX=end; stack=unused, hit XYZ, fraction, collision mask; ret 16.
        typedef unsigned char(__fastcall* Trace)(Vector3*, Vector3*, int, Vector3*, float*, uint32_t);
        const bool found = reinterpret_cast<Trace>(0x672170)(&top, &bottom, 0, &hit, &fraction, 0x100) != 0;
        return found && std::isfinite(hit.x) && std::isfinite(hit.y) && std::isfinite(hit.z)
            && hit.z <= top.z && hit.z >= bottom.z;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

int confirm(Vector3& position) {
    __try {
        uint16_t flags = 0;
        if (!ReadHealingMemory(0xCECAC0, &flags, sizeof(flags))) return -1;
        if (!(flags & 0x60)) return 0;
        typedef unsigned char(__fastcall* Confirm)(Vector3*);
        return reinterpret_cast<Confirm>(0x6E60F0)(&position) ? 1 : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return -1; }
}

std::string command(const std::string& input) {
    std::istringstream args(input);
    std::string name, extra;
    float x = 0, y = 0, z = 0;
    args >> name;
    if (!(args >> x >> y) || !std::isfinite(x) || !std::isfinite(y))
        return "error: use rightclickworld <finite x> <finite y> [finite z]";
    args >> std::ws;
    const bool explicitZ = !args.eof();
    if (explicitZ && (!(args >> z) || !std::isfinite(z) || (args >> extra)))
        return "error: use rightclickworld <finite x> <finite y> [finite z]";
    Vector3 player{};
    if (!ReadHealingPosition(GetLocalPlayer(), player)) return "error: player unavailable";
    if (!runtimeMatches()) return "error: unsupported ground-target client signature";
    uint16_t flags = 0;
    if (!ReadHealingMemory(0xCECAC0, &flags, sizeof(flags))) return "error: targeting state unavailable";
    if (!(flags & 0x60)) return "error: no pending ground-target spell";
    Vector3 position{x, y, z};
    if (!explicitZ && !projectGround(x, y, player.z, position))
        return "error: ground height unavailable; provide explicit z";
    const int result = confirm(position);
    if (result < 0) return "error: ground-target confirmation fault; outcome unknown";
    return result ? "ok" : "error: ground-target confirmation rejected";
}
}
