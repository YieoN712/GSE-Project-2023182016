#pragma once

#include "Math3D.h"

class Renderer;

namespace Fauna
{
    enum class Species
    {
        Deer,
        Fox,
        Wolf,
        ErodedWolf,
        ErodedDeer,
        ErodedHumanoid,
        Count
    };

    void Load();
    bool Draw(Renderer& renderer,
        Species species,
        Vec3 position,
        float yaw,
        float phase,
        float time,
        bool moving,
        bool running,
        float windup,
        bool hit);
}
