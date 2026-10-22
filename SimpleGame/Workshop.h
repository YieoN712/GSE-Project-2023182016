#pragma once
#include "Math3D.h"
class Renderer;

namespace Workshop
{
    constexpr float UpperHeight = 3.2f;
    Vec3 Bed();
    float Height(Vec3 p, float previousHeight);
    bool OnStairs(Vec3 p);
    bool UpperBlocked(Vec3 p);
    void DrawStairs(Renderer& renderer);
    void DrawResidence(Renderer& renderer);
}
