#pragma once
#include "Math3D.h"
#include <cstddef>

class Renderer;
enum class CharacterRole;

namespace CharacterKit
{
    void Load();
    bool Draw(Renderer& renderer,
        CharacterRole role,
        std::size_t variant,
        Vec3 position,
        Vec3 facing,
        float phase,
        float motion,
        float time,
        int activity);
}
