#pragma once
#include "Math3D.h"
#include <cstddef>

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
    Banker,
    RelayClient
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
        int activity = 0,
        std::size_t variant = 0);
}
