#include "stdafx.h"
#include "RepairMinigame.h"
#include <cmath>

void RepairMinigame::Start()
{
    phase = 0;
    missTime = 0;
    contacts = 0;
}

void RepairMinigame::Update(float dt)
{
    if (!std::isfinite(dt) || dt <= 0 || Complete())
        return;

    phase = std::fmod(phase + dt * .45f, 2.0f);
    missTime = dt < missTime ? missTime - dt : 0;
}

bool RepairMinigame::Press()
{
    if (Complete())
        return false;

    if (std::abs(Cursor() - Target()) > HalfWidth())
    {
        missTime = .5f;
        return false;
    }

    ++contacts;
    missTime = 0;
    return true;
}

float RepairMinigame::Cursor() const
{
    return phase <= 1 ? phase : 2 - phase;
}

float RepairMinigame::Target() const
{
    const float targets[] = {.28f, .72f, .42f};
    return targets[contacts < 3 ? contacts : 2];
}

float RepairMinigame::HalfWidth() const
{
    return .13f;
}

int RepairMinigame::Contacts() const
{
    return contacts;
}

bool RepairMinigame::Complete() const
{
    return contacts >= 3;
}

bool RepairMinigame::Missed() const
{
    return missTime > 0;
}
