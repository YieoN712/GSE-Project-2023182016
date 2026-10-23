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
    void SetSeed(unsigned int value);
    void Update(const Vec3& player);
    void Draw(Renderer& renderer, const Vec3& player, float time) const;
    void PrepareAssets(Renderer& renderer) const;
    bool CanStand(const Vec3& position) const;
    static bool IsWater(const Vec3& position);
    static float StreamX(float z);
    static float StreamWidth(float z);
    static const std::vector<float>& BridgeSites();
    static float BridgeHalfWidth(float z);
    static float BridgeDistance(Vec3 p);
    static float TrailDistance(const Vec3& position);
    static bool NearestClearing(const Vec3& position, std::pair<int, int>& id, Vec3& center);

    size_t LoadedChunks() const
    {
        return chunks.size();
    }

private:
    static void DrawObject(Renderer& renderer,
        ForestObject object,
        const Vec3& player,
        int forcedLod = -1);
    int lastX = 100000, lastZ = 100000;
    unsigned int worldSeed = 2023182016u;
    bool ObjectAt(int x, int z, ForestObject& object) const;
    std::map<std::pair<int, int>, std::vector<ForestObject>> chunks;
};
