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

Vec3 Rpg::EnemySpawn(int id)
{
    float z = -(Town::Wall + 10) - (id / 2) * 16.0f;
    if (id / 2 == 2)
        z -= 5; // Keep the relay interaction and repair area clear.
    return Vec3(std::sin((z + Town::Wall + 1) * .035f) * 7 + (id % 2 ? 1.2f : -1.2f), 0, z);
}

int Rpg::EnemyHealth(int id)
{
    return id % 2 ? 58 : 44;
}

int Rpg::EnemyExperience(int id)
{
    return id % 2 ? 40 : 30;
}

bool Rpg::Valid(const RpgState& state)
{
    if (state.experience < 0 || state.experience > 1000000 || state.health < 1 ||
        state.health > Stats(state.experience).maxHealth || state.parts < 0 || state.parts > 9999 ||
        state.seed == 0 || state.records > 3 ||
        (state.chapterReported && (!state.chapterAccepted || !state.relayFixed)))
        return false;

    for (int id : state.defeated)
    {
        auto drop = state.drops.find(id);
        if (id < 0 || id >= 8 || drop == state.drops.end())
            return false;
        Vec3 p = drop->second;
        if (!std::isfinite(p.x) || !std::isfinite(p.z) || p.y != 0 ||
            Length(p - EnemySpawn(id)) > 14)
            return false;
    }
    if (state.drops.size() != state.defeated.size())
        return false;

    for (int id : state.collected)
        if (state.defeated.count(id) == 0)
            return false;

    return true;
}
