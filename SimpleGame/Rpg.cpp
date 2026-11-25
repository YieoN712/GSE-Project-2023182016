#include "stdafx.h"
#include "Rpg.h"
#include "Town.h"
#include <chrono>
#include <random>

RpgStats Rpg::Stats(int experience)
{
    int level = 1;
    while (level < 20 && experience >= 40 * level * (level + 1))
        ++level;

    return {level,
        100 + (level - 1) * 20,
        14 + (level - 1) * 4,
        2 + (level - 1) * 2,
        level < 20 ? 40 * level * (level + 1) : 0};
}

void Rpg::AddExperience(RpgState& state, int amount)
{
    int oldMaximum = Stats(state.experience).maxHealth;
    state.experience = (std::min)(1000000, state.experience + (std::max)(0, amount));
    int maximum = Stats(state.experience).maxHealth;
    state.health = (std::min)(maximum, state.health + maximum - oldMaximum);
}

uint32_t Rpg::NewSeed()
{
    std::random_device random;
    uint32_t seed =
        random() ^ uint32_t(std::chrono::steady_clock::now().time_since_epoch().count());
    return seed == 0 ? 1u : seed;
}

Vec3 Rpg::Record(int index)
{
    float z = -(Town::Wall + (index == 0 ? 14.0f : 28.0f));
    return Vec3(std::sin((z + Town::Wall + 1) * .035f) * 7, 0, z);
}

Vec3 Rpg::Relay()
{
    return Vec3(-8, 0, -(Town::Wall + 42));
}

Vec3 Rpg::LegacyEnemySpawn(int id)
{
    float z = -(Town::Wall + 10) - (id / 2) * 16.0f;
    if (id / 2 == 2)
        z -= 5; // Keep the relay interaction and repair area clear.
    return Vec3(std::sin((z + Town::Wall + 1) * .035f) * 7 + (id % 2 ? 1.2f : -1.2f), 0, z);
}

Rpg::Temperament Rpg::AnimalTemperament(int id)
{
    if (id >= 4)
        return Temperament::Eroded;
    if (id == 2)
        return Temperament::Predatory;
    return id % 2 ? Temperament::Friendly : Temperament::Neutral;
}

Vec3 Rpg::PackCenter()
{
    return Vec3(-9, 0, -(Town::Wall + 77));
}

Vec3 Rpg::DarkTrailPoint(float progress)
{
    float t = Clamp(progress, 0, 1);
    Vec3 p = Relay() + (PackCenter() - Relay()) * t;
    p.x -= std::sin(t * 3.141592654f) * 4;
    return p;
}

bool Rpg::ReservedStorySpace(Vec3 point, float radius)
{
    for (int id = 0; id < 4; ++id)
        if (Length(point - EnemySpawn(id)) < 4 + radius)
            return true;
    if (Length(point - PackCenter()) < 12 + radius)
        return true;
    for (int i = 0; i < 12; ++i)
    {
        Vec3 a = DarkTrailPoint(i / 12.0f), b = DarkTrailPoint((i + 1) / 12.0f);
        Vec3 delta = b - a;
        float t = Clamp(Dot(point - a, delta) / Dot(delta, delta), 0, 1);
        if (Length(point - (a + delta * t)) < 3 + radius)
            return true;
    }
    return false;
}

Vec3 Rpg::EnemySpawn(int id)
{
    if (id < 4)
    {
        Vec3 p = LegacyEnemySpawn(id);
        p.x += id % 2 ? 2.2f : -2.2f;
        return p;
    }
    static const Vec3 offsets[] = {Vec3(-3, 0, 5),
        Vec3(3.5f, 0, 2),
        Vec3(-2.5f, 0, -3),
        Vec3(3, 0, -5)};
    return PackCenter() + offsets[id - 4];
}

int Rpg::EnemyHealth(int id)
{
    return id >= 4 ? 58 : id % 2 ? 28 : 44;
}

int Rpg::EnemyExperience(int id)
{
    return id >= 4 ? 40 : 0;
}

bool Rpg::Valid(const RpgState& state)
{
    if (state.experience < 0 || state.experience > 1000000 || state.health < 1 ||
        state.health > Stats(state.experience).maxHealth || state.parts < 0 || state.parts > 9999 ||
        state.seed == 0 || state.records > 3 || !std::isfinite(state.freeRoamSeconds) ||
        state.freeRoamSeconds < 0 || state.freeRoamSeconds > ClientDelay ||
        (state.chapterAccepted && !state.clientWaiting) ||
        (state.clientWaiting && state.freeRoamSeconds < ClientDelay) ||
        (state.echoNoticed && !state.relayFixed) ||
        (state.packReported && (!state.erosionPackSeen || !state.chapterReported)) ||
        (state.chapterReported && (!state.chapterAccepted || !state.relayFixed)))
        return false;

    for (int id : state.defeated)
    {
        auto drop = state.drops.find(id);
        if (id < 0 || id >= 8 || drop == state.drops.end())
            return false;
        Vec3 p = drop->second;
        if (!std::isfinite(p.x) || !std::isfinite(p.z) || p.y != 0 ||
            (Length(p - EnemySpawn(id)) > 16 && Length(p - LegacyEnemySpawn(id)) > 14))
            return false;
    }
    if (state.drops.size() != state.defeated.size())
        return false;

    for (int id : state.collected)
        if (state.defeated.count(id) == 0)
            return false;

    return true;
}
