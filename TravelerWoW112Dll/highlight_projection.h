#pragma once
#include <cmath>

namespace HighlightProjection {
struct Point { float x, y, z; };
struct Camera { Point position, forward, left, up; float fov, aspect; };
enum class Result { visible, behind, offscreen, invalid };
inline float dot(const Point& a, const Point& b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
inline bool finite(const Point& p) { return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z); }
inline bool valid(const Camera& c) {
    return finite(c.position) && finite(c.forward) && finite(c.left) && finite(c.up)
        && std::isfinite(c.fov) && c.fov > 0.01f && c.fov < 3.13f
        && std::isfinite(c.aspect) && c.aspect > 0.1f && c.aspect < 10
        && std::fabs(dot(c.forward,c.forward)-1) < 0.05f
        && std::fabs(dot(c.left,c.left)-1) < 0.05f
        && std::fabs(dot(c.up,c.up)-1) < 0.05f
        && std::fabs(dot(c.forward,c.left)) < 0.05f
        && std::fabs(dot(c.forward,c.up)) < 0.05f
        && std::fabs(dot(c.left,c.up)) < 0.05f;
}
inline Result project(const Camera& c, const Point& point, float& u, float& v) {
    if (!valid(c) || !finite(point)) return Result::invalid;
    const Point delta{point.x-c.position.x,point.y-c.position.y,point.z-c.position.z};
    const float depth = dot(delta,c.forward);
    if (depth <= 0.01f) return Result::behind;
    // Match client perspective builder 0x5C3CC0, including its diagonal-FOV convention.
    const float vertical = std::tan(c.fov / (2*std::sqrt(1+c.aspect*c.aspect)));
    u = 0.5f - dot(delta,c.left)/(2*depth*vertical*c.aspect);
    v = 0.5f + dot(delta,c.up)/(2*depth*vertical);
    if (!std::isfinite(u) || !std::isfinite(v)) return Result::invalid;
    return u >= 0 && u <= 1 && v >= 0 && v <= 1 ? Result::visible : Result::offscreen;
}
}
