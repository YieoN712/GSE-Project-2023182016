#include "stdafx.h"
#include "Game.h"
#include "Renderer.h"
#include <algorithm>

namespace
{
    float Distance(Vec3 a, Vec3 b)
    {
        a.y = b.y = 0;
        return Length(a - b);
    }
}

void Game::ResetCombat()
{
    attackCooldown = attackFlash = hurtCooldown = 0;
    for (int id = 0; id < 8; ++id)
    {
        enemies[id] = EnemyRuntime{};
        enemies[id].position = Rpg::EnemySpawn(id);
        enemies[id].health = Rpg::EnemyHealth(id);
    }
}

void Game::Attack()
{
    if (state.inWorkshop || attackCooldown > 0)
        return;
    attackCooldown = .48f;
    attackFlash = .24f;
    const auto stats = Rpg::Stats(state.rpg.experience);
    for (int id = 0; id < 8; ++id)
    {
        auto& enemy = enemies[id];
        if (state.rpg.defeated.count(id) || !scene.IsEnabled(enemyActors[id]))
            continue;
        Vec3 delta = enemy.position - state.player;
        float distance = Length(delta);
        if (distance > 2.4f || (distance > .5f && Dot(Normalize(delta), facing) < .1f))
            continue;
        if (enemy.health <= stats.attack)
        {
            TutorialState next = state;
            next.rpg.defeated.insert(id);
            next.rpg.drops[id] = enemy.position;
            Rpg::AddExperience(next.rpg, Rpg::EnemyExperience(id));
            // Death, experience and persistent loot availability are one transaction.
            if (!Commit(next))
                return;
            enemy.health = 0;
            enemy.windup = 0;
            toast = L"적 처치 · 경험치 +" + std::to_wstring(Rpg::EnemyExperience(id)) +
                    L" · 남은 전리품은 E로 획득";
            toastTime = 4;
        }
        else
        {
            enemy.health -= stats.attack;
            enemy.hitFlash = .18f;
        }
    }
}

void Game::UseItem(int item)
{
    TutorialState next = state;
    int& count = item == 0 ? next.bread : next.herbs;
    auto stats = Rpg::Stats(next.rpg.experience);
    if (count <= 0 || next.rpg.health >= stats.maxHealth)
        return;
    --count;
    next.rpg.health = (std::min)(stats.maxHealth, next.rpg.health + (item == 0 ? 35 : 55));
    if (Commit(next))
    {
        toast = item == 0 ? L"빵 사용 · 체력 회복" : L"약초 사용 · 체력 회복";
        toastTime = 3;
    }
}

void Game::UpdateCombat(float dt)
{
    attackCooldown = (std::max)(0.0f, attackCooldown - dt);
    attackFlash = (std::max)(0.0f, attackFlash - dt);
    hurtCooldown = (std::max)(0.0f, hurtCooldown - dt);
    if (state.inWorkshop)
        return;
}

bool Game::InteractRpg(int id)
{
    TutorialState next = state;
    if (id == 0 && state.completed)
    {
        if (!state.rpg.chapterAccepted)
        {
            next.rpg.chapterAccepted = true;
            if (Commit(next))
                Say(L"리아 · 메인 1장: 숲의 중계 장치",
                    L"북문 너머 중계 장치를 살펴봐 줄래? 숲길의 기록은 원하는 순서로 확인해도 좋아. 이미 살펴봤다면 그 사실을 그대로 이야기해 줘.\n\n숲의 짐승과 고장 난 순찰기는 공격 전에 붉은 원을 드러내. WASD로 피하고 J로 공구를 휘둘러. 전투는 필수가 아니야. 장치를 복구하면 내게 돌아와 줘.");
        }
        else if (state.rpg.relayFixed && !state.rpg.chapterReported)
        {
            next.rpg.chapterReported = true;
            next.coins = (std::min)(1000000, next.coins + 40);
            Rpg::AddExperience(next.rpg, 140);
            if (Commit(next))
                Say(L"리아 · 현장 의뢰 보고",
                    L"장치가 안정됐구나. 기상 변화와 외부 조작 흔적은 구분해서 기록해 둘게.\n\n경험치 140 · 동전 40 획득. 첫 현장 의뢰를 마쳤다. 숲과 남은 기록은 계속 탐사할 수 있다. 다음 사건은 아직 진행되지 않는다.");
        }
        else
            Say(L"리아",
                state.rpg.chapterReported
                    ? L"중계 장치는 안정되어 있어. 남은 숲길은 자유롭게 둘러봐. 네가 남긴 기록은 보존되어 있어."
                    : L"북문에서 숲길을 따라가면 중계 장치가 나와. 전투나 모든 기록을 마칠 필요는 없어. 이미 발견한 것은 다시 조사하지 않아도 돼.");
        return true;
    }
    if (id == 400 || id == 401)
    {
        unsigned int bit = 1u << (id - 400);
        if (!(next.rpg.records & bit))
        {
            next.rpg.records |= bit;
            Rpg::AddExperience(next.rpg, 25);
            if (!Commit(next))
                return true;
        }
        Say(L"숲길 현장 기록",
            id == 400
                ? L"훼손된 등잔에 급격한 기상 변화의 흔적이 남아 있다. 위치와 상태를 기록했다. 첫 조사 경험치 25. 의뢰 전 발견도 인정된다."
                : L"결정 주변에 도구로 건드린 자국이 보인다. 원인은 아직 단정할 수 없다. 첫 조사 경험치 25. 중계 장치로 가는 데 이 기록은 필수가 아니다.");
        return true;
    }
    if (id == 402)
    {
        if (!state.rpg.relayFixed)
            StartRepair(402);
        else
            Say(L"중계 장치",
                L"장치가 안정된 울림을 낸다. 복구 사실은 저장되어 있다. 리아에게 직접 보고할 수 있다.");
        return true;
    }
    if (id >= 500 && id < 508)
    {
        int enemy = id - 500;
        if (!next.rpg.defeated.count(enemy) || next.rpg.collected.count(enemy))
            return true;
        next.rpg.collected.insert(enemy);
        next.rpg.parts = (std::min)(9999, next.rpg.parts + 1);
        next.coins = (std::min)(1000000, next.coins + 5);
        next.bread = (std::min)(9999, next.bread + 1);
        if (Commit(next))
        {
            toast = L"전리품: 부품 1 · 동전 5 · 빵 1";
            toastTime = 4;
        }
        return true;
    }
    return false;
}

void Game::DrawRpg(Renderer& r)
{
    const Color brass(.56f, .38f, .16f), teal(.20f, .65f, .62f);
    for (int id = 400; id <= 402; ++id)
    {
        Vec3 p = InteractionPosition(id);
        ActorScope device(r, "device_" + std::to_string(id), p);
        if (!r.Visible(p, 3))
            continue;
        if (r.BeginModel(id == 402 ? "relay" : "field_record", p))
        {
            r.SetSurface(Surface::Stone);
            r.Box(Vec3(0, .2f, 0), Vec3(1.2f, .4f, 1.2f), Color(.38f, .40f, .34f));
            r.SetSurface(Surface::Metal);
            r.Cylinder(Vec3(0, .4f, 0), Vec3(0, 1.2f, 0), .1f, brass);
            r.Torus(Vec3(0, 1, 0), Vec3(0, 0, 1), .4f, .06f, brass);
            r.EndModel();
        }
        bool done =
            id == 402 ? state.rpg.relayFixed : (state.rpg.records & (1u << (id - 400))) != 0;
        r.SetSurface(Surface::Plain);
        r.Ellipsoid(p + Vec3(0, 1, 0),
            Vec3(.19f, .28f, .16f),
            done ? teal : Color(.8f, .45f, .15f),
            .7f);
    }
    for (int id = 0; id < 8; ++id)
    {
        const auto& enemy = enemies[id];
        Vec3 p = enemy.position;
        ActorScope actor(r, "entity/enemy_" + std::to_string(id), p);
        if (state.rpg.defeated.count(id) && !r.IsPreparing())
        {
            p = InteractionPosition(500 + id);
            ActorScope drop(r, "drop", p);
            if (!state.rpg.collected.count(id) && r.Visible(p, 1))
            {
                r.SetSurface(Surface::Metal);
                r.Box(p + Vec3(0, .25f, 0), Vec3(.4f, .4f, .4f), brass, .6f);
                r.Ring(p + Vec3(0, .04f, 0), .6f, .04f, teal, .4f);
            }
            continue;
        }
        if (!r.Visible(p, 2))
            continue;
        if (enemy.windup > 0)
            r.Ring(p + Vec3(0, .06f, 0), 1.9f, .09f, Color(1, .15f, .08f), .6f);
        Color body = enemy.hitFlash > 0 ? Color(1, .7f, .4f)
                     : id % 2           ? brass
                                        : Color(.32f, .25f, .20f);
        if (r.BeginModel("enemy_" + std::to_string(id % 2) +
                             (enemy.hitFlash > 0 ? "_hit" : "_normal"),
                p))
        {
            p = Vec3();
            r.SetSurface(id % 2 ? Surface::Metal : Surface::Cloth);
            r.Ellipsoid(p + Vec3(0, .7f, 0), Vec3(.48f, .48f, .64f), body);
            r.Ellipsoid(p + Vec3(0, 1, -.5f), Vec3(.30f, .28f, .35f), body);
            for (int side : {-1, 1})
                for (int end : {-1, 1})
                {
                    Vec3 foot = p + Vec3(side * .32f, .12f, end * .4f);
                    r.Cylinder(foot, foot + Vec3(0, .48f, 0), .10f, body);
                }

            r.SetSurface(id % 2 ? Surface::Metal : Surface::Cloth);
            for (int side : {-1, 1})
            {
                r.Cone(p + Vec3(side * .18f, 1.16f, -.51f), .10f, .23f, body, 10);
                r.Ellipsoid(p + Vec3(side * .16f, 1.05f, -.80f),
                    Vec3(.04f, .045f, .03f),
                    id % 2 ? Color(.3f, .8f, .7f) : Color(.75f, .62f, .26f),
                    .4f);
            }
            if (id % 2)
                r.Torus(p + Vec3(0, .85f, 0), Vec3(0, 0, 1), .42f, .06f, Color(.23f, .26f, .25f));
            else
                r.Cylinder(p + Vec3(0, .70f, .55f), p + Vec3(.1f, .9f, 1), .08f, body);
            r.EndModel();
        }
        p = enemy.position;
        r.Box(p + Vec3(0, 1.55f, 0), Vec3(.9f, .06f, .08f), Color(.20f, .12f, .12f));
        float ratio = float(enemy.health) / Rpg::EnemyHealth(id);
        r.Box(p + Vec3(-.45f * (1 - ratio), 1.59f, 0),
            Vec3(.9f * ratio, .06f, .08f),
            Color(.72f, .22f, .12f));
    }
    if (attackFlash > 0)
    {
        Vec3 hand = state.player + Vec3(0, 1, 0);
        float swing = (1 - attackFlash / .24f) * 2.4f - 1.2f;
        Vec3 forward(facing.x * std::cos(swing) - facing.z * std::sin(swing),
            0,
            facing.x * std::sin(swing) + facing.z * std::cos(swing));
        r.SetSurface(Surface::Metal);
        r.Cylinder(hand, hand + forward * 1.3f, .045f, brass);
        r.Torus(hand + forward * 1.3f, Vec3(0, 1, 0), .17f, .04f, brass);
    }
}

void Game::DrawRpgHud(Renderer& r)
{
    if (!dialogue.empty() || journal || paused || shop >= 0 || repairTarget >= 0)
        return;
    auto stats = Rpg::Stats(state.rpg.experience);
    r.Panel(30, 145, 420, 115, Color(.055f, .065f, .075f, .94f));
    r.Text(45,
        152,
        L"Lv." + std::to_wstring(stats.level) + L"  HP " + std::to_wstring(state.rpg.health) +
            L" / " + std::to_wstring(stats.maxHealth) + L"   공격 " +
            std::to_wstring(stats.attack) + L" · 방어 " + std::to_wstring(stats.defense),
        17,
        Color(.9f, .85f, .7f),
        390);
    int previous = 40 * (stats.level - 1) * stats.level;
    float ratio = stats.level == 20
                      ? 1
                      : float(state.rpg.experience - previous) / (stats.nextExperience - previous);
    r.Panel(45, 185, 385, 6, Color(.2f, .2f, .2f));
    r.Panel(45, 185, 385 * ratio, 6, Color(.36f, .65f, .55f));
    r.Text(45,
        198,
        L"누적 EXP " + std::to_wstring(state.rpg.experience) + L" / " +
            std::to_wstring(stats.nextExperience) + L" · 부품 " + std::to_wstring(state.rpg.parts),
        15,
        Color(.9f, .85f, .7f));
    r.Text(45,
        226,
        L"J 공격 · 1 빵(" + std::to_wstring(state.bread) + L") · 2 약초(" +
            std::to_wstring(state.herbs) + L")",
        15,
        Color(.9f, .85f, .7f));
    if (state.completed)
    {
        std::wstring goal =
            !state.rpg.chapterAccepted  ? L"메인 1장 · 광장의 리아에게 다음 의뢰 듣기"
            : state.rpg.chapterReported ? L"현장 의뢰 완료 · 남은 숲 자유 탐사"
            : state.rpg.relayFixed      ? L"중계 장치 복구 완료 · 리아에게 보고"
                                        : L"북문 너머 중계 장치 복구 · 전투와 기록은 선택";
        r.Panel(30, 270, 420, 95, Color(.055f, .065f, .075f, .94f));
        r.Text(45, 280, goal, 17, Color(.9f, .75f, .4f), 390);
        if (state.rpg.chapterAccepted && !state.rpg.relayFixed)
        {
            Vec3 delta = Rpg::Relay() - state.player;
            r.Text(45,
                330,
                L"중계 장치까지 " + std::to_wstring(int(Length(delta))) + L"m · 북문에서 숲길",
                15,
                Color(.9f, .85f, .7f),
                390);
        }
    }
}

void Game::UpdateEnemy(int id, float dt)
{
    if (state.inWorkshop || paused || journal || !dialogue.empty() || shop >= 0 ||
        repairTarget >= 0)
        return;
    auto& enemy = enemies[id];
    if (state.rpg.defeated.count(id))
        return;
    enemy.hitFlash = (std::max)(0.0f, enemy.hitFlash - dt);
    enemy.cooldown = (std::max)(0.0f, enemy.cooldown - dt);
    float distance = Distance(state.player, enemy.position);
    if (enemy.windup > 0)
    {
        enemy.windup -= dt;
        if (enemy.windup <= 0)
        {
            enemy.cooldown = 1.3f;
            if (distance < 1.9f && hurtCooldown <= 0)
            {
                TutorialState next = state;
                int damage =
                    (std::max)(2, (id % 2 ? 18 : 14) - Rpg::Stats(next.rpg.experience).defense);
                next.rpg.health -= damage;
                bool fell = next.rpg.health <= 0;
                if (fell)
                {
                    next.player = Town::Arrival();
                    next.rpg.health = Rpg::Stats(next.rpg.experience).maxHealth;
                }
                if (!Commit(next))
                    return;
                hurtCooldown = 1;
                if (fell)
                {
                    ResetCombat();
                    camera = state.player + Vec3(0, .6f, 0);
                    Say(L"마을에서 회복",
                        L"위험한 숲에서 물러나 정비소 앞에서 회복했다. 경험치와 발견 기록, 처치한 적과 전리품은 보존된다.");
                    return;
                }
            }
        }
        return;
    }
    Vec3 home = Rpg::EnemySpawn(id);
    bool chasing = distance < 8 && Distance(state.player, home) < 12;
    if (chasing && distance < 1.5f && enemy.cooldown <= 0)
    {
        enemy.windup = .65f;
        return;
    }
    Vec3 goal = chasing ? state.player : home;
    if (Distance(enemy.position, goal) > (chasing ? 1.1f : .15f))
    {
        Vec3 step = Normalize(goal - enemy.position) * ((id % 2 ? 1.4f : 1.8f) * dt);
        Vec3 next = enemy.position + Vec3(step.x, 0, 0);
        if (CanStand(next, false))
            enemy.position = next;
        next = enemy.position + Vec3(0, 0, step.z);
        if (CanStand(next, false))
            enemy.position = next;
    }
}
