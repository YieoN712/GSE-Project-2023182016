#include "stdafx.h"
#include "Game.h"
#include "Renderer.h"
#include <algorithm>

namespace
{
    std::vector<Vec3> RoundedLoop(const std::vector<Vec3>& corners)
    {
        std::vector<Vec3> result;
        for (size_t i = 0; i < corners.size(); ++i)
        {
            Vec3 p = corners[i], before = corners[(i + corners.size() - 1) % corners.size()],
                 after = corners[(i + 1) % corners.size()];
            float radius =
                (std::min)(3.0f, (std::min)(Length(p - before), Length(after - p)) * .22f);
            Vec3 a = p + Normalize(before - p) * radius, b = p + Normalize(after - p) * radius;
            for (int step = 0; step <= 10; ++step)
            {
                float t = step / 10.0f;
                result.push_back(a * ((1 - t) * (1 - t)) + p * (2 * t * (1 - t)) + b * (t * t));
            }
        }
        return result;
    }

    bool VehicleSurface(Vec3 p)
    {
        float radius = Length(Vec3(p.x, 0, p.z));
        if (radius < Town::Plaza + .001f && radius > Town::FountainRadius + .45f)
            return true;
        const auto& roads = Town::Roads();
        // The first twelve authored streets are boulevards/collectors. Market paving is not a road.
        for (size_t i = 0; i < 12; ++i)
        {
            const auto& road = roads[i];
            if (road.dirt || road.size.x < 8)
                continue;
            if (Length(p - road.center) > Length(road.size) * .5f + 4)
                continue;
            for (size_t j = 0; j + 2 < road.surface.size(); j += 3)
            {
                float a = Cross(road.surface[j + 1] - road.surface[j], p - road.surface[j]).y;
                float b =
                    Cross(road.surface[j + 2] - road.surface[j + 1], p - road.surface[j + 1]).y;
                float c = Cross(road.surface[j] - road.surface[j + 2], p - road.surface[j + 2]).y;
                if ((a >= -.0001f && b >= -.0001f && c >= -.0001f) ||
                    (a <= .0001f && b <= .0001f && c <= .0001f))
                    return true;
            }
        }
        return false;
    }
}

bool Game::WalkableStreet(Vec3 p) const
{
    // Door thresholds and the herb plot are short final approaches to public streets.
    return Town::RoadDistance(p) <= .15f ||
           (std::abs(p.x + 112) < 4.5f && std::abs(p.z + 95) < 3.5f);
}

void Game::InitializeTraffic()
{
    const std::vector<Vec3> routes[] = {{Vec3(-81.5f, 0, -61.5f),
                                            Vec3(-2.5f, 0, -61.5f),
                                            Vec3(-2.5f, 0, -20),
                                            Vec3(-8.5f, 0, -8.5f),
                                            Vec3(-20, 0, 2.5f),
                                            Vec3(-38, 0, 5.5f),
                                            Vec3(-81.5f, 0, 5.5f)},
        {Vec3(-81.5f, 0, 10.5f),
            Vec3(-38, 0, 10.5f),
            Vec3(-20, 0, 7),
            Vec3(-12.5f, 0, 4),
            Vec3(-9, 0, 10),
            Vec3(-2.5f, 0, 20),
            Vec3(-2.5f, 0, 73.5f),
            Vec3(-81.5f, 0, 73.5f)},
        {Vec3(22.2f, 0, 2.5f),
            Vec3(22.2f, 0, 33.5f),
            Vec3(2.5f, 0, 33.5f),
            Vec3(2.5f, 0, 20),
            Vec3(8.5f, 0, 8.5f),
            Vec3(20, 0, 2.5f)}};
    for (size_t i = 0; i < vehicles.size(); ++i)
    {
        auto& car = vehicles[i];
        const size_t routeIndex = i / BoulevardCars;
        const size_t count = routeIndex == 2 ? vehicles.size() - 2 * BoulevardCars : BoulevardCars;
        car.route = RoundedLoop(routes[routeIndex]);
        car.next = 0;
        float length = 0;
        for (size_t j = 0; j < car.route.size(); ++j)
            length += Length(car.route[(j + 1) % car.route.size()] - car.route[j]);

        // Space cars by distance, including long straight sections between sampled bends.
        const float start = length * (float(i % BoulevardCars) / float(count) + state.hour / 24);
        bool placed = false;
        for (float offset = 0; offset < length; offset += 2)
        {
            float remaining = std::fmod(start + offset, length);
            size_t segment = 0;
            while (segment + 1 < car.route.size())
            {
                float distance = Length(car.route[segment + 1] - car.route[segment]);
                if (remaining < distance)
                    break;
                remaining -= distance;
                ++segment;
            }
            size_t next = (segment + 1) % car.route.size();
            Vec3 direction = Normalize(car.route[next] - car.route[segment]);
            Vec3 candidate = car.route[segment] + direction * remaining;
            if (Length(candidate - state.player) < 8 ||
                (state.villageEntered && Length(candidate - state.riaPosition) < 5))
                continue;
            bool occupied = false;
            for (const auto& resident : villagers)
                if (!resident.inside && Length(candidate - resident.position) < 5)
                    occupied = true;
            for (size_t previous = 0; previous < i; ++previous)
                if (!vehicles[previous].route.empty() &&
                    Length(candidate - vehicles[previous].position) < 10)
                    occupied = true;
            if (occupied)
                continue;
            car.position = candidate;
            car.direction = direction;
            car.next = next;
            placed = true;
            break;
        }
        if (!placed)
            car.route.clear();
        car.speed = car.clearTime = 0;
    }
}

bool Game::VehicleBlocked(Vec3 p, float margin) const
{
    for (const auto& car : vehicles)
    {
        if (car.route.empty() || !scene.IsEnabled(car.actor))
            continue;
        Vec3 d = p - car.position, side(car.direction.z, 0, -car.direction.x);
        if (std::abs(Dot(d, side)) < 1.1f + margin &&
            std::abs(Dot(d, car.direction)) < 2.15f + margin)
            return true;
    }
    return false;
}

void Game::UpdateVehicle(size_t index, float dt)
{
    if (state.inWorkshop || paused || journal || !dialogue.empty() || shop >= 0 ||
        repairTarget >= 0)
        return;
    auto& car = vehicles[index];
    if (car.route.empty())
        return;
    Vec3 forward = car.direction, side(forward.z, 0, -forward.x);
    float gap = 100;
    auto pedestrian = [&](Vec3 position, Vec3 velocity)
    {
        for (float forecast : {0.0f, .65f})
        {
            Vec3 d = position + velocity * forecast - car.position;
            float along = Dot(d, forward);
            if (along > -.2f && std::abs(Dot(d, side)) < 1.9f)
                gap = (std::min)(gap, along - 2.8f);
        }
    };
    pedestrian(state.player, moving ? facing * (running ? 6.0f : 3.5f) : Vec3());
    for (size_t i = 0; i < villagers.size(); ++i)
    {
        const auto& resident = villagers[i];
        const Vec3 position = i == 0 ? state.riaPosition : resident.position;
        if (resident.inside || Length(position - car.position) > 16)
            continue;
        auto* actor = scene.Find(entityScene, "npc_" + std::to_string(i));
        if (actor && scene.IsEnabled(actor->Id()))
            pedestrian(position,
                resident.moving ? resident.direction * (1.6f * NpcSpeedScale) : Vec3());
    }
    for (size_t i = 0; i < vehicles.size(); ++i)
    {
        const auto& other = vehicles[i];
        if (i == index || other.route.empty() || !scene.IsEnabled(other.actor))
            continue;
        Vec3 d = other.position - car.position;
        float along = Dot(d, forward);
        if (along > 0 && std::abs(Dot(d, side)) < 2.5f)
            gap = (std::min)(gap, along - 4.8f);
        if (i < index)
        {
            d = other.position + other.direction * other.speed - car.position;
            along = Dot(d, forward);
            if (along > 0 && along < 10 && std::abs(Dot(d, side)) < 2.5f)
                gap = (std::min)(gap, along - 4.8f);
        }
    }
    float limit = index / BoulevardCars == 2 ? 2.8f : 3.6f;
    float target =
        gap < 1.0f ? 0 : (std::min)(limit, std::sqrt((std::max)(0.0f, (gap - 1) * 7.6f)));
    if (target > .1f)
        car.clearTime += dt;
    else
        car.clearTime = 0;
    if (car.speed < .1f && car.clearTime < .45f)
        target = 0;
    float acceleration = target > car.speed ? 1.4f : 3.8f;
    float nextSpeed = car.speed + Clamp(target - car.speed, -acceleration * dt, acceleration * dt);
    float travel = (car.speed + nextSpeed) * .5f * dt;
    if (travel <= 0)
        return;
    Vec3 proposed = car.position;
    size_t next = car.next;
    while (travel > 0)
    {
        float distance = Length(car.route[next] - proposed);
        if (distance <= travel + .00001f)
        {
            proposed = car.route[next];
            travel = (std::max)(0.0f, travel - distance);
            next = (next + 1) % car.route.size();
        }
        else
        {
            proposed = proposed + Normalize(car.route[next] - proposed) * travel;
            travel = 0;
        }
    }
    Vec3 direction = Normalize(car.route[next] - proposed);
    if (Length(direction) < .5f)
        direction = forward;
    Vec3 right(direction.z, 0, -direction.x);
    bool clear = true;
    for (float x : {-1.05f, 0.0f, 1.05f})
        for (float z : {-2.05f, 0.0f, 2.05f})
        {
            Vec3 p = proposed + right * x + direction * z;
            if (!VehicleSurface(p) || !CanStand(p, false, false))
                clear = false;
        }
    auto overlaps = [&](Vec3 p)
    {
        Vec3 d = p - proposed;
        return std::abs(Dot(d, right)) < 1.55f && std::abs(Dot(d, direction)) < 2.6f;
    };
    if (overlaps(state.player))
        clear = false;
    for (size_t i = 0; i < villagers.size(); ++i)
    {
        if (villagers[i].inside || !overlaps(i == 0 ? state.riaPosition : villagers[i].position))
            continue;
        auto* actor = scene.Find(entityScene, "npc_" + std::to_string(i));
        if (actor && scene.IsEnabled(actor->Id()))
            clear = false;
    }
    for (size_t i = 0; i < vehicles.size(); ++i)
        if (i != index && !vehicles[i].route.empty() && scene.IsEnabled(vehicles[i].actor))
        {
            const auto& other = vehicles[i];
            Vec3 otherSide(other.direction.z, 0, -other.direction.x);
            // Separating axes for the two oriented vehicle footprints, with a small safety margin.
            bool separated = false;
            for (Vec3 axis : {right, direction, otherSide, other.direction})
            {
                float own =
                    std::abs(Dot(right, axis)) * 1.15f + std::abs(Dot(direction, axis)) * 2.2f;
                float theirs = std::abs(Dot(otherSide, axis)) * 1.15f +
                               std::abs(Dot(other.direction, axis)) * 2.2f;
                if (std::abs(Dot(other.position - proposed, axis)) > own + theirs + .15f)
                    separated = true;
            }
            if (!separated)
                clear = false;
        }
    if (clear)
    {
        car.position = proposed;
        car.next = next;
        car.direction = direction;
        car.speed = nextSpeed;
    }
    else
    {
        car.speed = 0;
        car.clearTime = 0;
    }
}

void Game::DrawTraffic(Renderer& r)
{
    for (size_t i = 0; i < vehicles.size(); ++i)
    {
        const auto& car = vehicles[i];
        if (car.route.empty())
            continue;
        ActorScope actor(r, "entity/car_" + std::to_string(i), car.position);
        Town::DrawVehicle(r, car.position, std::atan2(car.direction.x, car.direction.z));
    }
}

void Game::MoveResident(Villager& v, size_t index, Vec3 target, float speed, float dt)
{
    while (v.pathStop + 1 < v.path.size() && VehicleBlocked(target, .5f))
        target = v.path[++v.pathStop];
    Vec3 direction = Normalize(target - v.position);
    Vec3 p = v.position +
             direction * (std::min)(Length(target - v.position), speed * NpcSpeedScale * dt);
    if (VehicleBlocked(p))
    {
        // A yielding car must not pin a pedestrian who was walking toward its nose.
        // Step around it on the same paving; keep the static A* graph independent of traffic.
        Vec3 side(direction.z, 0, -direction.x);
        int preference = index % 2 ? 1 : -1;
        for (int sign : {preference, -preference})
        {
            Vec3 candidate = v.position + Normalize(side * float(sign) + direction * .15f) *
                                              (speed * NpcSpeedScale * dt);
            if (WalkableStreet(candidate) && CanStand(candidate, false) &&
                Length(candidate - state.player) > .65f)
            {
                p = candidate;
                break;
            }
        }
    }
    if (WalkableStreet(p) && CanStand(p, false) && Length(p - state.player) > .65f)
    {
        const float distance = Length(Vec3(p.x - v.position.x, 0, p.z - v.position.z));
        v.direction = Normalize(p - v.position);
        v.moving = distance > .00001f;
        v.position = p;
        v.stride = std::fmod(v.stride + distance * NpcWalkRadiansPerUnit, 6.28318531f);
    }
}
