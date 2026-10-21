#pragma once
#include "Math3D.h"
#include <vector>
class Renderer;

struct House
{
    Vec3 center, size;
    Color walls, roof;
    const wchar_t* name;
};

namespace Town
{
    struct Road
    {
        Vec3 center, size;
        bool dirt;
    };

    constexpr float Half = 73, Wall = 74;
    bool InTown(Vec3 p);
    bool WallBlocked(Vec3 p);
    float RoadDistance(Vec3 p);
    bool IsPaved(Vec3 p);
    const std::vector<Road>& Roads();
    std::vector<House> Buildings();
    std::vector<Vec3> Trees(const std::vector<House>& buildings);
    void DrawGround(Renderer& r);
    void DrawWalls(Renderer& r);
    void DrawHall(Renderer& r, const House& hall, float alpha);
}
