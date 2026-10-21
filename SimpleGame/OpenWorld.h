#pragma once
#include "Math3D.h"
#include <map>
#include <vector>
#include <utility>

class Renderer;

struct ForestObject
{
    Vec3 position;
    float size, radius;
    int kind;
};

class OpenWorld
{
public:
    void Update(const Vec3& player);
    void Draw(Renderer& renderer, const Vec3& player, float time) const;
    bool CanStand(const Vec3& position) const;
    static bool IsWater(const Vec3& position);
    static float StreamX(float z);
    static float StreamWidth(float z);
    static float BridgeDistance(Vec3 p);
    static float TrailDistance(const Vec3& position);
    static bool NearestClearing(const Vec3& position, std::pair<int, int>& id, Vec3& center);

    size_t LoadedChunks() const
    {
        return chunks.size();
    }

private:
    int lastX = 100000, lastZ = 100000;
    static bool ObjectAt(int x, int z, ForestObject& object);
    std::map<std::pair<int, int>, std::vector<ForestObject>> chunks;
};
