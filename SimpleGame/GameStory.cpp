#include "stdafx.h"
#include "Game.h"
#include "Renderer.h"
#include <algorithm>

namespace
{
    const Vec3 StoryDoor(6.0f, 0, 2.4f);
}

Vec3 Game::StoryClientPosition() const
{
    const Vec3 waiting(1.8f, 0, .7f);
    return StoryDoor + (waiting - StoryDoor) * Clamp(storyClientArrival, 0, 1);
}

std::wstring Game::StoryObjective() const
{
    const auto& story = state.rpg;
    if (!story.chapterAccepted)
        return story.clientWaiting ? L"새로운 의뢰인이 기다리고 있습니다."
                                   : L"잠시 마을을 자유롭게 둘러보세요.";
    if (!story.relayFixed)
        return L"숲길의 고장 난 급수 중계기 수리";
    if (!story.erosionPackSeen)
        return L"수리는 끝났다 · 어두운 기운을 따라 숲 안쪽 살펴보기";
    if (!story.packReported)
        return L"심하게 침식된 동물 무리 발견 · 정비소 의뢰인에게 알리기";
    return L"숲의 침식을 기록했다 · 남은 길은 자유롭게 탐사";
}

bool Game::DiscoverErosionPack()
{
    if (state.rpg.erosionPackSeen)
        return true;
    TutorialState next = state;
    next.rpg.erosionPackSeen = true;
    Rpg::AddExperience(next.rpg, 50);
    if (!Commit(next))
    {
        storySaveRetry = 5;
        return false;
    }
    bool living = false;
    for (int id = 4; id < 8; ++id)
        living = living || !state.rpg.respawn.count(id);
    toast = living ? L"평소의 동물과 다르다. 심한 침식에 뒤틀린 무리의 모습을 수첩에 남겼다."
                   : L"결정에 뒤덮인 동물의 잔재에서 심각한 침식의 흔적을 발견했다.";
    toastTime = 6;
    return true;
}

void Game::UpdateForestStory(float dt)
{
    (void)dt;
    if (state.inWorkshop || storySaveRetry > 0)
        return;
    if (Length(state.player - Rpg::PackCenter()) < 14 && !state.rpg.erosionPackSeen)
    {
        if (!DiscoverErosionPack())
            return;
    }
    if (state.rpg.relayFixed && !state.rpg.echoNoticed &&
        Length(state.player - Rpg::DarkTrailPoint(.20f)) < 5)
    {
        TutorialState next = state;
        next.rpg.echoNoticed = true;
        if (Commit(next))
        {
            toast = L"물소리 아래 남은 검은 잔향이 숲 깊은 곳으로 흘러간다.";
            toastTime = 5;
        }
        else
            storySaveRetry = 5;
    }
}

void Game::UpdateStoryClient(float dt)
{
    if (paused || journal || !dialogue.empty() || shop >= 0 || repairTarget >= 0)
        return;
    storySaveRetry = (std::max)(0.0f, storySaveRetry - dt);
    if (state.completed && !state.rpg.clientWaiting && !state.inWorkshop)
    {
        state.rpg.freeRoamSeconds = (std::min)(Rpg::ClientDelay, state.rpg.freeRoamSeconds + dt);
        if (state.rpg.freeRoamSeconds >= Rpg::ClientDelay && storySaveRetry <= 0)
        {
            TutorialState next = state;
            next.rpg.clientWaiting = true;
            if (!Commit(next))
                storySaveRetry = 5;
        }
    }
    UpdateForestStory(dt);
    if (!dialogue.empty() || !state.completed || !state.rpg.clientWaiting || !state.inWorkshop)
        return;
    if (state.rpg.chapterAccepted)
        storyClientArrival = 1;
    else
        storyClientArrival = (std::min)(1.0f, storyClientArrival + dt * NpcSpeedScale / 3.5f);
}

void Game::DrawStoryClient(Renderer& r)
{
    if (!state.completed || !state.rpg.clientWaiting || !state.inWorkshop ||
        storyClientArrival <= 0)
        return;
    Vec3 p = StoryClientPosition();
    ActorScope visitor(r, "entity/relay_client", p);
    bool walking = storyClientArrival < 1;
    Characters::Draw(r,
        p,
        Color(.39f, .32f, .23f),
        Length(p - StoryDoor) * NpcWalkRadiansPerUnit,
        walking ? 1.0f : 0,
        time,
        CharacterRole::RelayClient,
        walking ? Normalize(Vec3(-4.2f, 0, -1.7f)) : Normalize(state.player - p));
    r.SetSurface(Surface::Wood);
    r.Box(p + Vec3(.34f, .65f, 0), Vec3(.28f, .38f, .16f), Color(.30f, .22f, .15f));
    r.SetSurface(Surface::Metal);
    r.Box(p + Vec3(.34f, .65f, .09f), Vec3(.12f, .04f, .025f), Color(.65f, .48f, .24f));
}

void Game::DrawForestStory(Renderer& r)
{
    Vec3 clearing = Rpg::PackCenter();
    {
        ActorScope remains(r, "erosion_clearing_remains", clearing);
        if (r.Visible(clearing, 10) && r.BeginModel("erosion_clearing_remains_v1", clearing))
        {
            r.SetSurface(Surface::Stone);
            r.Ellipsoid(Vec3(-4, .24f, -1), Vec3(.42f, .24f, .85f), Color(.24f, .20f, .25f));
            r.Ellipsoid(Vec3(-4, .30f, -1.75f), Vec3(.22f, .20f, .25f), Color(.29f, .24f, .28f));
            for (int i = 0; i < 5; ++i)
                r.Cone(Vec3(-4 + (i % 2) * .22f, .32f, -.6f - i * .25f),
                    .15f,
                    .45f + (i % 3) * .12f,
                    Color(.27f, .17f, .33f),
                    6,
                    .15f);
            r.EndModel();
        }
    }
    if (!state.rpg.relayFixed && !r.IsPreparing())
        return;
    ActorScope trace(r, "dark_echo_trail", {}, true);
    for (int i = 0; i < 13; ++i)
    {
        Vec3 p = Rpg::DarkTrailPoint(i / 12.0f);
        ActorScope patch(r, "echo_" + std::to_string(i), p);
        if (!r.Visible(p, 3))
            continue;
        if (r.BeginModel("forest_dark_echo_" + std::to_string(i), p))
        {
            r.SetSurface(Surface::DarkEcho);
            for (int mote = 0; mote < 3; ++mote)
                r.Ellipsoid(Vec3((mote - 1) * .55f, .22f, .15f * mote),
                    Vec3(.34f, .16f, .62f),
                    Color(.10f, .065f, .16f, .38f),
                    i * .67f + mote * 1.3f);
            r.EndModel();
        }
    }
}
