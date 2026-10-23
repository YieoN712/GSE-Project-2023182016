#include "stdafx.h"
#include "Town.h"
#include "Renderer.h"
#include "OpenWorld.h"
#include "TownLayoutData.h"
#include <iterator>
#include <map>

Vec3 Town::Rotate(Vec3 p, float yaw)
{
    float c = std::cos(yaw), s = std::sin(yaw);
    return Vec3(p.x * c + p.z * s, p.y, -p.x * s + p.z * c);
}

Vec3 Town::Local(const House& h, Vec3 point)
{
    return Rotate(point - h.center, -h.yaw);
}

bool Town::BuildingBlocked(const House& h, Vec3 point, float margin)
{
    Vec3 d = point - h.center;
    float bound = (h.size.x + h.size.z) * .6f + margin;
    if (std::abs(d.x) > bound || std::abs(d.z) > bound)
        return false;
    d = Local(h, point);
    return std::abs(d.x) < h.size.x * .5f + margin && std::abs(d.z) < h.size.z * .5f + margin;
}

const House& Town::Landmark(size_t index)
{
    return CityBuildings()[index];
}

Vec3 Town::Door(const House& h)
{
    return h.center + Rotate(Vec3(0, 0, h.size.z * .5f + .1f), h.yaw);
}

Vec3 Town::Approach(const House& h)
{
    return h.center + Rotate(Vec3(0, 0, h.size.z * .5f + 1.4f), h.yaw);
}

Vec3 Town::Arrival()
{
    return Approach(Landmark(0));
}

Vec3 Town::RiaStop()
{
    return Vec3(-8, 0, -4);
}

Vec3 Town::HerbGarden()
{
    return Vec3(-112, 0, -95);
}

Vec3 Town::LampSite(int index)
{
    return index == 0 ? Vec3(-12.4f, 0, 12.4f) : Vec3(12.4f, 0, -12.4f);
}

Vec3 Town::Stall(int index)
{
    return Vec3(-20.0f - (index % 2) * 5, 0, -24.0f - (index / 2) * 5);
}

Vec3 Town::StallApproach(int index)
{
    return Stall(index) + Vec3(0, 0, 1.3f);
}

bool Town::InTown(Vec3 p)
{
    return std::abs(p.x) < Half && std::abs(p.z) < Half;
}

bool Town::WallBlocked(Vec3 p)
{
    if (std::abs(std::abs(p.x) - Wall) < 2.5f || std::abs(std::abs(p.z) - Wall) < 2.5f)
        for (int side : {-1, 1})
            for (float offset : {-10.5f, 10.5f})
                for (Vec3 center : {Vec3(offset, 0, side * Wall), Vec3(side * Wall, 0, offset)})
                    if (Length(p - center) < 2.32f)
                        return true;
    return (std::abs(std::abs(p.x) - Wall) < 1 && std::abs(p.z) < Wall + 1 && std::abs(p.z) > 9) ||
           (std::abs(std::abs(p.z) - Wall) < 1 && std::abs(p.x) < Wall + 1 && std::abs(p.x) > 9);
}

const std::vector<Town::Road>& Town::Roads()
{
    static const auto roads = []
    {
        auto result = CityStreets();
        for (size_t i = 0; i < result.size(); ++i)
        {
            auto& r = result[i];
            r.surface = CityRoadMeshes()[i];
            r.right = Rotate(Vec3(1, 0, 0), r.yaw);
            r.forward = Rotate(Vec3(0, 0, 1), r.yaw);
        }
        return result;
    }();
    return roads;
}

namespace
{
    float RoadEdge(Vec3 p, const Town::Road& road)
    {
        Vec3 d = p - road.center;
        float x = std::abs(Dot(d, road.right)) - road.size.x * .5f;
        float z = std::abs(Dot(d, road.forward)) - road.size.z * .5f;
        return Length(Vec3((std::max)(x, 0.0f), 0, (std::max)(z, 0.0f))) +
               (std::min)((std::max)(x, z), 0.0f);
    }

    // Clip road polygons against the actual canal and bridge approaches, regardless of yaw.
    std::vector<Vec3> Clip(const std::vector<Vec3>& polygon, int axis, float value, bool greater)
    {
        std::vector<Vec3> out;
        if (polygon.empty())
            return out;
        auto coordinate = [&](Vec3 p)
        {
            return axis == 0 ? p.x : p.z;
        };
        Vec3 previous = polygon.back();
        float a = coordinate(previous) - value;
        for (Vec3 current : polygon)
        {
            float b = coordinate(current) - value;
            bool insideA = greater ? a >= 0 : a <= 0, insideB = greater ? b >= 0 : b <= 0;
            if (insideA != insideB)
                out.push_back(previous + (current - previous) * (a / (a - b)));
            if (insideB)
                out.push_back(current);
            previous = current;
            a = b;
        }
        return out;
    }

    void Polygon(Renderer& r, const std::vector<Vec3>& polygon, Color color)
    {
        for (size_t i = 1; i + 1 < polygon.size(); ++i)
            r.Patch(polygon[0], polygon[i + 1], polygon[i], polygon[i], color);
    }
}

float Town::RoadDistance(Vec3 p)
{
    float distance = Length(Vec3(p.x, 0, p.z)) - Plaza;
    for (const auto& road : Roads())
        distance = (std::min)(distance, RoadEdge(p, road));
    return (std::min)(distance, OpenWorld::BridgeDistance(p));
}

bool Town::IsPaved(Vec3 p)
{
    if (Length(Vec3(p.x, 0, p.z)) < Plaza)
        return true;
    for (const auto& road : Roads())
        if (!road.dirt && RoadEdge(p, road) < 0)
            return true;
    return false;
}

std::vector<House> Town::Buildings()
{
    return CityBuildings();
}

std::vector<Vec3> Town::Trees(const std::vector<House>& buildings)
{
    std::vector<Vec3> result;
    auto add = [&](Vec3 p)
    {
        if (OpenWorld::IsWater(p) || RoadDistance(p) < 1.9f)
            return;
        for (const auto& h : buildings)
            if (BuildingBlocked(h, p, 2))
                return;
        for (int i = 0; i < 6; ++i)
            if (Length(p - Stall(i)) < 3.2f)
                return;
        for (const auto& lamp : StreetLamps())
            if (Length(p - lamp.position) < 2.2f)
                return;
        result.push_back(p);
    };
    // Street trees follow the authored curb, and never create a radial pattern.
    for (const auto& road : Roads())
    {
        float spacing = road.dirt ? 24.0f : 18.0f;
        for (float station = -road.size.z * .5f + spacing; station < road.size.z * .5f - 3;
            station += spacing)
            for (float side : {-1.0f, 1.0f})
            {
                Vec3 p = road.center + road.forward * station +
                         road.right * (side * (road.size.x * .5f + 3.2f));
                p.y = 0;
                bool duplicate = false;
                for (Vec3 other : result)
                    if (Length(p - other) < 3)
                    {
                        duplicate = true;
                        break;
                    }
                if (!duplicate)
                    add(p);
            }
    }
    return result;
}

void Town::DrawGround(Renderer& r)
{
    r.SetSurface(Surface::Grass);
    r.Box(Vec3(0, -.08f, 0), Vec3(Half * 2, .16f, Half * 2), Color(.27f, .32f, .22f));
    for (size_t roadIndex = 0; roadIndex < Roads().size(); ++roadIndex)
    {
        const auto& road = Roads()[roadIndex];
        ActorScope actor(r, "road_" + std::to_string(roadIndex), road.center);
        if (!r.Visible(road.center, Length(road.size) * .5f))
            continue;
        if (r.BeginModel("city_road_miter1_" + std::to_string(roadIndex), Vec3()))
        {
            r.SetSurface(road.dirt ? Surface::Dirt : Surface::Cobble);
            Color color = road.dirt ? Color(.40f, .33f, .23f) : Color(.57f, .54f, .46f);
            for (size_t i = 0; i + 2 < road.surface.size(); i += 3)
                r.Face(road.surface[i], road.surface[i + 1], road.surface[i + 2], color);
            r.EndModel();
        }
    }
    r.SetSurface(Surface::Cobble);
    if (r.Visible(Vec3(), Plaza))
        r.Disc(Vec3(0, .065f, 0), Plaza, Color(.57f, .54f, .46f));
    Vec3 garden = HerbGarden();
    if (r.Visible(garden, 6))
    {
        r.SetSurface(Surface::Dirt);
        r.Box(garden + Vec3(0, .014f, 0), Vec3(9, .025f, 7), Color(.29f, .25f, .18f));
    }
}

const std::vector<Town::StreetLamp>& Town::StreetLamps()
{
    return CityStreetLamps();
}

bool Town::LampBlocked(Vec3 point)
{
    static const auto cells = []
    {
        std::map<std::pair<int, int>, std::vector<Vec3>> result;
        for (const auto& lamp : StreetLamps())
            for (int z = int(std::floor((lamp.position.z - .5f) / 4));
                z <= int(std::floor((lamp.position.z + .5f) / 4));
                ++z)
                for (int x = int(std::floor((lamp.position.x - .5f) / 4));
                    x <= int(std::floor((lamp.position.x + .5f) / 4));
                    ++x)
                    result[{x, z}].push_back(lamp.position);
        return result;
    }();
    auto cell = cells.find({int(std::floor(point.x / 4)), int(std::floor(point.z / 4))});
    if (cell != cells.end())
        for (Vec3 p : cell->second)
            if (Length(Vec3(point.x - p.x, 0, point.z - p.z)) < .5f)
                return true;
    return false;
}

void Town::DrawStreetLamps(Renderer& r, bool westRepaired, bool eastRepaired)
{
    for (size_t i = 0; i < StreetLamps().size(); ++i)
    {
        const auto& lamp = StreetLamps()[i];
        Vec3 p = lamp.position;
        ActorScope actor(r, "lamp_" + std::to_string(i), p);
        if (!r.Visible(p + Vec3(0, 1.7f, 0), 3))
            continue;
        bool lit = lamp.repair < 0 || (lamp.repair == 0 ? westRepaired : eastRepaired);
        std::string key =
            std::string(lamp.ornate ? "lamp_ornate_" : "lamp_iron_") + (lit ? "lit" : "dark");
        if (r.BeginModel(key, p))
        {
            Color iron(.14f, .19f, .20f), brass(.65f, .47f, .24f);
            r.SetSurface(Surface::Metal);
            r.Cylinder(Vec3(), Vec3(0, .16f, 0), .22f, iron);
            r.Cylinder(Vec3(0, .16f, 0), Vec3(0, .55f, 0), .12f, iron);
            r.Cylinder(Vec3(0, .55f, 0), Vec3(0, 2.7f, 0), .065f, iron);
            if (lamp.ornate)
            {
                r.Torus(Vec3(0, .22f, 0), Vec3(0, 1, 0), .17f, .035f, brass);
                r.Torus(Vec3(0, 2.25f, 0), Vec3(0, 1, 0), .24f, .035f, brass);
                for (int side : {-1, 1})
                {
                    r.Torus(Vec3(side * .20f, 2.16f, 0), Vec3(0, 0, 1), .20f, .035f, iron);
                    r.Cylinder(Vec3(side * .13f, .42f, 0),
                        Vec3(side * .08f, 1.55f, 0),
                        .025f,
                        brass);
                }
            }
            Vec3 light(0, 2.7f, 0);
            r.Ellipsoid(light,
                Vec3(.21f, .32f, .21f),
                lit ? Color(1, .73f, .39f) : Color(.23f, .29f, .30f),
                lit ? .8f : 0);
            for (int rib = 0; rib < 4; ++rib)
            {
                float a = rib * 1.570796327f;
                Vec3 offset(std::cos(a) * .22f, 0, std::sin(a) * .22f);
                r.Cylinder(light + offset - Vec3(0, .28f, 0),
                    light + offset + Vec3(0, .28f, 0),
                    .022f,
                    lamp.ornate ? brass : iron);
            }
            r.Torus(light + Vec3(0, .27f, 0), Vec3(0, 1, 0), .24f, .035f, brass);
            r.Torus(light - Vec3(0, .27f, 0), Vec3(0, 1, 0), .23f, .035f, brass);
            r.Cone(light + Vec3(0, .29f, 0), .34f, .24f, iron, 12);
            if (lamp.ornate)
                r.Ellipsoid(Vec3(0, 3.30f, 0), Vec3(.07f, .12f, .07f), brass);
            r.EndModel();
        }
        if (lamp.repair >= 0)
            r.Ring(p + Vec3(0, .09f, 0),
                .80f,
                .045f,
                lit ? Color(.42f, .84f, .78f) : Color(.92f, .71f, .39f),
                .7f);
    }
}

void Town::DrawFountain(Renderer& r)
{
    if (!r.Visible(Vec3(0, 3, 0), 8) || !r.BeginModel("city_fountain_grand", Vec3()))
        return;
    Color stone(.76f, .73f, .63f), trim(.57f, .56f, .49f), bronze(.50f, .40f, .23f);
    r.SetSurface(Surface::Stone);
    r.Cylinder(Vec3(0, .06f, 0), Vec3(0, .24f, 0), FountainRadius, trim);
    r.Cylinder(Vec3(0, .24f, 0), Vec3(0, .46f, 0), 4.95f, stone);
    r.Torus(Vec3(0, .64f, 0), Vec3(0, 1, 0), 4.65f, .22f, stone);
    r.Torus(Vec3(0, .42f, 0), Vec3(0, 1, 0), 4.90f, .07f, bronze);
    r.Cylinder(Vec3(0, .45f, 0), Vec3(0, 1.05f, 0), 1.05f, trim);
    r.Cylinder(Vec3(0, 1.05f, 0), Vec3(0, 3.0f, 0), .56f, stone);
    for (int i = 0; i < 8; ++i)
    {
        float a = i * .785398163f;
        Vec3 d(std::cos(a), 0, std::sin(a));
        r.Cylinder(d * .56f + Vec3(0, 1.08f, 0), d * .56f + Vec3(0, 2.95f, 0), .10f, stone);
        r.Ellipsoid(d * .85f + Vec3(0, 1.18f, 0), Vec3(.25f, .20f, .25f), bronze);
    }
    r.Ellipsoid(Vec3(0, 3.02f, 0), Vec3(2.15f, .30f, 2.15f), stone);
    r.Torus(Vec3(0, 3.25f, 0), Vec3(0, 1, 0), 2.1f, .14f, stone);
    r.Cylinder(Vec3(0, 3.2f, 0), Vec3(0, 4.5f, 0), .32f, stone);
    r.Ellipsoid(Vec3(0, 4.49f, 0), Vec3(1.13f, .20f, 1.13f), stone);
    r.Torus(Vec3(0, 4.65f, 0), Vec3(0, 1, 0), 1.1f, .10f, bronze);
    r.SetSurface(Surface::Metal);
    r.Cylinder(Vec3(0, 4.6f, 0), Vec3(0, 5.1f, 0), .14f, bronze);
    r.Torus(Vec3(0, 5.40f, 0), Vec3(0, 0, 1), .50f, .055f, bronze);
    r.Torus(Vec3(0, 5.40f, 0), Vec3(1, 0, 0), .50f, .055f, bronze);
    r.Ellipsoid(Vec3(0, 5.40f, 0), Vec3(.23f, .23f, .23f), Color(.34f, .47f, .43f));
    r.SetSurface(Surface::Water);
    r.Disc(Vec3(0, .60f, 0), 4.42f, Color(.23f, .46f, .48f));
    r.Disc(Vec3(0, 3.22f, 0), 1.95f, Color(.29f, .52f, .53f));
    r.Disc(Vec3(0, 4.62f, 0), 1.00f, Color(.33f, .55f, .56f));
    r.SetSurface(Surface::FountainWater);
    for (int tier = 0; tier < 2; ++tier)
        for (int jet = 0; jet < 8; ++jet)
        {
            float angle = jet * .785398163f + tier * .39269908f;
            Vec3 direction(std::cos(angle), 0, std::sin(angle));
            for (int step = 0; step < 8; ++step)
            {
                auto point = [&](int i)
                {
                    float t = i / 8.0f;
                    float start = tier == 0 ? 2.08f : 1.05f;
                    float spread = tier == 0 ? 1.65f : .70f;
                    float height = tier == 0 ? 3.22f : 4.62f;
                    float drop = tier == 0 ? 2.62f : 1.40f;
                    return direction * (start + t * spread) +
                           Vec3(0, height + .6f * t - (drop + .6f) * t * t, 0);
                };
                r.Cylinder(point(step), point(step + 1), .035f, Color(.60f, .80f, .81f));
            }
        }
    r.EndModel();
}

void Town::DrawWalls(Renderer& r)
{
    Color stone(.43f, .45f, .41f);
    r.SetSurface(Surface::Stone);
    for (int side = -1; side <= 1; side += 2)
        for (int i = -148; i <= 148; i += 4)
        {
            if (std::abs(i) < 9)
                continue;
            Vec3 a(float(i), 2.5f, side * Wall), b(side * Wall, 2.5f, float(i));
            for (Vec3 p : {a, b})
            {
                ActorScope segment(r, "wall_" + std::to_string(p.x) + "_" + std::to_string(p.z), p);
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
            for (float offset : {-10.5f, 10.5f})
            {
                Vec3 p = axis == 0 ? Vec3(offset, 0, side * Wall) : Vec3(side * Wall, 0, offset);
                ActorScope tower(r,
                    "gate_tower_" + std::to_string(axis) + "_" + std::to_string(side) + "_" +
                        std::to_string(offset),
                    p);
                r.Cylinder(p, p + Vec3(0, 7, 0), 2, stone);
                r.Cone(p + Vec3(0, 7, 0), 2.4f, 2.4f, Color(.25f, .30f, .32f), 8);
            }
            Vec3 p = axis == 0 ? Vec3(0, 6.5f, side * Wall) : Vec3(side * Wall, 6.5f, 0);
            r.Box(p, axis == 0 ? Vec3(20, 1.4f, 2) : Vec3(2, 1.4f, 20), stone);
        }
}

void Town::DrawHall(Renderer& r, const House& h, float alpha)
{
    Color stone(.63f, .60f, .51f, alpha), slate(.25f, .30f, .34f, alpha),
        gold(.65f, .49f, .24f, alpha);
    r.SetSurface(Surface::Stone);
    for (float x : {-6.0f, -2.0f, 2.0f, 6.0f})
        r.Cylinder(h.center + Vec3(x, .2f, 6.5f), h.center + Vec3(x, 8.5f, 6.5f), .37f, stone);
    r.Box(h.center + Vec3(0, 8.7f, 6.5f), Vec3(17, .8f, 2.2f), stone);
    Vec3 tower = h.center + Vec3(0, 0, 0);
    r.Box(tower + Vec3(0, 12, 0), Vec3(5, 8, 5), stone);
    r.SetSurface(Surface::Slate);
    r.Roof(tower + Vec3(0, 16, 0), 6, 6, 4, slate);
    r.SetSurface(Surface::Metal);
    r.Torus(tower + Vec3(0, 14, 2.55f), Vec3(0, 0, 1), 1.2f, .10f, gold);
    r.Box(tower + Vec3(0, 14.4f, 2.65f), Vec3(.08f, .8f, .06f), gold);
    r.Box(tower + Vec3(.3f, 14, 2.65f), Vec3(.6f, .08f, .06f), gold);
    r.SetSurface(Surface::Cloth);
    for (float x : {-5.0f, 5.0f})
        r.Box(h.center + Vec3(x, 6, 6.65f), Vec3(1.3f, 3.4f, .07f), Color(.27f, .39f, .46f, alpha));
}
