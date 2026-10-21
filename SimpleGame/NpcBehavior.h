#pragma once
#include "Math3D.h"
#include "Characters.h"

namespace NpcBehavior
{
    enum class Activity
    {
        Wait,
        Teach,
        Repair,
        Gather,
        Sell,
        Patrol,
        Ledger,
        Rest
    };

    struct Plan
    {
        Vec3 destination;
        Activity activity = Activity::Wait;
        bool inside = false;
    };

    Plan Evaluate(CharacterRole role, float hour, bool tutorialFinished, int riaPhase);
    const wchar_t* Label(Activity activity);
}
