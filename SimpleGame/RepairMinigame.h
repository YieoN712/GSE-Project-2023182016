#pragma once

// Shared repair rules. The game owns interaction targets, UI and committed world changes.
class RepairMinigame
{
public:
    void Start();
    void Update(float dt);
    bool Press();
    bool Press(float position);
    void LockContact();
    float Cursor() const;
    float Target() const;
    float HalfWidth() const;
    int Contacts() const;
    bool Complete() const;
    bool Missed() const;

private:
    float phase = 0;
    float missTime = 0;
    int contacts = 0;
};
