#include "stdafx.h"
#include "Game.h"
#include <Windows.h>
#include <chrono>
#include <fstream>
#include <locale>
#include <sstream>
#include <system_error>

namespace
{
    void WriteString(std::wostream& out, const wchar_t* value)
    {
        out << L'"';
        for (; *value; ++value)
        {
            if (*value == L'"' || *value == L'\\')
                out << L'\\' << *value;
            else if (*value < 32)
                out << L"\\u00" << L"0123456789abcdef"[*value >> 4]
                    << L"0123456789abcdef"[*value & 15];
            else
                out << *value;
        }
        out << L'"';
    }

    void WritePosition(std::wostream& out, Vec3 point)
    {
        out << L'[' << point.x << L',' << point.y << L',' << point.z << L']';
    }

    const wchar_t* DistrictName(Vec3 position)
    {
        switch (Town::DistrictAt(position))
        {
        case Town::District::Civic:
            return L"시청·광장";
        case Town::District::Commercial:
            return L"상업 지구";
        case Town::District::Affluent:
            return L"고급 주거지";
        case Town::District::Working:
            return L"서민 주택가";
        default:
            return L"외곽";
        }
    }

    const wchar_t* Occupation(CharacterRole role)
    {
        switch (role)
        {
        case CharacterRole::Keeper:
            return L"정비소 담당자";
        case CharacterRole::Herbalist:
            return L"약초상";
        case CharacterRole::Guard:
            return L"순찰 경비";
        case CharacterRole::Merchant:
            return L"식료품 상인";
        case CharacterRole::Banker:
            return L"은행원";
        default:
            return L"미상";
        }
    }

    void WriteNpc(std::wostream& out, size_t id, const wchar_t* name, const wchar_t* occupation,
        const wchar_t* area, const wchar_t* activity, Vec3 position, Vec3 goal, bool active,
        bool moving, bool interiorCoordinates, int alignment)
    {
        out << L"{\"id\":" << id << L",\"name\":";
        WriteString(out, name);
        out << L",\"occupation\":";
        WriteString(out, occupation);
        static const wchar_t* alignments[] = {L"질서 선", L"중립 선", L"혼돈 선",
            L"질서 중립", L"참 중립", L"혼돈 중립", L"질서 악", L"중립 악", L"혼돈 악"};
        out << L",\"alignment\":";
        WriteString(out, alignments[alignment]);
        out << L",\"area\":";
        WriteString(out, area);
        out << L",\"activity\":";
        WriteString(out, activity);
        out << L",\"position\":";
        WritePosition(out, position);
        out << L",\"goal\":";
        WritePosition(out, goal);
        out << L",\"space\":" << (interiorCoordinates ? L"\"workshop\"" : L"\"world\"")
            << L",\"present\":" << active << L",\"moving\":" << moving
            << L",\"hostile\":false}";
    }

    void WriteSnapshot(std::wstring path, std::wstring snapshot)
    {
        const int length = static_cast<int>(snapshot.size());
        const int bytes = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, snapshot.data(),
            length, nullptr, 0, nullptr, nullptr);
        if (bytes <= 0)
            return;
        std::string utf8(bytes, '\0');
        if (!WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, snapshot.data(), length,
                &utf8[0], bytes, nullptr, nullptr))
            return;

        const std::wstring temporary = path + L"." + std::to_wstring(GetCurrentProcessId()) + L".tmp";
        std::ofstream file(temporary.c_str(), std::ios::binary | std::ios::trunc);
        file.write(utf8.data(), bytes);
        file.close();
        if (!file || !MoveFileExW(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING))
            DeleteFileW(temporary.c_str());
    }
}

void Game::PublishMonitorSnapshot(float dt)
{
    static const bool enabled = []
    {
        wchar_t value[2] = {};
        return GetEnvironmentVariableW(L"GRAYDAWN_MONITOR", value, 2) == 1 && value[0] == L'1';
    }();
    if (!enabled || savePath.empty())
        return;

    monitorCountdown -= dt;
    if (monitorCountdown > 0)
        return;
    if (monitorWrite.valid() &&
        monitorWrite.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
        return;
    monitorCountdown = 1;

    const bool simulationPaused = paused || journal || !dialogue.empty() || shop >= 0 ||
                                  repairTarget >= 0;
    std::wostringstream out;
    out.imbue(std::locale::classic());
    out << std::boolalpha << L"{\"version\":1,\"hour\":" << state.hour
        << L",\"paused\":" << simulationPaused
        << L",\"towns\":[{\"id\":\"ernheim\",\"name\":\"에른하임\",\"foodOpen\":"
        << ShopOpen(0) << L",\"herbsOpen\":" << ShopOpen(1)
        << L",\"lampsRepaired\":" << int(state.lamps[0]) + int(state.lamps[1])
        << L",\"relayFixed\":" << state.rpg.relayFixed << L",\"npcs\":[";

    const bool riaInside = !state.villageEntered;
    const bool riaPresent = !riaInside || state.tutorialStage >= 4 ||
                            (state.tutorialStage == 3 && clientArrivalTime >= 1);
    const Vec3 riaPosition = riaInside ? ClientPosition() : state.riaPosition;
    WriteNpc(out, 0, villagers[0].name, L"미상",
        riaInside ? L"정비소 실내" : DistrictName(riaPosition),
        !riaPresent ? L"방문 예정"
        : state.riaPhase == 1 ? L"광장으로 이동"
        : riaInside ? L"의뢰 전달" : L"광장 대기",
        riaPosition, riaInside ? Vec3(2, 0, .2f) : Town::RiaStop(),
        riaPresent, !simulationPaused && (riaInside ? riaPresent && state.tutorialStage == 3 :
            riaMoving), riaInside, villagers[0].alignment);

    for (size_t i = 1; i < villagers.size(); ++i)
    {
        const auto& npc = villagers[i];
        if (!npc.interactive)
            continue;
        const auto plan = npc.behaviorReady ? npc.behavior :
            NpcBehavior::Evaluate(npc.role, state.hour, state.introductionDone, state.riaPhase);
        const wchar_t* occupation = i == 9 ? L"짐꾼" : Occupation(npc.role);
        const wchar_t* routineGoals[] = {L"집 앞 대기", L"일터", L"휴식 장소", L"귀가"};
        const wchar_t* activity = !npc.walks ? NpcBehavior::Label(plan.activity) :
            routineGoals[npc.routineStop % 4];
        const wchar_t* area = npc.inside ?
            (npc.role == CharacterRole::Keeper ? L"정비소 내부 대기" : L"실내") :
            DistrictName(npc.position);
        out << L',';
        WriteNpc(out, i, npc.name, occupation, area, activity, npc.position,
            !npc.walks ? plan.destination : npc.goal, true,
            !simulationPaused && (!npc.walks || !state.inWorkshop) && npc.moving, false, npc.alignment);
    }
    if (state.completed && state.rpg.clientWaiting)
    {
        out << L',';
        WriteNpc(out, villagers.size(), L"중계소 관리인", L"중계소 관리인", L"정비소 실내",
            storyClientArrival < 1 ? L"정비소 방문" :
            state.rpg.packReported ? L"보고 확인" : L"의뢰 또는 보고 대기",
            StoryClientPosition(), Vec3(1.8f, 0, .7f), storyClientArrival > 0,
            !simulationPaused && state.inWorkshop && storyClientArrival > 0 &&
                storyClientArrival < 1, true, 3);
    }

    int townMobs = 0, forestMobs = 0, hostile = 0, forestHostile = 0;
    for (size_t i = 0; i < enemies.size(); ++i)
    {
        const auto& enemy = enemies[i];
        if (enemy.health <= 0 || state.rpg.respawn.count(static_cast<int>(i)))
            continue;
        const auto kind = Rpg::AnimalTemperament(static_cast<int>(i));
        const bool aggressive = kind == Rpg::Temperament::Eroded || enemy.provoked || enemy.hunting;
        if (Town::InTown(enemy.position))
        {
            ++townMobs;
            hostile += aggressive;
        }
        else
        {
            ++forestMobs;
            forestHostile += aggressive;
        }
    }
    out << L"],\"mobs\":" << townMobs << L",\"hostileMobs\":" << hostile
        << L",\"nearbyMobs\":" << forestMobs << L",\"nearbyHostileMobs\":" << forestHostile
        << L"}]}";

    const std::wstring path = savePath.substr(0, savePath.find_last_of(L'\\') + 1) +
                              L"npc_monitor.json";
    try
    {
        monitorWrite = std::async(std::launch::async, WriteSnapshot, path, out.str());
    }
    catch (const std::system_error&)
    {
        // The monitor can retry on the next sample without interrupting gameplay.
    }
}
