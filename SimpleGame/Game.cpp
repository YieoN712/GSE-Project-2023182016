#include "stdafx.h"
#include "Game.h"
#include "Renderer.h"
#include "Dependencies/freeglut.h"
#include <Windows.h>
#include <sstream>
#include <fstream>
#include <iomanip>
#include <locale>
#include <cctype>

namespace
{
    const Vec3 LampPositions[3] = { Vec3(-8,2.7f,-13),Vec3(9,2.7f,-15),Vec3(0,2.7f,3) };
    const Vec3 CluePosition(0,0,-21);
    const Vec3 BoardPosition(-5,0,5);
    const Vec3 StallPositions[2] = { Vec3(6.5f,0,-2),Vec3(6.5f,0,2) };
    const Vec3 BenchPositions[2] = { Vec3(-5,0,-3),Vec3(5,0,-3) };
    const Color Ink(0.055f,0.085f,0.105f,0.94f), Paper(0.88f,0.89f,0.83f), Gold(0.92f,0.71f,0.39f), Teal(0.42f,0.84f,0.78f);
    bool Ready(const TutorialState& s) { return s.lamps[0] && s.lamps[1] && s.clue; }
    float GroundDistance(Vec3 a, Vec3 b) { a.y=b.y=0; return Length(a-b); }
    Color WithAlpha(Color c,float a) { c.a=a; return c; }

    void Person(Renderer& r,Vec3 p,Color coat,float step,bool player,Vec3 facing)
    {
        r.Disc(p+Vec3(0,0.025f,0),0.43f,Color(0.095f,0.13f,0.13f));
        Vec3 side=Normalize(Cross(facing,Vec3(0,1,0)));
        for(int i=0;i<2;++i)
        {
            float sign=i ? 1.0f : -1.0f;
            Vec3 foot=p+side*(0.14f*sign)+facing*(std::sin(step)*0.13f*sign);
            r.Box(foot+Vec3(0,0.23f,0),Vec3(0.19f,0.44f,0.24f),Color(0.13f,0.17f,0.19f));
        }
        r.Cone(p+Vec3(0,0.40f,0),0.40f,0.88f,coat,6);
        r.Box(p+Vec3(0,0.99f,0),Vec3(0.46f,0.48f,0.36f),coat);
        r.Box(p+Vec3(0,1.46f,0),Vec3(0.37f,0.39f,0.36f),Color(0.70f,0.55f,0.42f));
        r.Box(p+Vec3(0,1.67f,-0.025f),Vec3(0.40f,0.14f,0.39f),Color(0.16f,0.17f,0.18f));
        r.Box(p+Vec3(0,1.19f,0),Vec3(0.50f,0.12f,0.40f),player ? Gold : Color(0.42f,0.40f,0.34f));
        if(player)
        {
            r.Box(p+Vec3(0.25f,0.87f,0.05f),Vec3(0.12f,0.53f,0.10f),Gold);
            r.Box(p+facing*0.20f+Vec3(0,1.46f,0),Vec3(0.11f,0.07f,0.10f),Color(0.19f,0.25f,0.24f));
        }
    }
}

Game::Game()
{
    houses = {
        {Vec3(-14,0,5),Vec3(6,3.0f,5),Color(0.49f,0.42f,0.32f),Color(0.27f,0.34f,0.33f),L"정비소"},
        {Vec3(13,0,5),Vec3(6,3.5f,5),Color(0.51f,0.47f,0.36f),Color(0.38f,0.28f,0.25f),L"주민 회관"},
        {Vec3(-14,0,-6),Vec3(5,2.8f,4),Color(0.43f,0.47f,0.41f),Color(0.26f,0.31f,0.30f),L"주거 골목"},
        {Vec3(14,0,-7),Vec3(5,3.0f,4),Color(0.54f,0.46f,0.37f),Color(0.32f,0.29f,0.25f),L"약초상"},
        {Vec3(-3,0,16),Vec3(6,3.0f,5),Color(0.46f,0.43f,0.36f),Color(0.29f,0.33f,0.34f),L"물레 작업장"}
    };
    auto add=[this](Vec3 home,Color coat,const wchar_t* name,const wchar_t* line,bool walks)
    {
        Villager v; v.home=v.position=home; v.coat=coat; v.name=name; v.greeting=line;
        v.phase=float(villagers.size())*1.37f; v.walks=walks; villagers.push_back(v);
    };
    add(Vec3(-3,0,1),Color(0.35f,0.47f,0.46f),L"리아",L"",false);
    add(Vec3(-9.5f,0,6),Color(0.49f,0.36f,0.25f),L"정비소 담당자",L"공구는 가져가도 돼. 먼저 마을을 돌아봐. 서쪽 길과 광장 길은 숲 가장자리에서 다시 만나니까.",false);
    add(Vec3(6,0,6),Color(0.50f,0.32f,0.29f),L"장터 주민",L"새벽마다 장을 열어. 오늘은 바람이 차네. 길가의 노란 불빛을 따라오면 광장이야.",true);
    add(Vec3(8,0,-5),Color(0.37f,0.43f,0.30f),L"약초상",L"숲의 결정은 약초가 아니야. 낯선 울림을 느끼면 가까이서 살펴보되, 맨손으로 가져오지는 마.",false);
    add(Vec3(-8,0,-6),Color(0.30f,0.38f,0.48f),L"순찰 경비",L"북쪽 순찰등 둘이 꺼졌어. 등은 공구로 고칠 수 있어. 리아를 아직 못 만났더라도 먼저 살펴봐도 괜찮아.",true);
    add(Vec3(4,0,11),Color(0.55f,0.43f,0.30f),L"빵을 나르는 주민",L"일찍 나왔구나. 광장을 가로질러도 되고 집 뒤로 돌아도 돼. 이 마을엔 길이 하나만 있는 게 아니니까.",true);
    add(Vec3(-8,0,11),Color(0.38f,0.33f,0.45f),L"작업장 주민",L"숲에서 돌아올 때는 동쪽 골목도 걸어봐. 집집마다 불빛도, 사는 사람들의 이야기도 조금씩 다르니까.",false);
    add(Vec3(3,0,-6),Color(0.46f,0.43f,0.38f),L"나이 든 주민",L"종이 멎은 뒤에도 쇳조각이 떨리더구나. 모두가 똑같은 소리를 듣는 건 아닌 모양이야.",false);
    add(Vec3(-5,0,-15),Color(0.39f,0.44f,0.31f),L"숲길 주민",L"나는 이 쉼터에서 조금 쉬려 해. 서쪽 순찰등을 지나 동쪽으로 돌아가면 마을로 이어져.",false);
    add(Vec3(7,0,-11),Color(0.40f,0.31f,0.28f),L"짐꾼",L"지금은 공명이 퍼지는 기색은 없다더라. 준비를 마치고 움직여도 늦지 않아.",true);
    add(Vec3(3,0,4),Color(0.31f,0.43f,0.49f),L"광장 주민",L"종이 울리면 잠시 손을 멈추게 돼. 그래도 하루는 시작해야지.",true);

    // Deterministic scenery, with roads/interaction areas kept clear.
    for(int z=-23;z<=23;z+=4)
        for(int x=-23;x<=23;x+=4)
        {
            Vec3 p(float(x)+0.35f*std::sin(float(z)),0,float(z));
            if(std::abs(p.x)<3 || std::abs(p.z)<3 || std::abs(std::abs(p.x)-9)<2.7f || std::abs(std::abs(p.z)-9)<2.7f) continue;
            bool clear=true;
            if(GroundDistance(p,CluePosition)<3) clear=false;
            for(const auto& h:houses)
                if(std::abs(p.x-h.center.x)<h.size.x/2+2 && std::abs(p.z-h.center.z)<h.size.z/2+2) { clear=false; break; }
            for(const auto& v:villagers) if(GroundDistance(p,v.home)<2.5f) clear=false;
            for(int i=0;i<2;++i) if(GroundDistance(p,LampPositions[i])<2.4f) clear=false;
            for(int i=0;i<2;++i)
                if(GroundDistance(p,StallPositions[i])<2.4f || GroundDistance(p,BenchPositions[i])<2.0f) clear=false;
            if(clear) trees.push_back(p);
        }
    wchar_t folder[32768]={};
    DWORD count=GetEnvironmentVariableW(L"LOCALAPPDATA",folder,32768);
    if(count>0 && count<32768)
    {
        std::wstring directory=std::wstring(folder)+L"\\GrayDawn";
        if(CreateDirectoryW(directory.c_str(),nullptr) || GetLastError()==ERROR_ALREADY_EXISTS)
            savePath=directory+L"\\tutorial_v1.sav";
    }
    Load(false); camera=state.player+Vec3(0,0.6f,0);
    toast=L"에른하임에 오신 것을 환영합니다. WASD로 걷고, E로 대화하거나 조사하세요."; toastTime=8;
}

bool Game::CanStand(const Vec3& p) const
{
    const float radius=0.32f;
    if(std::abs(p.x)>24 || std::abs(p.z)>24) return false;
    for(const auto& h:houses)
        if(std::abs(p.x-h.center.x)<h.size.x/2+radius && std::abs(p.z-h.center.z)<h.size.z/2+radius) return false;
    if(GroundDistance(p,Vec3())<1.35f) return false;
    for(const auto& t:trees) if(GroundDistance(p,t)<0.52f) return false;
    for(int i=0;i<3;++i) if(GroundDistance(p,LampPositions[i])<0.50f) return false;
    for(int i=0;i<2;++i)
    {
        Vec3 d=p-StallPositions[i];
        if(std::abs(d.x)<1.1f+radius && std::abs(d.z)<0.55f+radius) return false;
        d=p-BenchPositions[i];
        if(std::abs(d.x)<0.9f+radius && std::abs(d.z)<0.3f+radius) return false;
    }
    if(GroundDistance(p,CluePosition)<0.75f || GroundDistance(p,BoardPosition)<0.60f) return false;
    return true;
}

void Game::ClearInput() { for(bool& key:keys) key=false; moving=false; }
void Game::Update(float dt)
{
    toastTime=(std::max)(0.0f,toastTime-dt);
    if(paused || journal || !dialogue.empty()) { moving=false; return; }
    time+=dt;
    // Camera-relative controls: W moves toward screen-top, D toward screen-right.
    float horizontal=float(keys['d'])-float(keys['a']), vertical=float(keys['w'])-float(keys['s']);
    Vec3 direction=Normalize(Vec3(horizontal-vertical,0,-horizontal-vertical));
    moving=Length(direction)>0;
    float speed=keys[' '] ? 6.0f : 3.5f;
    if(moving)
    {
        facing=direction;
        Vec3 next=state.player+Vec3(direction.x*speed*dt,0,0);
        if(CanStand(next)) state.player=next;
        next=state.player+Vec3(0,0,direction.z*speed*dt);
        if(CanStand(next)) state.player=next;
        walkCycle+=dt*speed*3;
    }
    for(auto& v:villagers)
    {
        if(!v.walks) continue;
        Vec3 p=v.home+Vec3(std::sin(time*0.32f+v.phase)*0.85f,0,std::cos(time*0.25f+v.phase)*0.65f);
        if(CanStand(p) && GroundDistance(p,state.player)>0.8f) v.position=p;
    }
    Vec3 desired=state.player+Vec3(0,0.6f,0);
    camera=camera+(desired-camera)*(1-std::exp(-7*dt));
}

void Game::KeyDown(unsigned char raw)
{
    unsigned char key=static_cast<unsigned char>(std::tolower(raw));
    if(keys[key]) return;
    keys[key]=true;
    if(key==27)
    {
        if(!dialogue.empty()) dialogue.clear();
        else if(journal) journal=false;
        else paused=!paused;
        ClearInput(); return;
    }
    if(key=='\t')
    {
        if(dialogue.empty() && !paused) journal=!journal;
        ClearInput(); return;
    }
    if(key=='e' || key=='\r')
    {
        if(!dialogue.empty()) { dialogue.clear(); return; }
        if(!journal && !paused) Interact();
    }
}
void Game::KeyUp(unsigned char raw) { keys[static_cast<unsigned char>(std::tolower(raw))]=false; }
void Game::SpecialKey(int key)
{
    if(!dialogue.empty()) return;
    if(key==GLUT_KEY_F5) SaveManually();
    if(key==GLUT_KEY_F9) Load(true);
}
void Game::Zoom(int direction) { if(!paused && !journal && dialogue.empty()) zoom=Clamp(zoom-direction,8.5f,17.0f); }

Vec3 Game::InteractionPosition(int id) const
{
    if(id>=0 && id<static_cast<int>(villagers.size())) return villagers[id].position;
    if(id==100 || id==101) return LampPositions[id-100];
    if(id==102) return CluePosition;
    if(id==103) return BoardPosition;
    return Vec3(0,0,-24);
}
std::wstring Game::InteractionName(int id) const
{
    if(id>=0 && id<static_cast<int>(villagers.size())) return villagers[id].name;
    if(id==100 || id==101) return state.lamps[id-100] ? L"복구된 순찰등" : L"꺼진 순찰등 · 수리";
    if(id==102) return L"공명 흔적 · 조사";
    if(id==103) return L"마을 안내판";
    return L"북쪽 경계 표지";
}
int Game::NearestInteraction() const
{
    int nearest=-1; float distance=2.15f;
    auto consider=[&](int id)
    {
        float d=GroundDistance(state.player,InteractionPosition(id));
        if(d<distance) { distance=d; nearest=id; }
    };
    for(int i=0;i<static_cast<int>(villagers.size());++i) consider(i);
    for(int i=100;i<=104;++i) consider(i);
    return nearest;
}
void Game::Say(const std::wstring& who,const std::wstring& message)
{
    speaker=who; dialogue=message; ClearInput();
}
void Game::Interact()
{
    int id=NearestInteraction();
    if(id<0) return;
    TutorialState next=state;
    if(id==0)
    {
        if(state.completed) Say(L"리아",L"순찰등은 잘 버티고 있어. 그 공명 흔적은 따로 살펴볼게. 남은 길도 천천히 돌아봐. 네가 고친 불빛은 그대로 남아 있을 거야.");
        else if(state.accepted && Ready(state))
        {
            next.completed=true;
            if(Commit(next)) Say(L"리아",L"두 순찰등도, 북쪽의 울림도 확인했구나. 고마워. 작은 정비 표식을 챙겨 둬. 오늘의 발견은 기록해 두었어.\n\n[의뢰 완료: 꺼진 불빛, 남은 울림 / 기념 정비 표식 획득]");
        }
        else if(!state.accepted)
        {
            next.accepted=true;
            if(Commit(next)) Say(L"리아",Ready(state)
                ? L"벌써 순찰등 둘과 북쪽 공명 흔적까지 살펴봤구나. 네가 먼저 한 일을 기록했어. 다시 말해 주면 정리를 마칠게."
                : L"숲 가장자리의 순찰등 둘을 고치고, 북쪽 폐종대의 울림을 살펴봐 줄래? 순서는 상관없어. 이미 한 일은 다시 하지 않아도 돼.\n\n지금은 퍼지는 기색이 없으니 다른 길도 둘러보고 와. TAB으로 발견 기록을 확인할 수 있어.");
        }
        else Say(L"리아",L"서쪽과 동쪽 순찰등, 그리고 북쪽 폐종대의 공명 흔적을 살펴봐 줘. 어느 쪽부터 가도 좋아. 장비는 준비되어 있으니 별도 재료는 필요 없어.");
    }
    else if(id>=100 && id<=101)
    {
        int index=id-100;
        if(state.lamps[index]) Say(L"순찰등",L"불빛이 안정적으로 돌아왔다. 희미한 온기가 안개 사이에 남아 있다.");
        else
        {
            next.lamps[index]=true;
            if(Commit(next)) Say(L"순찰등 수리",L"풀린 접점을 조이고 등심을 맞췄다. 주황빛이 길 위로 번진다.\n\n발견과 수리 상태를 저장했다. 리아를 아직 만나지 않았어도 이 일은 인정된다.");
        }
    }
    else if(id==102)
    {
        if(!state.clue) { next.clue=true; if(!Commit(next)) return; }
        Say(L"폐종대의 공명 흔적",L"종은 멎었지만 결정 사이에는 일정한 박자가 남아 있다. 손을 가까이 대자 자신에게만 선명한 울림이 전해진다.\n\n결정은 가져가지 않고 위치와 반응을 기록했다.");
    }
    else if(id==103) Say(L"마을 안내판",L"에른하임 · 정비 골목 / 광장 / 숲 가장자리\n\nWASD 이동 · SPACE 누른 채 빠르게 걷기 · E 대화/조사\nTAB 기록 · 휠 확대/축소 · F5 저장 · F9 불러오기\n\n첫 목적지는 자유다. 리아는 광장 서쪽, 순찰등은 숲의 서쪽과 동쪽, 공명 흔적은 가장 북쪽에 있다.");
    else if(id==104) Say(L"북쪽 경계 표지",L"이 너머의 지역은 이번 프로토타입에 포함되지 않는다. 옆길로 돌아 마을을 더 둘러볼 수 있다.");
    else Say(villagers[id].name,villagers[id].greeting);
}

bool Game::Store(const TutorialState& candidate)
{
    if(savePath.empty()) return false;
    std::ostringstream data; data.imbue(std::locale::classic());
    data << "GRAY_DAWN_TUTORIAL 1\n" << std::setprecision(9) << candidate.player.x << ' ' << candidate.player.z << '\n'
        << candidate.accepted << ' ' << candidate.completed << ' ' << candidate.lamps[0] << ' ' << candidate.lamps[1] << ' ' << candidate.clue << '\n';
    std::string bytes=data.str(); std::wstring temporary=savePath+L".tmp";
    HANDLE file=CreateFileW(temporary.c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(file==INVALID_HANDLE_VALUE) return false;
    DWORD written=0;
    bool okay=WriteFile(file,bytes.data(),static_cast<DWORD>(bytes.size()),&written,nullptr)!=FALSE;
    okay=okay && written==bytes.size();
    if(okay) okay=FlushFileBuffers(file)!=FALSE;
    CloseHandle(file);
    if(okay) okay=MoveFileExW(temporary.c_str(),savePath.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=FALSE;
    if(!okay) DeleteFileW(temporary.c_str());
    return okay;
}
bool Game::Commit(const TutorialState& candidate)
{
    if(!Store(candidate))
    {
        Say(L"저장 오류",L"진행 상태를 저장하지 못해 이번 행동을 확정하지 않았습니다. 로컬 저장 폴더의 쓰기 권한과 디스크 공간을 확인하고 다시 시도하세요."); return false;
    }
    state=candidate; toast=L"발견과 월드 상태를 저장했습니다."; toastTime=3; return true;
}
void Game::SaveManually()
{
    toast=Store(state) ? L"현재 위치와 발견 기록을 저장했습니다." : L"저장 실패: 폴더 권한과 디스크 공간을 확인하세요."; toastTime=5;
}
bool Game::Load(bool announce)
{
    if(savePath.empty()) return false;
    std::ifstream file(savePath.c_str()); file.imbue(std::locale::classic());
    std::string magic,extra; int version=0,accepted=0,completed=0,a=0,b=0,clue=0;
    TutorialState candidate;
    bool okay=static_cast<bool>(file >> magic >> version >> candidate.player.x >> candidate.player.z >> accepted >> completed >> a >> b >> clue);
    okay=okay && magic=="GRAY_DAWN_TUTORIAL" && version==1 && !(file >> extra);
    okay=okay && (accepted==0 || accepted==1) && (completed==0 || completed==1)
        && (a==0 || a==1) && (b==0 || b==1) && (clue==0 || clue==1);
    candidate.accepted=accepted!=0; candidate.completed=completed!=0;
    candidate.lamps[0]=a!=0; candidate.lamps[1]=b!=0; candidate.clue=clue!=0;
    okay=okay && std::isfinite(candidate.player.x) && std::isfinite(candidate.player.z) && CanStand(candidate.player);
    okay=okay && (!candidate.completed || (candidate.accepted && Ready(candidate)));
    if(okay) { state=candidate; camera=state.player+Vec3(0,0.6f,0); ClearInput(); }
    if(announce) { toast=okay ? L"저장한 위치와 월드 상태를 복원했습니다." : L"유효한 저장 파일이 없습니다. 현재 상태를 유지합니다."; toastTime=5; }
    return okay;
}

void Game::Draw(Renderer& r)
{
    bool lit[3]={state.lamps[0],state.lamps[1],true};
    r.BeginWorld(camera,zoom,LampPositions,lit); DrawWorld(r); r.EndWorld();
    r.BeginHud(); DrawHud(r); r.EndHud();
}
void Game::DrawWorld(Renderer& r)
{
    r.Box(Vec3(0,-0.35f,0),Vec3(54,0.7f,54),Color(0.24f,0.30f,0.27f));
    // Flat tile patches and interconnected roads; all movement remains in 3D XZ.
    for(int z=-25;z<=25;z+=2)
        for(int x=-25;x<=25;x+=2)
        {
            float noise=(std::sin(x*3.1f+z*7.3f)+1)*0.018f;
            r.Box(Vec3(float(x),0.008f,float(z)),Vec3(1.96f,0.014f,1.96f),Color(0.23f+noise,0.29f+noise,0.25f+noise));
        }
    Color road(0.40f,0.39f,0.33f);
    r.Box(Vec3(0,0.035f,0),Vec3(4.5f,0.035f,48),road);
    r.Box(Vec3(0,0.04f,0),Vec3(46,0.035f,3.4f),road);
    for(int side=-1;side<=1;side+=2)
    {
        r.Box(Vec3(float(side)*9,0.033f,-1),Vec3(2.7f,0.03f,30),road);
        r.Box(Vec3(0,0.038f,float(side)*9),Vec3(20,0.03f,2.7f),road);
    }
    r.Box(Vec3(0,0.04f,-15),Vec3(20,0.03f,2.6f),road);
    r.Disc(Vec3(0,0.065f,0),4.2f,Color(0.43f,0.43f,0.37f));
    for(int i=0;i<28;++i)
    {
        float a=i*6.28318f/28;
        r.Box(Vec3(std::cos(a)*3.7f,0.08f,std::sin(a)*3.7f),Vec3(0.35f,0.05f,0.35f),Color(0.51f,0.50f,0.42f));
    }
    // Village well, stone basin and still water.
    r.Box(Vec3(0,0.38f,0),Vec3(1.8f,0.7f,1.8f),Color(0.34f,0.38f,0.36f));
    r.Box(Vec3(0,0.74f,0),Vec3(1.5f,0.035f,1.5f),Color(0.16f,0.32f,0.34f),0.1f);
    r.Box(Vec3(-1,1.25f,0),Vec3(0.15f,2.5f,0.15f),Color(0.27f,0.24f,0.20f));
    r.Box(Vec3(1,1.25f,0),Vec3(0.15f,2.5f,0.15f),Color(0.27f,0.24f,0.20f));
    r.Roof(Vec3(0,2.4f,0),2.8f,2.1f,0.8f,Color(0.25f,0.30f,0.28f));

    // Market awnings and low benches give the plaza a lived-in silhouette.
    for(int i=0;i<2;++i)
    {
        Vec3 stall=StallPositions[i];
        r.Box(stall+Vec3(0,0.72f,0),Vec3(2.2f,0.18f,1.1f),Color(0.39f,0.31f,0.22f));
        for(int side=-1;side<=1;side+=2)
            r.Box(stall+Vec3(side*0.95f,1.25f,0),Vec3(0.09f,2.5f,0.09f),Color(0.34f,0.28f,0.21f));
        r.Roof(stall+Vec3(0,2.3f,0),2.7f,1.8f,0.35f,i==0 ? Color(0.50f,0.30f,0.25f) : Color(0.34f,0.44f,0.38f));
        for(int item=0;item<4;++item)
            r.Box(stall+Vec3(-0.7f+item*0.45f,0.91f,0),Vec3(0.28f,0.23f,0.38f),Color(0.61f,0.49f,0.28f));
    }
    for(int i=0;i<2;++i)
    {
        Vec3 p=BenchPositions[i];
        r.Box(p+Vec3(0,0.45f,0),Vec3(1.8f,0.13f,0.60f),Color(0.36f,0.30f,0.22f));
        r.Box(p+Vec3(-0.65f,0.20f,0),Vec3(0.14f,0.4f,0.5f),Color(0.27f,0.25f,0.20f));
        r.Box(p+Vec3(0.65f,0.20f,0),Vec3(0.14f,0.4f,0.5f),Color(0.27f,0.25f,0.20f));
    }

    for(const auto& h:houses)
    {
        Vec3 delta=h.center-state.player;
        bool obscures=delta.x+delta.z>0 && delta.x+delta.z<14 && std::abs(delta.x-delta.z)<h.size.x+h.size.z;
        float alpha=obscures ? 0.24f : 1.0f;
        Color wall=WithAlpha(h.walls,alpha), roof=WithAlpha(h.roof,alpha);
        r.Box(h.center+Vec3(0,h.size.y/2,0),h.size,wall);
        r.Box(h.center+Vec3(0,0.22f,0),Vec3(h.size.x+0.25f,0.44f,h.size.z+0.25f),WithAlpha(Color(0.29f,0.32f,0.31f),alpha));
        r.Roof(h.center+Vec3(0,h.size.y,0),h.size.x+0.9f,h.size.z+0.9f,1.65f,roof);
        r.Box(h.center+Vec3(-h.size.x*0.26f,h.size.y+1.2f,0),Vec3(0.65f,1.7f,0.65f),WithAlpha(Color(0.31f,0.30f,0.26f),alpha));
        for(int side=-1;side<=1;side+=2)
        {
            Vec3 window=h.center+Vec3(float(side)*h.size.x*0.29f,1.75f,h.size.z/2+0.02f);
            r.Box(window,Vec3(0.88f,0.95f,0.06f),WithAlpha(Color(0.91f,0.60f,0.26f),alpha),0.8f);
            r.Box(window+Vec3(0,0,0.04f),Vec3(0.07f,1,0.05f),WithAlpha(Color(0.22f,0.25f,0.23f),alpha));
            r.Box(window+Vec3(0,0,0.04f),Vec3(0.92f,0.07f,0.05f),WithAlpha(Color(0.22f,0.25f,0.23f),alpha));
        }
        r.Box(h.center+Vec3(0,0.95f,h.size.z/2+0.04f),Vec3(0.95f,1.9f,0.10f),WithAlpha(Color(0.24f,0.25f,0.22f),alpha));
        r.Box(h.center+Vec3(0,0.16f,h.size.z/2+0.5f),Vec3(1.4f,0.3f,0.8f),wall);
    }
    for(size_t i=0;i<trees.size();++i)
    {
        Vec3 p=trees[i]; float h=3.4f+float(i%4)*0.35f;
        Vec3 delta=p-state.player;
        float alpha=(delta.x+delta.z>0 && delta.x+delta.z<9 && std::abs(delta.x-delta.z)<3) ? 0.22f : 1;
        r.Disc(p+Vec3(0,0.028f,0),1.25f,Color(0.16f,0.21f,0.18f));
        r.Box(p+Vec3(0,0.8f,0),Vec3(0.30f,1.6f,0.30f),WithAlpha(Color(0.26f,0.25f,0.21f),alpha));
        r.Cone(p+Vec3(0,0.9f,0),1.45f,h*0.70f,WithAlpha(Color(0.16f,0.27f,0.24f),alpha));
        r.Cone(p+Vec3(0,1.8f,0),1.15f,h*0.65f,WithAlpha(Color(0.20f,0.31f,0.27f),alpha));
    }
    // Boundary stones make the prototype's physical limits visible.
    for(int i=-24;i<=24;i+=3)
        for(int side=-1;side<=1;side+=2)
        {
            r.Box(Vec3(float(i),0.28f,side*25.0f),Vec3(0.75f,0.65f,0.7f),Color(0.35f,0.39f,0.35f));
            r.Box(Vec3(side*25.0f,0.28f,float(i)),Vec3(0.75f,0.65f,0.7f),Color(0.35f,0.39f,0.35f));
        }
    for(int i=0;i<3;++i)
    {
        Vec3 p=LampPositions[i]; bool lit=i==2 || state.lamps[i];
        r.Box(Vec3(p.x,1.3f,p.z),Vec3(0.17f,2.6f,0.17f),Color(0.23f,0.25f,0.23f));
        r.Box(p,Vec3(0.43f,0.55f,0.43f),lit ? Color(1,0.65f,0.27f) : Color(0.21f,0.27f,0.29f),lit ? 1.0f : 0);
        r.Roof(p+Vec3(0,0.30f,0),0.75f,0.75f,0.35f,Color(0.23f,0.27f,0.26f));
        if(i<2) r.Ring(Vec3(p.x,0.09f,p.z),0.85f,0.06f,lit ? Teal : Gold,0.7f);
    }
    r.Box(CluePosition+Vec3(0,0.3f,0),Vec3(2.0f,0.6f,1.4f),Color(0.32f,0.37f,0.35f));
    r.Box(CluePosition+Vec3(-0.85f,1.3f,0),Vec3(0.23f,2.6f,0.25f),Color(0.26f,0.28f,0.25f));
    r.Box(CluePosition+Vec3(0.85f,1.3f,0),Vec3(0.23f,2.6f,0.25f),Color(0.26f,0.28f,0.25f));
    r.Box(CluePosition+Vec3(0,2.6f,0),Vec3(2.0f,0.25f,0.25f),Color(0.26f,0.28f,0.25f));
    for(int i=0;i<5;++i)
    {
        float a=i*1.2566f;
        r.Cone(CluePosition+Vec3(std::cos(a)*0.50f,0.60f,std::sin(a)*0.38f),0.19f,0.7f+0.18f*std::sin(time*2+i),Teal,5,0.7f);
    }
    r.Ring(CluePosition+Vec3(0,0.08f,0),1.35f+std::sin(time*2)*0.08f,0.04f,Teal,0.8f);
    for(int id=103;id<=104;++id)
    {
        Vec3 p=InteractionPosition(id);
        r.Box(p+Vec3(0,0.75f,0),Vec3(0.15f,1.5f,0.15f),Color(0.29f,0.26f,0.21f));
        r.Box(p+Vec3(0,1.5f,0),Vec3(1.4f,0.85f,0.15f),Color(0.45f,0.39f,0.28f));
    }
    // Airborne motes: decorative, no collision or gameplay significance.
    for(int i=0;i<35;++i)
    {
        float t=time*0.14f+i*2.4f;
        Vec3 p(std::sin(t*0.47f+i)*21,0.8f+std::sin(t+i)*0.4f,std::cos(t*0.32f+i*3)*21);
        r.Box(p,Vec3(0.035f,0.035f,0.035f),Color(0.68f,0.76f,0.63f),0.6f);
    }
    for(const auto& v:villagers) Person(r,v.position,v.coat,v.walks ? time*3+v.phase : 0,false,Vec3(0,0,1));
    r.Ring(state.player+Vec3(0,0.10f,0),0.59f,0.06f,Teal,0.6f);
    Person(r,state.player,Color(0.24f,0.48f,0.48f),walkCycle,true,facing);
    int nearestId=NearestInteraction();
    if(nearestId>=0)
    {
        Vec3 p=InteractionPosition(nearestId); p.y=0.12f;
        r.Ring(p,0.70f,0.055f,Gold,0.8f);
        r.Cone(p+Vec3(0,2.3f+std::sin(time*3)*0.08f,0),0.12f,0.24f,Gold,4,0.8f);
    }
}

void Game::DrawHud(Renderer& r)
{
    r.Panel(30,28,420,108,Ink); r.Panel(30,28,4,108,Gold);
    r.Text(52,40,L"회색 새벽",30,Paper);
    std::wstring area=state.player.z<-10 ? L"숲 가장자리" : state.player.x<-9 ? L"정비 골목" : L"에른하임 광장";
    r.Text(53,86,area+L"  /  새벽 · 튜토리얼",18,Gold);

    r.Panel(1130,28,440,235,Ink);
    r.Text(1153,44,L"꺼진 불빛, 남은 울림",24,Gold);
    r.Text(1153,84,state.completed ? L"의뢰 완료 · 자유 탐험" : state.accepted ? L"자유로운 순서로 조사 후 리아에게 보고" : L"광장의 리아와 대화하거나 먼저 탐험하세요",17,Paper,390);
    auto check=[&](int y,bool done,const wchar_t* text)
    { r.Text(1153,float(y),(done ? L"[완료] " : L"[   ] ")+std::wstring(text),18,done ? Teal : Paper,390); };
    check(129,state.lamps[0],L"서쪽 순찰등 복구"); check(163,state.lamps[1],L"동쪽 순찰등 복구"); check(197,state.clue,L"북쪽 폐종대의 공명 조사");

    // A compact isometric map with shared projection for roads, homes and markers.
    r.Panel(1370,292,200,180,Ink); r.Text(1382,300,L"주변 지도",15,Gold);
    auto map=[&](Vec3 p,Color color,float size)
    {
        float x=1470+(p.x-p.z)*1.7f, y=390+(p.x+p.z)*0.95f;
        r.Panel(x-size/2,y-size/2,size,size,color);
    };
    for(int i=-22;i<=22;++i)
    {
        map(Vec3(0,0,float(i)),Color(0.33f,0.37f,0.33f),2);
        map(Vec3(float(i),0,0),Color(0.33f,0.37f,0.33f),2);
    }
    for(const auto& h:houses) map(h.center,Color(0.51f,0.48f,0.39f),6);
    for(int i=0;i<2;++i) map(LampPositions[i],state.lamps[i] ? Teal : Gold,5);
    map(CluePosition,Teal,5); map(villagers[0].position,Gold,6); map(state.player,Paper,7);

    r.Panel(30,842,1540,36,Ink);
    r.Text(49,849,L"WASD 이동   SPACE 빠르게 걷기   E 상호작용   TAB 기록   휠 확대/축소   F5 저장   F9 불러오기   ESC 일시정지",17,Paper,1500);
    int id=NearestInteraction();
    if(id>=0 && dialogue.empty() && !journal && !paused)
    {
        r.Panel(540,770,520,48,Ink); r.Text(563,779,L"[ E ]  "+InteractionName(id),22,Gold,475);
    }
    if(toastTime>0 && dialogue.empty() && !journal && !paused)
    {
        r.Panel(315,151,770,56,Ink); r.Text(335,164,toast,18,Paper,730);
    }
    if(!dialogue.empty())
    {
        r.Panel(245,550,1110,280,Ink); r.Panel(245,550,4,280,Gold);
        r.Text(274,568,speaker,24,Gold); r.Text(274,610,dialogue,21,Paper,1048);
        r.Text(1100,795,L"E / ENTER 닫기",17,Teal,240);
    }
    if(journal)
    {
        r.Panel(0,0,1600,900,Color(0.02f,0.04f,0.05f,0.7f)); r.Panel(300,150,1000,590,Ink);
        r.Text(338,180,L"발견 기록 · 꺼진 불빛, 남은 울림",30,Gold,920);
        r.Text(338,240,L"숲 가장자리의 순찰등을 복구하고, 북쪽 폐종대의 공명을 조사한다.\n의뢰 전 발견도 인정되며, 조사 순서와 이동 경로는 자유다.",22,Paper,920);
        r.Text(338,340,std::wstring(state.lamps[0] ? L"[완료]" : L"[미발견]")+L" 서쪽 순찰등  ·  숲 서쪽 길",22,state.lamps[0] ? Teal : Paper,920);
        r.Text(338,388,std::wstring(state.lamps[1] ? L"[완료]" : L"[미발견]")+L" 동쪽 순찰등  ·  숲 동쪽 길",22,state.lamps[1] ? Teal : Paper,920);
        r.Text(338,436,std::wstring(state.clue ? L"[완료]" : L"[미발견]")+L" 공명 흔적  ·  가장 북쪽의 폐종대",22,state.clue ? Teal : Paper,920);
        std::wstring status=state.completed ? L"보고 완료. 기념 정비 표식을 받았다. 남은 마을을 자유롭게 탐험할 수 있다."
            : state.accepted ? (Ready(state) ? L"조사를 마쳤다. 광장 서쪽의 리아에게 보고하자." : L"리아의 의뢰를 받았다. 남은 장소를 원하는 순서로 살펴보자.")
            : L"광장 서쪽에서 리아를 만날 수 있다. 만나기 전에 조사해도 기록은 남는다.";
        r.Text(338,516,status,22,Gold,920);
        r.Text(338,627,L"상호작용 시 자동 저장 · F5 현재 위치 저장 · F9 불러오기\nTAB / ESC 닫기",19,Paper,920);
    }
    if(paused)
    {
        r.Panel(0,0,1600,900,Color(0.02f,0.04f,0.05f,0.65f)); r.Panel(490,310,620,260,Ink);
        r.Text(535,345,L"잠시 쉬어가기",32,Gold,530);
        r.Text(535,410,L"ESC 계속하기\nF5 저장 / F9 불러오기\n종료하려면 창을 닫으세요.",23,Paper,530);
    }
}
