#pragma once
#include "Math3D.h"
class Renderer;
enum class CharacterRole
{
    Resident,
    Ria,
    Keeper,
    Herbalist,
    Guard,
    Player,
    Merchant,
    Banker
};

namespace Characters
{
    void Draw(Renderer& renderer,
        Vec3 position,
        Color coat,
        float phase,
        float motion,
        float time,
        CharacterRole role,
        Vec3 facing,
        int activity = 0);
}
