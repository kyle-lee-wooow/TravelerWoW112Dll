#include "../TravelerWoW112Dll/highlight_projection.h"
#include <cassert>
#include <iostream>

int main() {
    using namespace HighlightProjection;
    Camera camera{{0,0,3},{1,0,0},{0,1,0},{0,0,1},1.57f,16.0f/9.0f};
    float u=0,v=0;
    for (float distance : {44.0f,113.0f,129.0f,250.0f}) {
        assert(project(camera,{distance,0,3},u,v)==Result::visible);
        assert(std::fabs(u-.5f)<.00001f && std::fabs(v-.5f)<.00001f);
    }
    assert(project(camera,{-100,0,3},u,v)==Result::behind);
    assert(project(camera,{100,10000,3},u,v)==Result::offscreen);
    assert(project(camera,{100,10,3},u,v)==Result::visible && u<.5f);
    assert(project(camera,{100,-10,3},u,v)==Result::visible && u>.5f);
    assert(project(camera,{100,0,13},u,v)==Result::visible && v>.5f);
    camera.position={10,20,30}; camera.forward={0,1,0}; camera.left={-1,0,0};
    assert(project(camera,{10,149,30},u,v)==Result::visible);
    assert(std::fabs(u-.5f)<.00001f);
    camera.forward={0,0,1}; camera.up={0,-1,0};
    assert(project(camera,{10,20,159},u,v)==Result::visible);
    camera.aspect=1; camera.fov=2.221441469f;
    assert(project(camera,{10,-30,130},u,v)==Result::visible);
    assert(std::fabs(v-.75f)<.00001f);
    camera.forward={0,0,0};
    assert(project(camera,{10,20,100},u,v)==Result::invalid);
    std::cout << "Highlight projection checks passed\n";
}
