#pragma once
#include "Math3D.h"
#include <vector>
class Renderer;

struct House
{
    Vec3 center, size;
    Color walls, roof;
    const wchar_t* name;
    float yaw = 0;
    int street = -1, backPeer = -1;
};

namespace Town
{
    enum class District
    {
        Civic,
        Commercial,
        Affluent,
        Working,
        Rural
    };
    District DistrictAt(Vec3 point);
    void DrawArchitecture(Renderer& r, const House& house, size_t index);
    void DrawOutskirts(Renderer& r);
    bool ReservedScenery(Vec3 point);
    bool SceneryBlocked(Vec3 point);
    void DrawVehicle(Renderer& r, Vec3 position, float yaw);

    struct StreetLamp
    {
        Vec3 position;
        bool ornate;
        int repair;
    };

    const std::vector<StreetLamp>& StreetLamps();
    bool LampBlocked(Vec3 point);
    void DrawStreetLamps(Renderer& r, bool westRepaired, bool eastRepaired);

    struct Road
    {
        Vec3 center, size;
        bool dirt;
        float yaw = 0;
        Vec3 right, forward;
        std::vector<Vec3> surface;
    };

    constexpr float Half = 146, Wall = 148, Plaza = 18, FountainRadius = 5.2f;
    Vec3 Rotate(Vec3 p, float yaw);
    Vec3 Local(const House& house, Vec3 point);
    bool BuildingBlocked(const House& house, Vec3 point, float margin = .32f);
    const House& Landmark(size_t index);
    Vec3 Door(const House& house);
    Vec3 Approach(const House& house);
    Vec3 Arrival();
    Vec3 LampSite(int index);
    Vec3 Stall(int index);
    Vec3 StallApproach(int index);
    Vec3 RiaStop();
    Vec3 HerbGarden();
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
    void DrawFountain(Renderer& r);
}
