#include "stdafx.h"
#include "OpenWorld.h"
#include "Renderer.h"
#include "Town.h"
#include <cstdint>

namespace
{
    uint32_t Seed(int x, int z)
    {
        uint32_t h = uint32_t(x) * 0x8da6b343u ^ uint32_t(z) * 0xd8163841u ^ 0xcb1ab31fu;
        h ^= h >> 16;
        h *= 0x7feb352du;
        h ^= h >> 15;
        h *= 0x846ca68bu;
        return h ^ (h >> 16);
    }

    float Random(uint32_t h)
    {
        return float(h & 65535u) / 65535.0f;
    }

    float Distance(Vec3 a, Vec3 b)
    {
        a.y = b.y = 0;
        return Length(a - b);
    }
}

float OpenWorld::StreamX(float z)
{
    return 48 + 1.6f * std::sin(z * .055f) + .85f * std::sin(z * .17f + 1);
}

float OpenWorld::StreamWidth(float z)
{
    return 2.3f + .45f * std::sin(z * .11f) + .25f * std::sin(z * .037f + 1.3f);
}

float OpenWorld::BridgeDistance(Vec3 p)
{
    float distance = 1000000;
    for (float z : {-60.0f, -30.0f, 0.0f, 30.0f, 60.0f})
    {
        float x = std::abs(p.x - StreamX(z)) - 4.25f, d = std::abs(p.z - z) - 1.8f;
        float outside = Length(Vec3((std::max)(x, 0.0f), 0, (std::max)(d, 0.0f)));
        distance = (std::min)(distance, outside + (std::min)((std::max)(x, d), 0.0f));
    }
    return distance;
}

bool OpenWorld::IsWater(const Vec3& p)
{
    if (p.z < -88 || p.z > 88)
        return false;
    bool bridge = false;
    for (float z : {-60.0f, -30.0f, 0.0f, 30.0f, 60.0f})
        if (std::abs(p.z - z) < 1.35f)
            bridge = true;
    return !bridge && std::abs(p.x - StreamX(p.z)) < StreamWidth(p.z) + .32f;
}

float OpenWorld::TrailDistance(const Vec3& p)
{
    float north = std::abs(p.x - std::sin((p.z + 75) * 0.035f) * 7);
    float west = std::abs(p.x + 86 - std::sin(p.z * 0.03f) * 7);
    float crossing = std::abs(p.z + 94 - std::sin(p.x * 0.045f) * 9);
    float deep = std::abs(p.z + 112 - std::sin(p.x * 0.02f) * 13);
    return (std::min)((std::min)(north, west), (std::min)(crossing, deep));
}

bool OpenWorld::NearestClearing(const Vec3& p, std::pair<int, int>& id, Vec3& center)
{
    int x = int(std::floor(p.x / 72)), z = int(std::floor(p.z / 72));
    center = Vec3(x * 72.0f + 36, 0, z * 72.0f + 36);
    id = {x, z};
    return !(std::abs(center.x) < 78 && std::abs(center.z) < 78) && Distance(p, center) < 4.0f;
}

bool OpenWorld::ObjectAt(int x, int z, ForestObject& o)
{
    uint32_t seed = Seed(x, z);
    if (seed % 100 < 45)
        return false;
    o.position = Vec3(x * 4.0f + Random(seed) * 3.8f, 0, z * 4.0f + Random(seed >> 8) * 3.8f);
    if (std::abs(o.position.x) < 78 && std::abs(o.position.z) < 78)
        return false;
    o.kind = int((seed >> 20) % 10);
    o.size = 1.15f + Random(seed >> 4) * .65f;
    if (o.kind >= 2)
        o.size *= .90f; // Reduce forest trees, not rocks or village trees.
    float width = (1.3f + float(o.kind % 3) * .40f) * o.size;
    o.radius = o.kind >= 2 ? width * 1.7f : o.kind == 0 ? o.size * .75f : .9f;
    bool nearTown = std::abs(o.position.x) < 82 && std::abs(o.position.z) < 82;
    if (Distance(o.position, Vec3(55, 0, 6)) < 6.0f ||
        TrailDistance(o.position) < (2.6f + o.radius) * 1.1f ||
        (nearTown && Town::RoadDistance(o.position) < o.radius + .45f))
        return false;
    if (std::abs(o.position.z) < 90 && std::abs(o.position.x - StreamX(o.position.z)) <
                                           StreamWidth(o.position.z) + o.radius + .55f)
        return false;
    std::pair<int, int> id;
    Vec3 clearing;
    if (NearestClearing(o.position, id, clearing))
        return false;
    return true;
}

void OpenWorld::Update(const Vec3& p)
{
    int cx = int(std::floor(p.x / 24)), cz = int(std::floor(p.z / 24));
    if (cx == lastX && cz == lastZ && !chunks.empty())
        return;
    lastX = cx;
    lastZ = cz;
    for (auto it = chunks.begin(); it != chunks.end();)
    {
        if (std::abs(it->first.first - cx) > 3 || std::abs(it->first.second - cz) > 3)
            it = chunks.erase(it);
        else
            ++it;
    }
    for (int z = cz - 3; z <= cz + 3; ++z)
        for (int x = cx - 3; x <= cx + 3; ++x)
        {
            auto key = std::make_pair(x, z);
            if (chunks.find(key) != chunks.end())
                continue;
            std::vector<ForestObject> objects;
            for (int iz = z * 6; iz < (z + 1) * 6; ++iz)
                for (int ix = x * 6; ix < (x + 1) * 6; ++ix)
                {
                    ForestObject o;
                    if (ObjectAt(ix, iz, o))
                        objects.push_back(o);
                }
            chunks.emplace(key, std::move(objects));
        }
}

bool OpenWorld::CanStand(const Vec3& p) const
{
    if (!std::isfinite(p.x) || !std::isfinite(p.z) || std::abs(p.x) > 1000000 ||
        std::abs(p.z) > 1000000 || IsWater(p))
        return false;
    if (std::abs(p.x) < 76 && std::abs(p.z) < 76)
        return true;
    int x = int(std::floor(p.x / 4)), z = int(std::floor(p.z / 4));
    for (int iz = z - 1; iz <= z + 1; ++iz)
        for (int ix = x - 1; ix <= x + 1; ++ix)
        {
            ForestObject o;
            if (!ObjectAt(ix, iz, o) || o.kind == 1)
                continue;
            float radius = o.kind == 0 ? o.size * 0.7f : 0.45f;
            if (Distance(p, o.position) < radius + 0.32f)
                return false;
        }
    return true;
}

void OpenWorld::Draw(Renderer& r, const Vec3& player, float time) const
{
    int cx = int(std::floor(player.x / 4)), cz = int(std::floor(player.z / 4));
    r.SetSurface(Surface::Grass);
    r.Box(Vec3(cx * 4.0f, -0.18f, cz * 4.0f), Vec3(176, 0.28f, 176), Color(0.25f, 0.30f, 0.20f));
    for (const auto& chunk : chunks)
        for (const auto& o : chunk.second)
        {
            if (!r.Visible(o.position + Vec3(0, 7, 0), 12))
                continue;
            Vec3 p = o.position;
            if (o.kind == 0)
            {
                r.SetSurface(Surface::Stone);
                r.Ellipsoid(p + Vec3(0, 0.35f * o.size, 0),
                    Vec3(0.65f, 0.45f, 0.55f) * o.size,
                    Color(0.34f, 0.37f, 0.32f));
            }
            else if (o.kind == 1)
            {
                r.SetSurface(Surface::Foliage);
                r.Crown(p + Vec3(0, .35f, 0), Vec3(.65f, .4f, .55f), Color(.30f, .34f, .20f));
            }
            else
            {
                Vec3 delta = p - player;
                float height = (5.5f + o.kind * 0.45f) * o.size,
                      width = (1.3f + float(o.kind % 3) * 0.40f) * o.size;
                float alpha = delta.x + delta.z > 0 && delta.x + delta.z < height * 1.7f &&
                                      std::abs(delta.x - delta.z) < width * 2.2f
                                  ? .22f
                                  : 1;
                r.SetSurface(Surface::Bark);
                r.Cylinder(p,
                    p + Vec3(0, height * 0.55f, 0),
                    0.12f * o.size,
                    Color(0.24f, 0.20f, 0.15f, alpha));
                if (Distance(p, player) < 22)
                {
                    r.Cylinder(p + Vec3(0, height * .32f, 0),
                        p + Vec3(width * .55f, height * .54f, .15f),
                        .055f * o.size,
                        Color(.25f, .21f, .15f, alpha));
                    r.Cylinder(p + Vec3(0, height * .38f, 0),
                        p + Vec3(-width * .43f, height * .58f, width * .2f),
                        .05f * o.size,
                        Color(.25f, .21f, .15f, alpha));
                }
                r.SetSurface(Surface::Foliage);
                Color leaf(0.15f + (o.kind % 3) * 0.024f,
                    0.25f + (o.kind % 4) * 0.018f,
                    0.15f + (o.kind % 2) * 0.05f,
                    alpha);
                bool distant = Distance(p, player) > 30;
                if (o.kind % 3 == 0)
                {
                    // Broad crowns, leaning saplings, and layered firs have distinct silhouettes.
                    if (distant)
                        r.Ellipsoid(p + Vec3(.2f, height * .72f, 0),
                            Vec3(width * 1.3f, height * .30f, width),
                            leaf);
                    else
                        r.Crown(p + Vec3(.2f, height * .72f, 0),
                            Vec3(width * 1.3f, height * .30f, width),
                            leaf);
                    if (!distant)
                        r.Crown(p + Vec3(-width * .6f, height * .63f, width * .3f),
                            Vec3(width, height * .23f, width * .9f),
                            leaf);
                }
                else
                {
                    if (distant)
                        r.Cone(p + Vec3(0, height * .22f, 0),
                            width * 1.12f,
                            height * .78f,
                            leaf,
                            10);
                    else
                        r.Crown(p + Vec3(0, height * .61f, 0),
                            Vec3(width * 1.12f, height * .39f, width * 1.12f),
                            leaf,
                            true);
                }
            }
        }
    int lx = int(std::floor(player.x / 72)), lz = int(std::floor(player.z / 72));
    for (int z = lz - 1; z <= lz + 1; ++z)
        for (int x = lx - 1; x <= lx + 1; ++x)
        {
            Vec3 p(x * 72.0f + 36, 0, z * 72.0f + 36);
            if ((std::abs(p.x) < 78 && std::abs(p.z) < 78) || !r.Visible(p, 5))
                continue;
            r.SetSurface(Surface::Dirt);
            r.Disc(p + Vec3(0, 0.01f, 0), 3.7f, Color(0.33f, 0.28f, 0.20f));
            r.SetSurface(Surface::Stone);
            for (int i = 0; i < 8; ++i)
            {
                float a = i * 0.785398f;
                Vec3 stone = p + Vec3(std::cos(a) * 1.2f, .16f, std::sin(a) * 1.2f);
                if (TrailDistance(stone) > 3.3f && Town::RoadDistance(stone) > .5f)
                    r.Box(stone, Vec3(.3f, .28f, .35f), Color(.40f, .41f, .35f));
            }
            r.SetSurface(Surface::Wood);
            if (TrailDistance(p + Vec3(-2, 0, 0)) > 4.4f &&
                Town::RoadDistance(p + Vec3(-2, 0, 0)) > 1.5f)
                r.Cylinder(p + Vec3(-2, .18f, -1),
                    p + Vec3(-2, .18f, 1),
                    .20f,
                    Color(.30f, .23f, .16f));
        }
    // Connected asymmetric river ribbons, with continuously advected surface detail.
    for (int z = -88; z < 88; z += 2)
    {
        float a = float(z), b = a + 2, x = StreamX(a), nextX = StreamX(b), w = StreamWidth(a),
              nextW = StreamWidth(b);
        if (!r.Visible(Vec3(x, 0, a), 5))
            continue;
        r.SetSurface(Surface::Stone);
        r.Patch(Vec3(x - w - .55f, .02f, a),
            Vec3(nextX - nextW - .55f, .02f, b),
            Vec3(nextX + nextW + .55f, .02f, b),
            Vec3(x + w + .55f, .02f, a),
            Color(.28f, .32f, .27f));
        r.SetSurface(Surface::Water);
        r.Patch(Vec3(x - w, .045f, a),
            Vec3(nextX - nextW, .045f, b),
            Vec3(nextX + nextW, .045f, b),
            Vec3(x + w, .045f, a),
            Color(.16f, .31f, .33f));
        if (z % 6 == 0 && BridgeDistance(Vec3(x + w + .35f, 0, a)) > .8f &&
            Town::RoadDistance(Vec3(x + w + .35f, 0, a)) > .8f)
        {
            r.SetSurface(Surface::Stone);
            r.Ellipsoid(Vec3(x + w + .35f, .12f, a),
                Vec3(.28f, .22f, .42f),
                Color(.39f, .42f, .35f));
        }
    }
    for (float z : {-60.0f, -30.0f, 0.0f, 30.0f, 60.0f})
    {
        float x = StreamX(z);
        if (!r.Visible(Vec3(x, 0, z), 6))
            continue;
        r.SetSurface(Surface::Wood);
        for (int i = -8; i <= 8; ++i)
            r.Box(Vec3(x + i * .5f, .0625f, z), Vec3(.46f, .035f, 3.5f), Color(.35f, .27f, .18f));
        for (int side = -1; side <= 1; side += 2)
        {
            r.Cylinder(Vec3(x - 4, .85f, z + side * 1.7f),
                Vec3(x + 4, .85f, z + side * 1.7f),
                .05f,
                Color(.28f, .22f, .15f));
            for (int i = -4; i <= 4; i += 2)
                r.Cylinder(Vec3(x + i, 0, z + side * 1.7f),
                    Vec3(x + i, .9f, z + side * 1.7f),
                    .06f,
                    Color(.28f, .22f, .15f));
        }
    }
    r.SetSurface(Surface::Plain);
}
