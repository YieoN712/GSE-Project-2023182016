#pragma once

#include "Math3D.h"
#include "Characters.h"
#include "OpenWorld.h"
#include "Town.h"
#include "NpcBehavior.h"
#include "RepairMinigame.h"
#include "Rpg.h"
#include <array>
#include <set>
#include <string>
#include <vector>
#include <functional>
#include "SceneGraph.h"
#include <queue>
#include <future>

class Renderer;

struct Villager
{
    Vec3 home, position;
    Color coat;
    const wchar_t* name;
    const wchar_t* greeting;
    float phase;
    bool walks;
    bool interactive = false, moving = false;
    CharacterRole role = CharacterRole::Resident;
    Vec3 goal, direction = Vec3(0, 0, 1);
    float stride = 0, pause = 0, animationMotion = 0;
    float blockedSeconds = 0;
    std::vector<Vec3> routine, path;
    size_t routineStop = 0, pathStop = 0;
    int activity = 0;
    int alignment = 4;
    bool takesShortcuts = false;
    NpcBehavior::Plan behavior;
    bool behaviorReady = false, inside = false;
};

struct TutorialState
{
    Vec3 player = Vec3(.2f, 3.2f, 1.1f);
    bool inWorkshop = true, introductionDone = false;

    // 0 movement, 1 toolbox, 2 workbench, 3 visitor entering, 4 briefing, 5 explore.
    int tutorialStage = 0;

    bool villageEntered = false;
    bool accepted = false, completed = false;
    bool lamps[2] = {false, false};
    bool clue = false;

    int riaPhase = 0, riaWaypoint = 0; // inside / travelling / waiting
    Vec3 riaPosition = Town::Arrival();

    std::set<std::pair<int, int>> forestDiscoveries;

    float hour = 5.5f;
    int coins = 100, bread = 0, herbs = 0;
    RpgState rpg;
};

class Game
{
public:
    Game();

    SceneGraph& Scene()
    {
        return scene;
    }

    void PrepareAssets(Renderer& renderer, const std::function<void()>& refresh);
    void Update(float dt);
    void Draw(Renderer& renderer);
    void KeyDown(unsigned char key);
    void KeyUp(unsigned char key);
    void SpecialKey(int key);
    void SpecialKeyUp(int key);
    void ClearInput();
    bool RepairViewOpen() const;
    void RepairMouseButton(bool down, Vec3 point);
    void RepairMouseMove(Vec3 point);
    void Zoom(int direction);
    void SaveManually();

private:
    static constexpr float NpcSpeedScale = 1.2f;
    // One left-right cycle covers about 1.3 world units.
    static constexpr float NpcWalkRadiansPerUnit = 4.8f;
    void PublishMonitorSnapshot(float dt);
    float monitorCountdown = 0;
    std::future<void> monitorWrite;
    void UpdateSimulation(float dt);
    void InitializeScene();
    void UpdatePlayer(float dt);
    void UpdateVillager(size_t index, float dt);
    void UpdateEnemy(int id, float dt);
    SceneGraph scene;
    ActorId outdoorScene = 0, indoorScene = 0, hudScene = 0;
    ActorId entityScene = 0, repairScene = 0;
    std::array<ActorId, Rpg::Population> enemyActors = {};
    bool plannedPath = false;
    void StartStreetWalk(Villager& resident, size_t index);
    bool CanStand(const Vec3& p, bool workshop, bool traffic = true) const;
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
    void BuildRoutine(Villager& resident, size_t index);
    bool FindPath(Vec3 from, Vec3 to, std::vector<Vec3>& path, size_t owner);

    void InitializeTraffic();
    void UpdateVehicle(size_t index, float dt);
    void DrawTraffic(Renderer& renderer);
    bool VehicleBlocked(Vec3 point, float margin = .32f) const;
    bool WalkableStreet(Vec3 point) const;
    void MoveResident(Villager& resident, size_t index, Vec3 target, float speed, float dt);
    void UpdateStoryClient(float dt);
    void UpdateForestStory(float dt);
    void DrawForestStory(Renderer& renderer);
    bool DiscoverErosionPack();
    std::wstring StoryObjective() const;
    void DrawStoryClient(Renderer& renderer);
    Vec3 StoryClientPosition() const;
    float storyClientArrival = 0, storySaveRetry = 0;

    struct VehicleRuntime
    {
        std::vector<Vec3> route;
        Vec3 position, direction = Vec3(0, 0, 1);
        size_t next = 0;
        float speed = 0, clearTime = 0;
        ActorId actor = 0;
    };

    static constexpr size_t BoulevardCars = 6;
    std::array<VehicleRuntime, BoulevardCars * 2 + 3> vehicles;

    struct NavigationNode
    {
        int id, priority;

        bool operator<(const NavigationNode& other) const
        {
            return priority > other.priority;
        }
    };

    int navigationOwner = -1;
    bool navigationPending = false;
    Vec3 navigationFrom, navigationTo;
    std::priority_queue<NavigationNode> navigationOpen;
    std::vector<int> navigationCost, navigationParent;
    void ResetProgress();
    void Buy(int item);
    void OpenShop(int shop);
    bool ShopOpen(int shop) const;
    void StartRepair(int target);
    void FinishRepair();
    void DrawRepairBench(Renderer& renderer);
    void DrawFieldRepair(Renderer& renderer);
    void DrawRepairHud(Renderer& renderer);
    void DrawDialogueHud(Renderer& renderer);
    Vec3 RotateRepairPart(Vec3 point) const;

    void ResetCombat();
    void UpdateCombat(float dt);
    void Attack();
    void UseItem(int item);
    bool InteractRpg(int id);
    void DrawRpg(Renderer& renderer);
    void DrawRpgHud(Renderer& renderer);
    std::array<EnemyRuntime, Rpg::Population> enemies;
    float attackCooldown = 0, attackFlash = 0, hurtCooldown = 0;

    TutorialState state;
    std::vector<House> houses;
    std::vector<ActorId> houseActors, treeActors;
    std::map<std::pair<int, int>, std::vector<size_t>> buildingCells;
    std::map<std::pair<int, int>, std::vector<size_t>> treeCells;
    std::map<std::pair<int, int>, bool> minimapRoads;
    std::vector<Villager> villagers;
    std::vector<Vec3> trees;
    mutable std::vector<signed char> navigationLinks;
    std::vector<signed char> navigationDiagonals, navigationPenalty;
    OpenWorld world;

    struct Footstep
    {
        Vec3 position, velocity;
        float life, seed;
    };

    std::vector<Footstep> footsteps;
    float footstepDistance = 0, riaStride = 0;
    bool riaMoving = false;

    Vec3 camera, facing = Vec3(0, 0, -1);
    bool keys[256] = {};

    bool journal = false, paused = false;
    float time = 0, walkCycle = 0, toastTime = 0;
    float zoom = 10.0f, targetZoom = 10.0f;
    float saveNoticeTime = 0;
    bool saveNoticeError = false;
    std::wstring saveNotice;

    float walkedDistance = 0, clientArrivalTime = 0;
    bool moving = false;
    bool running = false;
    float animationMotion = 0;
    RepairMinigame repair;
    int repairTarget = -1;
    bool repairTiming = false, repairDragging = false, repairMarkerVisible = false;
    float repairValve = 0;
    float repairYaw = 0, repairPitch = 0;
    Vec3 repairMarker, repairPointer;

    bool diagnostics = false;
    float resetConfirmTime = 0;
    int shop = -1;
    unsigned int footstepIndex = 0;

    std::vector<std::wstring> dialoguePages;
    size_t dialoguePage = 0;
    bool acceptQuestAfterDialogue = false;
    std::wstring speaker, dialogue, toast, savePath;
};
