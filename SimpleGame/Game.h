#pragma once

#include "Math3D.h"
#include <string>
#include <vector>

class Renderer;

struct House
{
    Vec3 center, size;
    Color walls, roof;
    const wchar_t* name;
};

struct Villager
{
    Vec3 home, position;
    Color coat;
    const wchar_t* name;
    const wchar_t* greeting;
    float phase;
    bool walks;
};

struct TutorialState
{
    Vec3 player = Vec3(-3.3f, 0, 1.1f);
    bool inWorkshop = true, introductionDone = false;
    // 0 movement, 1 toolbox, 2 workbench, 3 visitor entering, 4 briefing, 5 explore.
    int tutorialStage = 0;
    bool villageEntered = false;
    bool accepted = false, completed = false;
    bool lamps[2] = { false, false };
    bool clue = false;
};

class Game
{
public:
    Game();
    void Update(float dt);
    void Draw(Renderer& renderer);
    void KeyDown(unsigned char key);
    void KeyUp(unsigned char key);
    void SpecialKey(int key);
    void ClearInput();
    void Zoom(int direction);
    void SaveManually();

private:
    bool CanStand(const Vec3& p, bool workshop) const;
    int NearestInteraction() const;
    Vec3 InteractionPosition(int id) const;
    std::wstring InteractionName(int id) const;
    void Interact();
    bool Store(const TutorialState& candidate);
    bool Load(bool announce);
    bool Commit(const TutorialState& candidate);
    void Say(const std::wstring& speaker, const std::wstring& message);
    void AdvanceDialogue();
    Vec3 ClientPosition() const;
    std::wstring TutorialObjective() const;
    void DrawWorld(Renderer& renderer);
    void DrawWorkshop(Renderer& renderer);
    void DrawHud(Renderer& renderer);

    TutorialState state;
    std::vector<House> houses;
    std::vector<Villager> villagers;
    std::vector<Vec3> trees;
    Vec3 camera, facing = Vec3(0,0,-1);
    bool keys[256] = {};
    bool journal = false, paused = false;
    float time = 0, walkCycle = 0, zoom = 11.5f, toastTime = 0;
    float walkedDistance = 0, clientArrivalTime = 0;
    bool moving = false;
    std::vector<std::wstring> dialoguePages;
    size_t dialoguePage = 0;
    bool acceptQuestAfterDialogue = false;
    std::wstring speaker, dialogue, toast, savePath;
};
