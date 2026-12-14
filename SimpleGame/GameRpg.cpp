#include "stdafx.h"
#include "Game.h"
#include "Fauna.h"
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
    for (int id = 0; id < Rpg::Population; ++id)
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
    for (int id = 0; id < Rpg::Population; ++id)
    {
        auto& enemy = enemies[id];
        if (state.rpg.respawn.count(id) || !scene.IsEnabled(enemyActors[id]))
            continue;
        Vec3 delta = enemy.position - state.player;
        float distance = Length(delta);
        if (distance > 2.4f || (distance > .5f && Dot(Normalize(delta), facing) < .1f))
            continue;
        if (enemy.health <= stats.attack)
        {
            TutorialState next = state;
            const bool first = next.rpg.defeated.insert(id).second;
            next.rpg.respawn[id] = Rpg::RespawnDelay(id);
            if (first)
            {
                next.rpg.drops[id] = enemy.position;
                Rpg::AddExperience(next.rpg, Rpg::EnemyExperience(id));
                if (Rpg::AnimalTemperament(id) != Rpg::Temperament::Eroded)
                    next.rpg.collected.insert(id);
            }
            // Death, experience and persistent loot availability are one transaction.
            if (!Commit(next))
                return;
            enemy.health = 0;
            enemy.windup = 0;
            toast = first && Rpg::AnimalTemperament(id) == Rpg::Temperament::Eroded
                        ? L"침식된 동물 제압 · 경험치 +" + std::to_wstring(Rpg::EnemyExperience(id))
                        : L"동물이 쓰러졌다.";
            toastTime = 3;
        }
        else
        {
            enemy.provoked = Rpg::AnimalTemperament(id) == Rpg::Temperament::Neutral;
            enemy.fear = Rpg::AnimalTemperament(id) == Rpg::Temperament::Friendly ? 10.0f : 0;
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
    if (id == 410 && state.completed && state.rpg.clientWaiting && state.inWorkshop &&
        storyClientArrival >= 1)
    {
        if (!state.rpg.chapterAccepted)
        {
            next.rpg.chapterAccepted = true;
            if (Commit(next))
            {
                std::wstring prior =
                    state.rpg.relayFixed
                        ? L"벌써 물길을 손보셨다고요? 고맙습니다. 같은 일을 다시 부탁드릴 필요는 없겠군요. 수리하면서 보신 것을 들려주시겠어요?"
                        : L"북문 너머 숲길의 급수 중계기가 멈췄습니다. 약초꾼들이 쓰는 물통에 물이 차질 않아요. 밸브와 접점을 한번 봐 주시겠어요?";
                Say(L"중계소 관리인 · 숲길의 작은 고장",
                    L"안녕하세요. 광장 등불을 고쳐 주셨다지요? 저는 숲길의 물길과 중계 설비를 돌보는 사람입니다. 오늘은 작은 정비를 부탁드리러 왔어요.\n\n" +
                        prior +
                        L"\n\n작은 공명석이 물살을 일정하게 맞춰 주는 장치예요. 접점을 맞추면 밸브가 다시 열릴 겁니다. 길의 동물들은 먼저 건드리지 않으면 대개 제 할 일을 해요. 수리가 끝나면 여기서 말씀해 주세요.");
            }
        }
        else if (state.rpg.relayFixed && !state.rpg.chapterReported)
        {
            next.rpg.chapterReported = true;
            next.rpg.packReported = state.rpg.erosionPackSeen;
            next.coins = (std::min)(1000000, next.coins + 40);
            Rpg::AddExperience(next.rpg, 140);
            if (Commit(next))
                Say(L"중계소 관리인 · 돌아온 물길",
                    state.rpg.erosionPackSeen
                        ? L"물이 다시 흐른다니 다행입니다. 그런데 안쪽 동물들에게서 심한 침식의 흔적을 보셨다고요? 평소 그 숲에서 보던 모습과는 다르군요. 그곳을 지나는 사람들에게 알려야겠습니다.\n\n무리를 모두 쓰러뜨리실 필요는 없어요. 어디서 보셨는지 기록부터 남겨 두지요. 작은 고장만은 아니었던 것 같습니다.\n\n[정비 의뢰 보고 · 경험치 140 · 동전 40]"
                        : L"밸브가 열렸군요. 감사합니다. 이제 숲일을 하는 사람들도 물을 길을 수 있겠어요.\n\n검은 잔향이 남아 있다고요? 평소 보던 현상은 아닌데요. 더 알아보시더라도 위험하면 돌아오세요. 수리 보수는 먼저 드리겠습니다.\n\n[정비 의뢰 보고 · 경험치 140 · 동전 40]");
        }
        else if (state.rpg.erosionPackSeen && !state.rpg.packReported && state.rpg.chapterReported)
        {
            next.rpg.packReported = true;
            if (Commit(next))
                Say(L"중계소 관리인 · 숲 안쪽의 침식",
                    L"평범한 동물들과는 확연히 달랐다고요? 그 정도의 침식이 무리 전체에 나타났다면 가볍게 볼 일이 아닙니다.\n\n말씀해 주신 위치를 표시해 두겠습니다. 숲을 지나는 사람들에게도 조심하라고 알려야겠어요. 무리와 억지로 싸우지 않고 돌아오신 것도 잘하셨습니다.");
        }
        else
            Say(L"중계소 관리인",
                state.rpg.packReported
                    ? L"알려 주신 침식 구역을 기록해 두었습니다. 나머지 길을 둘러보시더라도 그 무리와 거리를 두세요."
                : state.rpg.chapterReported
                    ? L"급수 중계기는 잘 움직이고 있어요. 남아 있던 어두운 기운이 마음에 걸리는군요. 알아낸 것이 있다면 들려주세요."
                    : L"숲길 급수 중계기의 밸브와 접점을 살펴봐 주세요. 동물들에게 먼저 손대지 않으면 조용히 지나갈 수 있을 겁니다.");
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
                ? L"훼손된 등잔의 계기에는 급격한 기압 변화가 남아 있다. 광장의 등불에서도 보았던 떨림이다. 기상 변화 기록을 수첩에 옮겼다."
                : L"결정의 고정부에 공구가 닿은 자국이 있다. 자연스럽게 뒤틀린 것과는 다른 흔적이다. 누가 무엇을 맞추려 했는지는 아직 알 수 없다. 조정 흔적을 수첩에 옮겼다.");
        return true;
    }
    if (id == 402)
    {
        if (!state.rpg.relayFixed)
            StartRepair(402);
        else
            Say(L"급수 중계기",
                L"물줄기가 일정하게 돌아왔다. 바닥 가까이 남은 어두운 잔향이 숲 안쪽으로 흐른다.");
        return true;
    }
    if (id == 403)
    {
        Say(L"물소리 아래의 잔향",
            L"검은 기운이 땅을 스치듯 흘러간다. 물길을 고친 뒤에도 남아 있는 울림이다. 숲 안쪽에서 같은 울림이 되돌아온다.");
        return true;
    }
    if (id == 404)
    {
        if (DiscoverErosionPack())
        {
            bool living = false;
            for (int animal = 4; animal < 8; ++animal)
                living = living || !state.rpg.respawn.count(animal);
            Say(L"숲 안쪽의 동물들",
                living
                    ? L"결정이 살과 뒤엉킨 채 몸을 뒤틀고 있다. 길에서 보던 평범한 동물들과는 다르다. 침식이 무리 전체에 깊게 번졌다.\n\n위치와 모습을 수첩에 남겼다. 가까이 가지 않고 돌아가 이 일을 알릴 수 있다."
                    : L"주변 동물들은 이미 쓰러졌지만 남은 몸과 결정에서도 심각한 침식이 드러난다. 기록과 처치 사실은 그대로 남아 있다. 다시 싸울 필요 없이 이곳에서 발견한 것을 전할 수 있다.");
        }
        return true;
    }
    if (id >= 500 && id < 500 + Rpg::Population)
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
    DrawForestStory(r);
    const Color brass(.56f, .38f, .16f), teal(.20f, .65f, .62f);
    for (int id = 400; id <= 402; ++id)
    {
        Vec3 p = InteractionPosition(id);
        ActorScope device(r, "device_" + std::to_string(id), p);
        if (!r.Visible(p, 3))
            continue;
        if (r.BeginModel(id == 402 ? "relay_water_v1" : "field_record", p))
        {
            r.SetSurface(Surface::Stone);
            r.Box(Vec3(0, .2f, 0), Vec3(1.2f, .4f, 1.2f), Color(.38f, .40f, .34f));
            r.SetSurface(Surface::Metal);
            r.Cylinder(Vec3(0, .4f, 0), Vec3(0, 1.2f, 0), .1f, brass);
            r.Torus(Vec3(0, 1, 0), Vec3(0, 0, 1), .4f, .06f, brass);
            if (id == 402)
            {
                r.Cylinder(Vec3(-.45f, .45f, 0), Vec3(-.45f, 1.3f, 0), .18f, brass);
                r.Cylinder(Vec3(-.45f, 1.3f, 0), Vec3(.55f, 1.3f, 0), .12f, brass);
                r.Torus(Vec3(.15f, .7f, .32f), Vec3(0, 0, 1), .24f, .04f, brass);
                r.Cylinder(Vec3(-.5f, .18f, .35f),
                    Vec3(.5f, .18f, .35f),
                    .1f,
                    Color(.32f, .36f, .34f));
            }
            r.EndModel();
        }
        if (id == 402 && state.rpg.relayFixed)
        {
            r.SetSurface(Surface::FountainWater);
            r.Cylinder(p + Vec3(.55f, 1.3f, 0),
                p + Vec3(.55f, .36f, 0),
                .045f,
                Color(.42f, .65f, .66f));
        }
        bool done =
            id == 402 ? state.rpg.relayFixed : (state.rpg.records & (1u << (id - 400))) != 0;
        r.SetSurface(Surface::Plain);
        r.Ellipsoid(p + Vec3(0, 1, 0),
            Vec3(.19f, .28f, .16f),
            done ? teal : Color(.8f, .45f, .15f),
            .7f);
    }
    for (int id = 0; id < Rpg::Population; ++id)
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
            p = enemy.position;
        }
        if (state.rpg.respawn.count(id) || !r.Visible(p, 2))
            continue;
        if (enemy.windup > 0)
            r.Ring(p + Vec3(0, .06f, 0), 1.9f, .09f, Color(1, .15f, .08f), .6f);
        bool eroded = Rpg::AnimalTemperament(id) == Rpg::Temperament::Eroded;
        bool deer = id % 2 != 0;
        const auto species =
            eroded ? (deer ? Fauna::Species::ErodedDeer : Fauna::Species::ErodedWolf)
            : deer ? Fauna::Species::Deer
            : Rpg::AnimalTemperament(id) == Rpg::Temperament::Predatory ? Fauna::Species::Wolf
                                                                        : Fauna::Species::Fox;
        const float facing = std::atan2(enemy.direction.x, enemy.direction.z);
        if (!Fauna::Draw(r,
                species,
                p,
                facing,
                enemy.stride,
                time + id,
                enemy.moving,
                enemy.running,
                enemy.windup,
                enemy.hitFlash > 0))
        {
            Color body = enemy.hitFlash > 0 ? Color(.88f, .61f, .46f)
                         : eroded           ? Color(.22f, .17f, .23f)
                         : deer             ? Color(.58f, .43f, .28f)
                                            : Color(.37f, .31f, .24f);
            float yaw = std::atan2(-enemy.direction.x, -enemy.direction.z);
            std::string key = std::string("fauna_body_v1_") + (eroded ? "eroded_" : "ordinary_") +
                              (deer ? "deer_" : "boar_") + (enemy.hitFlash > 0 ? "hit" : "normal");
            if (r.BeginModel(key, p, 1, 1, yaw))
            {
                r.SetSurface(Surface::Cloth);
                r.Ellipsoid(Vec3(0, .72f, 0),
                    deer ? Vec3(.37f, .42f, .64f) : Vec3(.49f, .43f, .65f),
                    body);
                r.Ellipsoid(Vec3(0, 1.04f, -.5f),
                    deer ? Vec3(.20f, .29f, .30f) : Vec3(.30f, .25f, .35f),
                    body);
                r.Ellipsoid(Vec3(0, .95f, -.77f), Vec3(.18f, .13f, .17f), Color(.25f, .21f, .18f));
                for (int side : {-1, 1})
                {
                    r.Ellipsoid(Vec3(side * .23f, 1.25f, -.48f), Vec3(.10f, .20f, .07f), body);
                    r.Ellipsoid(Vec3(side * .16f, 1.08f, -.73f),
                        Vec3(.035f, .04f, .025f),
                        eroded ? Color(.73f, .28f, .46f) : Color(.14f, .12f, .10f),
                        eroded ? .35f : 0);
                    if (deer)
                    {
                        Vec3 root(side * .14f, 1.25f, -.51f), tip(side * .32f, 1.80f, -.38f);
                        r.Cylinder(root, tip, .035f, Color(.61f, .54f, .41f));
                        r.Cylinder(root + (tip - root) * .55f,
                            Vec3(side * .46f, 1.65f, -.53f),
                            .025f,
                            Color(.61f, .54f, .41f));
                    }
                    else
                    {
                        r.Cylinder(Vec3(side * .17f, .87f, -.78f),
                            Vec3(side * .24f, 1.03f, -.87f),
                            .035f,
                            Color(.72f, .68f, .55f));
                    }
                }
                r.Cylinder(Vec3(0, .75f, .56f), Vec3(.08f, .83f, .95f), deer ? .045f : .065f, body);
                if (eroded)
                {
                    r.SetSurface(Surface::Stone);
                    for (int crystal = 0; crystal < 5; ++crystal)
                        r.Cone(Vec3((crystal % 2 ? -.24f : .20f), .94f, .45f - crystal * .2f),
                            .14f,
                            .43f + (crystal % 3) * .13f,
                            Color(.27f, .16f, .34f),
                            6,
                            .18f);
                    r.Cylinder(Vec3(-.38f, .65f, -.20f),
                        Vec3(.30f, .95f, .30f),
                        .065f,
                        Color(.45f, .24f, .46f));
                }
                r.EndModel();
            }
            r.SetSurface(Surface::Cloth);
            for (int side : {-1, 1})
                for (int end : {-1, 1})
                {
                    float swing =
                        enemy.moving
                            ? std::sin(enemy.stride + (side == end ? 0 : 3.14159265f)) * .18f
                            : 0;
                    Vec3 hip(side * (deer ? .25f : .33f), .67f, end * .39f);
                    Vec3 knee(side * (deer ? .26f : .34f), .36f, end * .39f + swing * .5f);
                    Vec3 foot(side * (deer ? .26f : .34f),
                        .09f + (std::max)(0.0f, swing) * .35f,
                        end * .39f + swing);
                    r.Cylinder(p + Town::Rotate(hip, yaw),
                        p + Town::Rotate(knee, yaw),
                        deer ? .065f : .09f,
                        body);
                    r.Cylinder(p + Town::Rotate(knee, yaw),
                        p + Town::Rotate(foot, yaw),
                        deer ? .05f : .075f,
                        body);
                }
        }
        if (eroded || enemy.provoked || enemy.fear > 0 || enemy.hitFlash > 0 || enemy.windup > 0)
        {
            r.SetSurface(Surface::Plain);
            r.Box(p + Vec3(0, 2.04f, 0), Vec3(.9f, .05f, .08f), Color(.20f, .12f, .12f));
            float ratio = float(enemy.health) / Rpg::EnemyHealth(id);
            r.Box(p + Vec3(-.45f * (1 - ratio), 2.08f, 0),
                Vec3(.9f * ratio, .05f, .08f),
                enemy.fear > 0 ? Color(.65f, .61f, .34f) : Color(.72f, .22f, .12f));
        }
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
}

void Game::UpdateEnemy(int id, float dt)
{
    if (state.inWorkshop || paused || journal || !dialogue.empty() || shop >= 0 ||
        repairTarget >= 0)
        return;
    auto& animal = enemies[id];
    auto timer = state.rpg.respawn.find(id);
    if (timer != state.rpg.respawn.end())
    {
        timer->second = (std::max)(0.0f, timer->second - dt);
        Vec3 spawn = Rpg::EnemySpawn(id);
        if (timer->second > 0 || Distance(state.player, spawn) < 18 || !CanStand(spawn, false))
            return;

        animal = EnemyRuntime{};
        animal.position = spawn;
        animal.health = Rpg::EnemyHealth(id);
        state.rpg.respawn.erase(timer);
    }
    if (Distance(state.player, animal.position) > 52)
        return;
    auto temperament = Rpg::AnimalTemperament(id);
    bool eroded = temperament == Rpg::Temperament::Eroded;
    bool friendly = temperament == Rpg::Temperament::Friendly;
    bool predatory = temperament == Rpg::Temperament::Predatory;
    animal.hitFlash = (std::max)(0.0f, animal.hitFlash - dt);
    animal.cooldown = (std::max)(0.0f, animal.cooldown - dt);
    animal.fear = (std::max)(0.0f, animal.fear - dt);
    animal.moving = false;
    animal.running = false;
    float distance = Distance(state.player, animal.position);
    Vec3 home = Rpg::EnemySpawn(id);
    if (!eroded && !friendly && distance > 12)
        animal.provoked = false;
    if (animal.windup > 0)
    {
        animal.windup -= dt;
        if (animal.windup <= 0)
        {
            animal.cooldown = 1.3f;
            if (distance < 1.9f && hurtCooldown <= 0)
            {
                TutorialState next = state;
                int damage =
                    (std::max)(2, (eroded ? 18 : 10) - Rpg::Stats(next.rpg.experience).defense);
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
                    Say(L"정비소에서 회복",
                        L"정비소 앞에서 정신을 차렸다. 발견과 의뢰 기록은 수첩에 남아 있다. 위험한 무리와 꼭 싸울 필요는 없다.");
                    return;
                }
            }
        }
        return;
    }
    const bool hunting = predatory && distance < (animal.hunting ? 8.0f : 5.5f);
    bool chasing = !friendly && (eroded || animal.provoked || hunting) &&
                   distance < (eroded ? 8 : 11) && Distance(state.player, home) < 14;
    animal.hunting = predatory && chasing;
    if (chasing && distance < 1.5f && animal.cooldown <= 0)
    {
        animal.windup = .65f;
        animal.direction = Normalize(state.player - animal.position);
        return;
    }
    bool fleeing =
        friendly && animal.fear > 0 && distance < 11 && Distance(animal.position, home) < 13;
    Vec3 goal = home;
    float speed = .52f;
    if (fleeing)
    {
        Vec3 away = Normalize(animal.position - state.player);
        if (Length(away) < .5f)
            away = Vec3(1, 0, 0);
        goal = animal.position + away * 4;
        speed = 2.8f;
    }
    else if (chasing)
    {
        goal = state.player;
        speed = predatory ? 2.35f : eroded ? 1.8f : 1.6f;
    }
    else if (Distance(animal.position, home) < 6 && animal.fear <= 0 && !animal.provoked)
    {
        float phase = time * .16f + id * 1.9f;
        goal = home + Vec3(std::sin(phase) * 2.3f, 0, std::cos(phase * .73f) * 1.8f);
    }
    if (Distance(animal.position, goal) < (chasing ? 1.1f : .25f))
        return;
    Vec3 desired = Normalize(goal - animal.position);
    for (float turn : {0.0f, .65f, -.65f, 1.1f, -1.1f})
    {
        Vec3 direction = Town::Rotate(desired, turn);
        Vec3 p = animal.position + direction * (speed * dt);
        if (Distance(p, home) > 14.5f || Distance(p, state.player) < .65f || !CanStand(p, false))
            continue;
        animal.position = p;
        animal.direction = direction;
        animal.moving = true;
        animal.running = fleeing || chasing;
        const bool deer = id % 2 != 0;
        const float phasePerMeter = animal.running ? (deer ? 4.2f : 5.5f)
                                                   : (deer         ? 7.0f
                                                         : id == 0 ? 11.0f
                                                                   : 8.0f);
        animal.stride = std::fmod(animal.stride + dt * speed * phasePerMeter, 6.28318531f);
        break;
    }
}
