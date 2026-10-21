#include "stdafx.h"
#include "Town.h"
#include "Renderer.h"
#include "OpenWorld.h"

bool Town::InTown(Vec3 p)
{
    return std::abs(p.x) < Half && std::abs(p.z) < Half;
}

bool Town::WallBlocked(Vec3 p)
{
    // Four open gates. River culverts carry water, but do not provide a walk-through shortcut.
    if (std::abs(std::abs(p.x) - Wall) < 2.5f || std::abs(std::abs(p.z) - Wall) < 2.5f)
        for (int side = -1; side <= 1; side += 2)
            for (float offset : {-8.5f, 8.5f})
                for (Vec3 center : {Vec3(offset, 0, side * Wall), Vec3(side * Wall, 0, offset)})
                    if (Length(p - center) < 2.32f)
                        return true;
    return (std::abs(std::abs(p.x) - Wall) < 1.0f && std::abs(p.z) < Wall + 1 &&
               std::abs(p.z) > 7) ||
           (std::abs(std::abs(p.z) - Wall) < 1.0f && std::abs(p.x) < Wall + 1 && std::abs(p.x) > 7);
}

const std::vector<Town::Road>& Town::Roads()
{
    static const std::vector<Road> roads = []
    {
        std::vector<Road> result;
        auto add = [&](Vec3 p, Vec3 size, bool dirt = false)
        {
            result.push_back({p, size, dirt});
        };
        add(Vec3(0, .035f, 24), Vec3(5, .03f, 100));
        add(Vec3(0, .035f, -59), Vec3(5, .03f, 30));
        for (float x : {-18.0f, 18.0f})
            add(Vec3(x, .036f, -31), Vec3(4, .03f, 34));
        add(Vec3(0, .038f, -46), Vec3(40, .03f, 4));
        add(Vec3(0, .039f, 0), Vec3(148, .03f, 5));
        for (float a : {-42.0f, -30.0f, -18.0f, -6.0f, 6.0f, 18.0f, 30.0f, 42.0f})
        {
            add(Vec3(a, .034f, 0), Vec3(2.7f, .03f, 88));
            if (a != -30)
                add(Vec3(0, .038f, a), Vec3(88, .03f, 2.7f));
        }
        add(Vec3(16, .045f, 12), Vec3(17, .03f, 12));
        add(Vec3(-22, .044f, 11), Vec3(10, .03f, 6));
        for (float x : {-58.0f, 62.0f})
            add(Vec3(x, .018f, 0), Vec3(2.4f, .025f, 130), true);
        for (float z : {-60.0f, 60.0f})
            add(Vec3(0, .02f, z), Vec3(130, .025f, 2.4f), true);
        return result;
    }();
    return roads;
}

float Town::RoadDistance(Vec3 p)
{
    // Signed distance to the actual road edge, including the square and all dirt lanes.
    float distance = Length(Vec3(p.x, 0, p.z)) - 11;
    for (const auto& road : Roads())
    {
        float x = std::abs(p.x - road.center.x) - road.size.x * .5f,
              z = std::abs(p.z - road.center.z) - road.size.z * .5f;
        float outside = Length(Vec3((std::max)(x, 0.0f), 0, (std::max)(z, 0.0f)));
        distance = (std::min)(distance, outside + (std::min)((std::max)(x, z), 0.0f));
    }
    return (std::min)(distance, OpenWorld::BridgeDistance(p));
}

bool Town::IsPaved(Vec3 p)
{
    if (Length(Vec3(p.x, 0, p.z)) < 11)
        return true;
    for (const auto& road : Roads())
        if (!road.dirt && std::abs(p.x - road.center.x) < road.size.x * .5f &&
            std::abs(p.z - road.center.z) < road.size.z * .5f)
            return true;
    return false;
}

std::vector<House> Town::Buildings()
{
    std::vector<House> b = {{Vec3(-14, 0, 5),
                                Vec3(6, 3, 5),
                                Color(.49f, .42f, .32f),
                                Color(.27f, .34f, .33f),
                                L"정비소"},
        {Vec3(0, 0, -32),
            Vec3(20, 10, 12),
            Color(.63f, .60f, .50f),
            Color(.24f, .30f, .34f),
            L"시청"},
        {Vec3(-24, 0, -14),
            Vec3(10, 6.8f, 8),
            Color(.58f, .56f, .48f),
            Color(.30f, .29f, .28f),
            L"은행"},
        {Vec3(-23, 0, 6),
            Vec3(7, 4.8f, 5),
            Color(.51f, .53f, .40f),
            Color(.28f, .34f, .27f),
            L"약초 상점"},
        {Vec3(22, 0, 2),
            Vec3(8, 5.5f, 6),
            Color(.59f, .48f, .36f),
            Color(.42f, .28f, .23f),
            L"제과점"},
        {Vec3(55, 0, 6),
            Vec3(6, 4.2f, 5),
            Color(.48f, .44f, .35f),
            Color(.25f, .29f, .31f),
            L"물레방앗간"},
        {Vec3(-14, 0, -58),
            Vec3(7, 4, 6),
            Color(.44f, .46f, .42f),
            Color(.29f, .31f, .32f),
            L"경비 초소"},
        {Vec3(-36, 0, 28),
            Vec3(8, 5.5f, 7),
            Color(.50f, .46f, .38f),
            Color(.30f, .32f, .34f),
            L"주택"},
        {Vec3(-24, 0, 30),
            Vec3(7, 5, 6),
            Color(.53f, .46f, .37f),
            Color(.28f, .30f, .32f),
            L"주택"}};
    for (int iz = -3; iz <= 3; ++iz)
        for (int ix = -3; ix <= 3; ++ix)
        {
            float x = ix * 12.0f, z = iz * 12.0f;
            if (ix == 0 || (std::abs(x) < 20 && std::abs(z) < 18))
                continue;
            if (x > 8 && x < 28 && z > 6 && z < 20)
                continue; // Market court.
            int variant = (ix + iz + 12) % 4;
            Vec3 size(7.5f + (variant % 2) * 1.0f, 5.4f + variant * .65f, 7);
            bool occupied = false;
            for (const auto& h : b)
                if (std::abs(x - h.center.x) < (size.x + h.size.x) * .5f + 1.5f &&
                    std::abs(z - h.center.z) < (size.z + h.size.z) * .5f + 1.5f)
                    occupied = true;
            if (!occupied)
                b.push_back({Vec3(x, 0, z),
                    size,
                    Color(.49f + variant * .025f, .46f, .37f + variant * .015f),
                    Color(.27f + variant * .025f, .30f, .30f),
                    iz < 0 ? L"상점가" : L"시가지 주택"});
        }
    const Vec3 outer[] = {Vec3(-54, 0, -45),
        Vec3(-52, 0, -20),
        Vec3(-56, 0, 12),
        Vec3(-48, 0, 48),
        Vec3(-26, 0, 56),
        Vec3(15, 0, 56),
        Vec3(34, 0, 52),
        Vec3(62, 0, -40),
        Vec3(62, 0, 28),
        Vec3(57, 0, 54),
        Vec3(-52, 0, 62)};
    for (size_t i = 0; i < sizeof(outer) / sizeof(outer[0]); ++i)
        b.push_back({outer[i],
            Vec3(6 + (i % 2), 3.3f + (i % 3) * .5f, 5),
            Color(.49f, .46f, .36f),
            Color(.30f, .33f, .29f),
            L"외곽 주택"});
    return b;
}

std::vector<Vec3> Town::Trees(const std::vector<House>& buildings)
{
    std::vector<Vec3> result;
    auto add = [&](Vec3 p)
    {
        if (OpenWorld::IsWater(p) || RoadDistance(p) < 1.7f)
            return;
        for (const auto& h : buildings)
            if (std::abs(p.x - h.center.x) < h.size.x * .5f + 2 &&
                std::abs(p.z - h.center.z) < h.size.z * .5f + 2)
                return;
        result.push_back(p);
    };
    for (float x : {-46.0f, 42.0f})
        for (int z = -48; z <= 48; z += 12)
            add(Vec3(x, 0, float(z)));
    for (int x = -36; x <= 36; x += 12)
    {
        add(Vec3(float(x), 0, 46));
        add(Vec3(float(x), 0, -48));
    }
    for (int z = 0; z < 3; ++z)
        for (int x = 0; x < 3; ++x)
            add(Vec3(-62 + x * 5.0f, 0, 28 + z * 5.0f));
    for (int i = 0; i < 20; ++i)
    {
        float a = i * 6.2831853f / 20;
        add(Vec3(std::cos(a) * 65, 0, std::sin(a) * 65));
    }
    return result;
}

void Town::DrawGround(Renderer& r)
{
    r.SetSurface(Surface::Grass);
    r.Box(Vec3(0, -.08f, 0), Vec3(Half * 2, .16f, Half * 2), Color(.27f, .32f, .22f));
    // Cut a conservative channel envelope out of every crossing road. Bridge planks alone span it.
    for (const auto& road : Roads())
    {
        if (!r.Visible(road.center, Length(road.size) * .5f))
            continue;
        r.SetSurface(road.dirt ? Surface::Dirt : Surface::Cobble);
        Color color = road.dirt ? Color(.35f, .30f, .21f) : Color(.43f, .42f, .36f);
        float left = road.center.x - road.size.x * .5f, right = road.center.x + road.size.x * .5f;
        float bottom = road.center.z - road.size.z * .5f, top = road.center.z + road.size.z * .5f;
        if (right < 42 || left > 55)
        {
            r.Box(road.center, road.size, color);
            continue;
        }
        for (float z = bottom; z < top; z += 2)
        {
            float end = (std::min)(z + 2, top), cutLeft = 1000, cutRight = -1000;
            for (int i = 0; i <= 4; ++i)
            {
                float sample = z + (end - z) * i / 4;
                cutLeft = (std::min)(cutLeft,
                    OpenWorld::StreamX(sample) - OpenWorld::StreamWidth(sample) - .65f);
                cutRight = (std::max)(cutRight,
                    OpenWorld::StreamX(sample) + OpenWorld::StreamWidth(sample) + .65f);
            }
            for (float bridge : {-60.0f, -30.0f, 0.0f, 30.0f, 60.0f})
                if (z <= bridge + 1.8f && end >= bridge - 1.8f)
                {
                    cutLeft = (std::min)(cutLeft, OpenWorld::StreamX(bridge) - 4.25f);
                    cutRight = (std::max)(cutRight, OpenWorld::StreamX(bridge) + 4.25f);
                }
            auto strip = [&](float a, float b)
            {
                if (b > a)
                    r.Box(Vec3((a + b) * .5f, road.center.y, (z + end) * .5f),
                        Vec3(b - a, road.size.y, end - z),
                        color);
            };
            strip(left, (std::min)(right, cutLeft));
            strip((std::max)(left, cutRight), right);
        }
    }
    r.SetSurface(Surface::Cobble);
    r.Disc(Vec3(0, .065f, 0), 11, Color(.43f, .42f, .36f));
    r.SetSurface(Surface::Dirt);
    if (r.Visible(Vec3(-62, 0, -52), 6))
    {
        r.Box(Vec3(-62, .014f, -52), Vec3(9, .025f, 7), Color(.29f, .25f, .18f));
        r.SetSurface(Surface::GrassBlade);
        for (int z = 0; z < 3; ++z)
            for (int x = 0; x < 4; ++x)
                r.GrassTuft(Vec3(-65 + x * 2.0f, .025f, -54 + z * 2.0f),
                    .45f,
                    Color(.34f, .43f, .24f),
                    float(x + z) * 2.4f);
    }
}

void Town::DrawWalls(Renderer& r)
{
    Color stone(.43f, .45f, .41f);
    r.SetSurface(Surface::Stone);
    for (int side = -1; side <= 1; side += 2)
        for (int i = -72; i <= 72; i += 4)
        {
            if (std::abs(i) < 9)
                continue;
            Vec3 a(float(i), 2.5f, side * Wall), b(side * Wall, 2.5f, float(i));
            for (Vec3 p : {a, b})
            {
                if (!r.Visible(p, 5))
                    continue;
                r.Box(p,
                    Vec3(p.x == side * Wall ? 1.4f : 4.1f, 5, p.x == side * Wall ? 4.1f : 1.4f),
                    stone);
                r.Box(p + Vec3(0, 2.9f, 0), Vec3(1.6f, .8f, 1.6f), stone);
            }
        }
    for (int side = -1; side <= 1; side += 2)
        for (int axis = 0; axis < 2; ++axis)
        {
            for (float offset : {-8.5f, 8.5f})
            {
                Vec3 p = axis == 0 ? Vec3(offset, 0, side * Wall) : Vec3(side * Wall, 0, offset);
                r.Cylinder(p, p + Vec3(0, 7, 0), 2, stone);
                r.Cone(p + Vec3(0, 7, 0), 2.4f, 2.4f, Color(.25f, .30f, .32f), 8);
            }
            Vec3 p = axis == 0 ? Vec3(0, 6.5f, side * Wall) : Vec3(side * Wall, 6.5f, 0);
            r.Box(p, axis == 0 ? Vec3(16, 1.4f, 2) : Vec3(2, 1.4f, 16), stone);
        }
}

void Town::DrawHall(Renderer& r, const House& h, float alpha)
{
    Color stone(.63f, .60f, .51f, alpha), slate(.25f, .30f, .34f, alpha),
        gold(.65f, .49f, .24f, alpha);
    r.SetSurface(Surface::Stone);
    for (float x : {-8.0f, -4.0f, 4.0f, 8.0f})
        r.Cylinder(h.center + Vec3(x, .2f, 6.5f), h.center + Vec3(x, 8.5f, 6.5f), .37f, stone);
    r.Box(h.center + Vec3(0, 8.7f, 6.5f), Vec3(21, .8f, 2.2f), stone);
    Vec3 tower = h.center + Vec3(0, 0, 0);
    r.Box(tower + Vec3(0, 12, 0), Vec3(5, 8, 5), stone);
    r.SetSurface(Surface::Slate);
    r.Roof(tower + Vec3(0, 16, 0), 6, 6, 4, slate);
    r.SetSurface(Surface::Metal);
    r.Torus(tower + Vec3(0, 14, 2.55f), Vec3(0, 0, 1), 1.2f, .10f, gold);
    r.Box(tower + Vec3(0, 14.4f, 2.65f), Vec3(.08f, .8f, .06f), gold);
    r.Box(tower + Vec3(.3f, 14, 2.65f), Vec3(.6f, .08f, .06f), gold);
    r.SetSurface(Surface::Cloth);
    for (float x : {-6.0f, 6.0f})
        r.Box(h.center + Vec3(x, 6, 6.65f), Vec3(1.3f, 3.4f, .07f), Color(.27f, .39f, .46f, alpha));
}
