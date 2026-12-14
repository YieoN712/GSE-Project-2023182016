#pragma once
#include "Math3D.h"
#include <cstdint>
#include <set>
#include <map>

struct RpgStats
{
    int level, maxHealth, attack, defense, nextExperience;
};

struct RpgState
{
    int experience = 0, health = 100, parts = 0;
    bool chapterAccepted = false, relayFixed = false, chapterReported = false;
    unsigned int records = 0;
    float freeRoamSeconds = 0;
    bool clientWaiting = false, echoNoticed = false, erosionPackSeen = false, packReported = false;
    uint32_t seed = 2023182016u;
    std::set<int> defeated, collected;
    std::map<int, Vec3> drops;
    std::map<int, float> respawn;
};

namespace Rpg
{
    enum class Temperament
    {
        Neutral,
        Friendly,
        Eroded,
        Predatory
    };
    constexpr int Population = 48;
    float RespawnDelay(int id);
    constexpr float ClientDelay = 30.0f;
    Temperament AnimalTemperament(int id);
    Vec3 LegacyEnemySpawn(int id);
    Vec3 PackCenter();
    Vec3 DarkTrailPoint(float progress);
    bool ReservedStorySpace(Vec3 point, float radius);
    RpgStats Stats(int experience);
    void AddExperience(RpgState& state, int amount);
    uint32_t NewSeed();
    Vec3 Record(int index);
    Vec3 Relay();
    Vec3 EnemySpawn(int id);
    int EnemyHealth(int id);
    int EnemyExperience(int id);
    bool Valid(const RpgState& state);
}

struct EnemyRuntime
{
    Vec3 position, direction = Vec3(0, 0, -1);
    bool provoked = false, moving = false;
    bool running = false, hunting = false;
    float fear = 0, stride = 0;
    int health = 0;
    float cooldown = 0, windup = 0, hitFlash = 0;
};
