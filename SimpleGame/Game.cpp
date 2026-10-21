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
    const Vec3 WorkshopKeeper(-1.6f,0,-2.4f), WorkshopExit(6.0f,0,2.4f);
    const Vec3 WorkshopBench(2.5f,0,-4.0f), WorkshopStove(-5.4f,0,-3.7f);
    const Vec3 WorkshopBed(-5.3f,0,-0.2f), WorkshopToolbox(-3.7f,0,3.3f);
    const Vec3 WorkshopCabinet(-1.9f,0,-4.5f), WorkshopClient(2.0f,0,0.2f);
    const Vec3 WorkshopDoor(-14,0,8.2f), TownArrival(-14,0,8.8f);
    const Vec3 WorkshopLights[3] = { Vec3(-5.2f,1.5f,-3.5f),Vec3(-1.4f,2.6f,-4.4f),Vec3(3.0f,2.8f,-4.8f) };
    const Color Ink(0.055f,0.085f,0.105f,0.94f), Paper(0.88f,0.89f,0.83f), Gold(0.92f,0.71f,0.39f), Teal(0.42f,0.84f,0.78f);
    bool Ready(const TutorialState& s) { return s.lamps[0] && s.lamps[1] && s.clue; }
    float GroundDistance(Vec3 a, Vec3 b) { a.y=b.y=0; return Length(a-b); }
    Color WithAlpha(Color c,float a) { c.a=a; return c; }

    void Person(Renderer& r,Vec3 p,Color coat,float step,bool player,Vec3 facing)
    {
        r.Disc(p+Vec3(0,0.025f,0),0.43f,Color(0.095f,0.13f,0.13f));
        facing=Normalize(facing);
        Vec3 side=Normalize(Cross(facing,Vec3(0,1,0)));
        Color skin(0.76f,0.60f,0.46f), leather(0.20f,0.18f,0.16f), hair(0.17f,0.15f,0.14f);
        for(int i=0;i<2;++i)
        {
            float sign=i ? 1.0f : -1.0f;
            Vec3 hip=p+side*(0.13f*sign)+Vec3(0,0.63f,0);
            Vec3 foot=p+side*(0.14f*sign)+facing*(std::sin(step)*0.17f*sign);
            r.Cylinder(hip,foot+Vec3(0,0.15f,0),0.10f,Color(0.24f,0.25f,0.23f));
            r.Ellipsoid(foot+facing*0.045f+Vec3(0,0.12f,0),Vec3(0.12f,0.12f,0.18f),leather);
            Vec3 shoulder=p+side*(0.30f*sign)+Vec3(0,1.08f,0);
            Vec3 hand=p+side*(0.36f*sign)+facing*(-std::sin(step)*0.12f*sign)+Vec3(0,0.63f,0);
            r.Ellipsoid(shoulder,Vec3(0.14f,0.17f,0.14f),coat);
            r.Cylinder(shoulder,hand,0.105f,coat);
            r.Ellipsoid(hand,Vec3(0.10f,0.12f,0.10f),skin);
        }
        r.Ellipsoid(p+Vec3(0,0.69f,0),Vec3(0.32f,0.25f,0.25f),coat);
        r.Ellipsoid(p+Vec3(0,0.96f,0),Vec3(0.29f,0.37f,0.23f),coat);
        r.Torus(p+Vec3(0,0.73f,0),Vec3(0,1,0),0.27f,0.045f,leather);
        r.Cylinder(p+Vec3(0,1.15f,0),p+Vec3(0,1.36f,0),0.10f,skin);
        r.Ellipsoid(p+Vec3(0,1.49f,0),Vec3(0.235f,0.28f,0.225f),skin);
        r.Ellipsoid(p-facing*0.035f+Vec3(0,1.67f,0),Vec3(0.246f,0.15f,0.235f),hair);
        for(int sign=-1;sign<=1;sign+=2)
            r.Ellipsoid(p+facing*0.207f+side*(sign*0.082f)+Vec3(0,1.53f,0),Vec3(0.030f,0.035f,0.030f),Color(0.10f,0.13f,0.13f));
        r.Ellipsoid(p+facing*0.24f+Vec3(0,1.45f,0),Vec3(0.055f,0.065f,0.055f),skin);
        r.Torus(p+Vec3(0,1.24f,0),Vec3(0,1,0),0.17f,0.07f,player ? Gold : Color(0.45f,0.39f,0.31f));
        if(player)
        {
            r.Ellipsoid(p-facing*0.13f+Vec3(0,1.10f,0),Vec3(0.34f,0.19f,0.26f),Color(0.29f,0.39f,0.35f));
            r.Ellipsoid(p+side*0.30f+Vec3(0,0.79f,0),Vec3(0.12f,0.22f,0.13f),leather);
            r.Ellipsoid(p+facing*0.24f+Vec3(0,1.15f,0),Vec3(0.055f,0.065f,0.055f),Teal,0.6f);
        }
    }

    void Cog(Renderer& r,Vec3 center,float radius,float angle,Color metal)
    {
        r.Torus(center,Vec3(0,0,1),radius*0.75f,radius*0.12f,metal);
        r.Cylinder(center-Vec3(0,0,0.10f),center+Vec3(0,0,0.10f),radius*0.18f,metal);
        for(int i=0;i<12;++i)
        {
            float a=angle+i*6.2831853f/12;
            Vec3 radial(std::cos(a),std::sin(a),0);
            r.Box(center+radial*(radius*0.91f),Vec3(radius*0.22f,radius*0.22f,0.16f),metal);
            if(i%3==0) r.Cylinder(center,center+radial*(radius*0.72f),radius*0.055f,metal);
        }
    }

    void Resonator(Renderer& r,Vec3 base,float scale,float time,float alpha=1)
    {
        Color bronze=WithAlpha(Color(0.56f,0.39f,0.20f),alpha), iron=WithAlpha(Color(0.22f,0.29f,0.28f),alpha);
        Vec3 center=base+Vec3(0,1.35f*scale,0);
        r.Cylinder(base,base+Vec3(0,0.28f*scale,0),0.85f*scale,iron);
        r.Cylinder(base+Vec3(0,0.25f*scale,0),center,0.16f*scale,bronze);
        r.Ellipsoid(center,Vec3(0.28f,0.53f,0.28f)*scale,WithAlpha(Teal,alpha),0.9f);
        r.Torus(center,Vec3(0,1,0),0.66f*scale,0.055f*scale,bronze);
        r.Torus(center,Normalize(Vec3(std::sin(time*0.5f),0.25f,std::cos(time*0.5f))),0.56f*scale,0.035f*scale,WithAlpha(Teal,alpha),0.7f);
        for(int i=0;i<3;++i)
        {
            float a=i*6.2831853f/3;
            Vec3 arm(std::cos(a)*0.60f*scale,0,std::sin(a)*0.60f*scale);
            r.Cylinder(base+arm+Vec3(0,0.25f*scale,0),center+arm+Vec3(0,0.25f*scale,0),0.055f*scale,bronze);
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
            savePath=directory+L"\\tutorial_v3.sav";
    }
    Load(false); camera=state.player+Vec3(0,0.6f,0);
    toast=state.inWorkshop ? TutorialObjective()
        : L"에른하임 · 의뢰의 조사 순서와 이동 경로는 자유입니다."; toastTime=8;
}

bool Game::CanStand(const Vec3& p,bool workshop) const
{
    const float radius=0.32f;
    if(workshop)
    {
        if(std::abs(p.x)>6.4f || p.z<-4.8f || p.z>4.9f) return false;
        auto blocked=[&](Vec3 center,float halfX,float halfZ)
        { return std::abs(p.x-center.x)<halfX+radius && std::abs(p.z-center.z)<halfZ+radius; };
        if(blocked(WorkshopBench,2.9f,0.7f) || blocked(WorkshopBed,1.05f,1.6f)
            || blocked(WorkshopToolbox,0.8f,0.5f) || blocked(WorkshopCabinet,1.55f,0.65f)
            || blocked(Vec3(5.6f,0,-1.9f),0.55f,0.80f)) return false;
        if(GroundDistance(p,WorkshopStove)<0.95f) return false;
        return true;
    }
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
        Vec3 previousPosition=state.player;
        facing=direction;
        Vec3 next=state.player+Vec3(direction.x*speed*dt,0,0);
        if(CanStand(next,state.inWorkshop)) state.player=next;
        next=state.player+Vec3(0,0,direction.z*speed*dt);
        if(CanStand(next,state.inWorkshop)) state.player=next;
        walkCycle+=dt*speed*3;
        if(state.inWorkshop && state.tutorialStage==0)
        {
            walkedDistance+=GroundDistance(previousPosition,state.player);
            if(walkedDistance>=1.2f)
            {
                TutorialState next=state; next.tutorialStage=1;
                if(Commit(next)) { toast=TutorialObjective(); toastTime=6; }
            }
        }
    }
    if(state.inWorkshop && state.tutorialStage==3)
    {
        clientArrivalTime+=dt;
        if(clientArrivalTime>=5.0f)
        {
            TutorialState next=state; next.tutorialStage=4;
            if(Commit(next)) { toast=L"리아가 정비소를 찾아왔습니다. 가까이에서 E로 대화하세요."; toastTime=7; }
        }
    }
    for(auto& v:villagers)
    {
        if(state.inWorkshop || !v.walks) continue;
        Vec3 p=v.home+Vec3(std::sin(time*0.32f+v.phase)*0.85f,0,std::cos(time*0.25f+v.phase)*0.65f);
        if(CanStand(p,false) && GroundDistance(p,state.player)>0.8f) v.position=p;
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
        if(!dialogue.empty()) { dialogue.clear(); dialoguePages.clear(); acceptQuestAfterDialogue=false; }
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
        if(!dialogue.empty()) { AdvanceDialogue(); return; }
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

Vec3 Game::ClientPosition() const
{
    float progress=state.tutorialStage==3 ? Clamp((clientArrivalTime-1.0f)/4.0f,0,1) : 1;
    return WorkshopExit+(WorkshopClient-WorkshopExit)*progress;
}
std::wstring Game::TutorialObjective() const
{
    switch(state.tutorialStage)
    {
    case 0: return L"WASD로 침대 앞의 중앙 공간을 걸어 보세요.";
    case 1: return L"침대 앞 공구함 가까이에서 E로 공구를 챙기세요.";
    case 2: return L"창 아래 작업대에서 E로 작은 장치의 접점을 맞추세요.";
    case 3: return L"누군가 정비소를 찾아옵니다. 잠시 주변을 살펴보세요.";
    case 4: return L"찾아온 리아에게 다가가 E로 이야기를 나누세요.";
    default: return state.completed ? L"일을 마쳤습니다. 마을과 정비소를 자유롭게 둘러보세요."
        : L"밖으로 나가 자유롭게 조사하고, 같은 의뢰인인 리아에게 보고하세요.";
    }
}
Vec3 Game::InteractionPosition(int id) const
{
    if(id==200) return WorkshopKeeper;
    if(id==201) return WorkshopBench;
    if(id==202) return WorkshopStove;
    if(id==203) return WorkshopExit;
    if(id==204) return WorkshopToolbox;
    if(id==205) return ClientPosition();
    if(id==206) return WorkshopBed;
    if(id==105) return WorkshopDoor;
    if(id>=0 && id<static_cast<int>(villagers.size())) return villagers[id].position;
    if(id==100 || id==101) return LampPositions[id-100];
    if(id==102) return CluePosition;
    if(id==103) return BoardPosition;
    return Vec3(0,0,-24);
}
std::wstring Game::InteractionName(int id) const
{
    if(id==200) return L"정비소 담당자 · 이야기";
    if(id==201) return state.tutorialStage==2 ? L"작업대 · 접점 조절하기" : L"창 아래 작업대 · 조사";
    if(id==202) return L"난로와 주전자";
    if(id==203) return L"정비소 문 · 마을로 나가기";
    if(id==204) return state.tutorialStage<2 ? L"공구함 · 공구 챙기기" : L"공구함";
    if(id==205) return state.tutorialStage==3 ? L"리아 · 들어오는 중" : L"리아 · 대화";
    if(id==206) return L"침대와 생활 공간";
    if(id==105) return L"정비소 · 안으로 들어가기";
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
    if(state.inWorkshop)
    {
        for(int i=200;i<=206;++i)
        {
            if(i==205 && (state.villageEntered || state.tutorialStage<3 || (state.tutorialStage==3 && clientArrivalTime<1))) continue;
            consider(i);
        }
    }
    else
    {
        // The keeper is inside the workshop, rather than duplicated outdoors.
        for(int i=0;i<static_cast<int>(villagers.size());++i) if(i!=1) consider(i);
        for(int i=100;i<=105;++i) consider(i);
    }
    return nearest;
}
void Game::Say(const std::wstring& who,const std::wstring& message)
{
    speaker=who; dialogue=message; dialoguePages.clear(); dialoguePage=0;
    acceptQuestAfterDialogue=false; ClearInput();
}
void Game::AdvanceDialogue()
{
    if(dialoguePage+1<dialoguePages.size())
    {
        dialogue=dialoguePages[++dialoguePage]; return;
    }
    bool accept=acceptQuestAfterDialogue;
    dialogue.clear(); dialoguePages.clear(); acceptQuestAfterDialogue=false;
    if(accept)
    {
        TutorialState next=state; next.tutorialStage=5; next.introductionDone=true; next.accepted=true;
        if(Commit(next)) { toast=L"리아의 의뢰를 받았습니다. 문에서 E로 나가면 마을을 자유롭게 탐험할 수 있습니다."; toastTime=7; }
    }
}
void Game::Interact()
{
    int id=NearestInteraction();
    if(id<0) return;
    TutorialState next=state;
    if(id==200)
    {
        if(!state.introductionDone) Say(L"정비소 담당자",state.tutorialStage<2
            ? L"좋은 아침이야. 몸부터 좀 풀고, 침대 앞 공구함에서 공구를 챙겨 와. 창 아래 작은 조절기를 같이 살펴보자. 급한 일은 아니야."
            : state.tutorialStage==2 ? L"공구를 챙겼구나. 창 아래 작업대의 조절기 접점을 맞춰 봐. 순찰등에도 쓰는 부품이라 익혀 두면 도움이 될 거야."
            : L"수리는 잘 끝났어. 저기 누가 오는 것 같구나. 손님이 할 이야기를 들어 보자.");
        else Say(L"정비소 담당자",state.completed ? L"불빛이 돌아온 게 여기서도 보이는구나. 수고했어. 난로 옆에서 쉬었다가 작업대도 천천히 둘러봐."
            : L"리아가 말한 등불도 방금 만져 본 조절기와 비슷해. 공구는 준비됐으니 어느 길로 갈지 천천히 정해. 일이 끝나면 리아에게 알려 주면 돼.");
    }
    else if(id==201)
    {
        if(state.tutorialStage<2) Say(L"창 아래 작업대",L"작은 조절기의 접점이 느슨하다. 침대 앞 공구함에서 공구를 챙겨 와야 손볼 수 있겠다.");
        else if(state.tutorialStage==2)
        {
            next.tutorialStage=3;
            if(Commit(next))
            {
                clientArrivalTime=0;
                Say(L"정비소 담당자",L"그래, 접점을 그 정도로 맞추면 돼. 잔광도 안정됐구나.\n\n조절기를 내려놓자 창밖으로 낯선 종소리가 희미하게 번진다. 그때 출입문 쪽으로 누군가 다가온다.");
            }
        }
        else Say(L"창 아래 작업대",L"손질한 조절기는 작은 청록빛만 남긴 채 안정되어 있다. 오래된 공구와 도면에는 이곳에서 보낸 일상의 흔적이 묻어 있다.");
    }
    else if(id==202) Say(L"난로와 주전자",L"주전자에서 가느다란 김이 오른다. 장작 냄새와 따뜻한 난롯불이 새벽의 찬 공기를 밀어낸다.");
    else if(id==204)
    {
        if(state.tutorialStage<2)
        {
            next.tutorialStage=2;
            if(Commit(next)) Say(L"공구함",L"작은 렌치와 접점 조절 도구를 챙겼다. 이제 창 아래 작업대에서 E로 조절기를 손볼 수 있다.");
        }
        else Say(L"공구함",L"필요한 공구는 이미 챙겼다. 정돈된 칸 사이로 낡은 금속과 기름 냄새가 남아 있다.");
    }
    else if(id==205)
    {
        if(state.tutorialStage==3) Say(L"리아",L"잠깐 실례할게. 문을 닫고 들어가도 괜찮을까?");
        else if(!state.introductionDone)
        {
            Say(L"리아",L"좋은 아침이에요. 아직 작업 중이었군요. 마을에서 순찰등을 맡기는 사람들에게 여쭤 보니 이곳으로 가 보라고 하더라고요.");
            dialoguePages={dialogue,
                L"밤새 숲 가장자리의 등 둘이 꺼졌어요. 그리고 북쪽 폐종대에서 울리지 않아야 할 종소리가 들렸어요. 방금 이 작은 장치도 같은 박자로 떨리지 않았나요?\n\n지금은 퍼지는 기색이 없으니 서두르지 않아도 돼요.",
                L"등의 조절기를 확인하고, 폐종대에는 어떤 흔적이 남았는지 봐 주실래요? 방금 익힌 공구라면 수리할 수 있을 거예요.\n\n저는 광장에서 주민들을 살피고 있을게요. 어느 길부터 가든 괜찮아요. 돌아오면 제게 직접 이야기해 주세요."};
            acceptQuestAfterDialogue=true;
        }
        else Say(L"리아",L"저는 광장으로 갈게요. 마을의 다른 일들도 둘러보고 오세요. 순찰등과 북쪽 흔적을 다 살피면 제게 알려 주세요.");
    }
    else if(id==206) Say(L"침대와 생활 공간",L"낡은 담요와 접어 둔 옷, 침대 옆의 책과 등불. 이곳은 일하는 곳인 동시에 돌아와 쉴 수 있는 집이다.");
    else if(id==203)
    {
        if(!state.introductionDone) Say(L"정비소 문",TutorialObjective());
        else
        {
            next.inWorkshop=false; next.villageEntered=true; next.player=TownArrival;
            if(Commit(next)) { toast=L"리아는 광장으로 향합니다. 이제 마을과 숲을 원하는 순서로 탐험하세요."; toastTime=6; }
        }
    }
    else if(id==105)
    {
        next.inWorkshop=true; next.player=Vec3(4.8f,0,2.4f); Commit(next);
    }
    else if(id==0)
    {
        if(state.completed) Say(L"리아",L"순찰등은 잘 버티고 있어. 그 공명 흔적은 따로 살펴볼게. 남은 길도 천천히 돌아봐. 네가 고친 불빛은 그대로 남아 있을 거야.");
        else if(state.accepted && Ready(state))
        {
            next.completed=true;
            if(Commit(next)) Say(L"리아",L"두 순찰등도, 북쪽의 울림도 확인했구나. 고마워. 작은 정비 표식을 챙겨 둬. 오늘의 발견은 기록해 두었어.\n\n[의뢰 완료: 꺼진 불빛, 남은 울림 / 기념 정비 표식 획득]");
        }
        else if(!state.accepted) Say(L"리아",L"아까 정비소에서 하던 이야기를 먼저 마칠까요? 제가 들은 이상 징후를 차근차근 설명해 드릴게요.");
        else Say(L"리아",L"정비소에서 말했던 순찰등 둘과 북쪽 폐종대의 흔적을 살펴봐 주세요. 방금 익힌 접점 조절법이 도움이 될 거예요. 저는 여기서 주민들을 살피고 있을게요. 어느 길부터 가도 괜찮아요.");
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
    data << "GRAY_DAWN_TUTORIAL 3\n" << std::setprecision(9) << candidate.player.x << ' ' << candidate.player.z << '\n'
        << candidate.inWorkshop << ' ' << candidate.introductionDone << ' ' << candidate.tutorialStage << ' ' << candidate.villageEntered << '\n'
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
    bool changedScene=state.inWorkshop!=candidate.inWorkshop;
    state=candidate;
    if(changedScene) { camera=state.player+Vec3(0,0.6f,0); ClearInput(); }
    toast=L"발견과 월드 상태를 저장했습니다."; toastTime=3; return true;
}
void Game::SaveManually()
{
    toast=Store(state) ? L"현재 위치와 발견 기록을 저장했습니다." : L"저장 실패: 폴더 권한과 디스크 공간을 확인하세요."; toastTime=5;
}
bool Game::Load(bool announce)
{
    if(savePath.empty()) return false;
    std::ifstream file(savePath.c_str()); file.imbue(std::locale::classic());
    std::string magic,extra; int version=0,accepted=0,completed=0,a=0,b=0,clue=0,inside=0,introduction=0,visited=0;
    TutorialState candidate;
    bool okay=static_cast<bool>(file >> magic >> version >> candidate.player.x >> candidate.player.z >> inside >> introduction >> candidate.tutorialStage >> visited >> accepted >> completed >> a >> b >> clue);
    okay=okay && magic=="GRAY_DAWN_TUTORIAL" && version==3 && !(file >> extra);
    okay=okay && (accepted==0 || accepted==1) && (completed==0 || completed==1)
        && (a==0 || a==1) && (b==0 || b==1) && (clue==0 || clue==1)
        && (inside==0 || inside==1) && (introduction==0 || introduction==1) && (visited==0 || visited==1)
        && candidate.tutorialStage>=0 && candidate.tutorialStage<=5;
    candidate.inWorkshop=inside!=0; candidate.introductionDone=introduction!=0;
    candidate.villageEntered=visited!=0;
    candidate.accepted=accepted!=0; candidate.completed=completed!=0;
    candidate.lamps[0]=a!=0; candidate.lamps[1]=b!=0; candidate.clue=clue!=0;
    okay=okay && std::isfinite(candidate.player.x) && std::isfinite(candidate.player.z) && CanStand(candidate.player,candidate.inWorkshop);
    okay=okay && (candidate.introductionDone==candidate.accepted)
        && (candidate.introductionDone==(candidate.tutorialStage==5))
        && (!candidate.villageEntered || candidate.introductionDone)
        && (candidate.inWorkshop || candidate.introductionDone)
        && (candidate.inWorkshop || candidate.villageEntered)
        && (candidate.introductionDone || (!candidate.lamps[0] && !candidate.lamps[1] && !candidate.clue));
    okay=okay && (!candidate.completed || (candidate.accepted && Ready(candidate)));
    if(okay)
    {
        state=candidate; camera=state.player+Vec3(0,0.6f,0); ClearInput();
        walkedDistance=0; clientArrivalTime=state.tutorialStage>=4 ? 5.0f : 0;
    }
    if(announce) { toast=okay ? L"저장한 위치와 월드 상태를 복원했습니다." : L"유효한 저장 파일이 없습니다. 현재 상태를 유지합니다."; toastTime=5; }
    return okay;
}

void Game::Draw(Renderer& r)
{
    bool lit[3]={state.lamps[0],state.lamps[1],true};
    if(state.inWorkshop)
    {
        bool workshopLit[3]={true,true,true};
        Color colors[3]={Color(1.6f,0.85f,0.32f),Color(1.3f,0.82f,0.36f),Color(0.64f,0.82f,1.2f)};
        r.BeginWorld(Vec3(0,0.85f,0.1f),zoom*0.78f,WorkshopLights,workshopLit,colors,true); DrawWorkshop(r);
    }
    else { r.BeginWorld(camera,zoom,LampPositions,lit); DrawWorld(r); }
    r.EndWorld();
    r.BeginHud(); DrawHud(r); r.EndHud();
}
void Game::DrawWorkshop(Renderer& r)
{
    const Color stone(0.46f,0.44f,0.39f), wood(0.34f,0.25f,0.17f), darkWood(0.22f,0.16f,0.11f);
    const Color plaster(0.61f,0.55f,0.45f), iron(0.16f,0.18f,0.18f), brass(0.51f,0.37f,0.19f);
    auto box=[&](Vec3 p,Vec3 size,Color color,Surface surface)
    { r.SetSurface(surface); r.Box(p,size,color); };
    auto lamp=[&](Vec3 p)
    {
        r.SetSurface(Surface::Metal);
        r.Cylinder(p-Vec3(0,0.20f,0),p+Vec3(0,0.20f,0),0.12f,iron);
        r.Ellipsoid(p,Vec3(0.11f,0.17f,0.11f),Color(1.0f,0.65f,0.22f),0.95f);
        r.Torus(p+Vec3(0,0.23f,0),Vec3(0,0,1),0.09f,0.018f,brass);
    };
    auto stool=[&](Vec3 p)
    {
        r.SetSurface(Surface::Wood);
        r.Cylinder(p+Vec3(0,0.58f,0),p+Vec3(0,0.72f,0),0.32f,wood);
        for(int i=0;i<3;++i)
        {
            float a=i*6.2831853f/3;
            Vec3 d(std::cos(a),0,std::sin(a));
            r.Cylinder(p+d*0.26f,p+d*0.20f+Vec3(0,0.62f,0),0.045f,darkWood);
        }
    };

    // Staggered stone flags, dark mortar and a worn woven runner.
    box(Vec3(0,-0.23f,0),Vec3(14.4f,0.46f,11.4f),Color(0.23f,0.22f,0.20f),Surface::Stone);
    for(int row=0;row<10;++row)
        for(int col=0;col<10;++col)
        {
            float x=-6.2f+col*1.36f+(row%2)*0.32f,z=-4.8f+row*1.07f;
            float shade=0.035f*std::sin(float(row*17+col*31));
            if(x>6.6f) continue;
            box(Vec3(x,0.012f,z),Vec3(1.29f,0.035f,1.0f),Color(0.43f+shade,0.41f+shade,0.36f+shade),Surface::Stone);
        }
    box(Vec3(-0.1f,0.043f,0.2f),Vec3(3.8f,0.018f,2.7f),Color(0.29f,0.25f,0.21f),Surface::Cloth);
    for(int side=-1;side<=1;side+=2)
    {
        box(Vec3(-0.1f+side*1.73f,0.056f,0.2f),Vec3(0.07f,0.015f,2.5f),Color(0.48f,0.40f,0.27f),Surface::Cloth);
        box(Vec3(-0.1f,0.056f,0.2f+side*1.18f),Vec3(3.5f,0.015f,0.07f),Color(0.48f,0.40f,0.27f),Surface::Cloth);
    }

    // Two rear walls; actual opening for the large window over the workbench.
    box(Vec3(-7,2.1f,0),Vec3(0.28f,4.2f,11),plaster,Surface::Plaster);
    box(Vec3(-3.6f,2.1f,-5.5f),Vec3(6.8f,4.2f,0.30f),plaster,Surface::Plaster);
    box(Vec3(6.35f,2.1f,-5.5f),Vec3(1.3f,4.2f,0.30f),plaster,Surface::Plaster);
    box(Vec3(2.7f,0.75f,-5.5f),Vec3(5.8f,1.5f,0.30f),stone,Surface::Stone);
    box(Vec3(2.7f,4.12f,-5.5f),Vec3(5.8f,0.36f,0.30f),plaster,Surface::Plaster);
    box(Vec3(0,0.28f,5.5f),Vec3(14,0.56f,0.26f),stone,Surface::Stone);
    box(Vec3(7,0.45f,-2.2f),Vec3(0.28f,0.9f,6.6f),stone,Surface::Stone);
    box(Vec3(7,0.45f,4.6f),Vec3(0.28f,0.9f,1.8f),stone,Surface::Stone);
    for(int row=0;row<5;++row)
        for(int col=0;col<5;++col)
        {
            float x=-6.4f+col*1.18f+(row%2)*0.28f;
            if(col==2 && row>1) continue; // Broken plaster exposing a few masonry courses.
            box(Vec3(x,0.34f+row*0.54f,-5.31f),Vec3(1.07f,0.47f,0.06f),stone,Surface::Stone);
        }
    for(float x: {-6.8f,-3.5f,-0.35f,5.75f,6.85f})
        box(Vec3(x,2.15f,-5.24f),Vec3(0.22f,4.3f,0.24f),darkWood,Surface::Wood);
    for(float z: {-5.25f,-1.5f,2.9f,5.2f})
        box(Vec3(-6.78f,2.15f,z),Vec3(0.24f,4.3f,0.22f),darkWood,Surface::Wood);
    box(Vec3(0,4.16f,-5.18f),Vec3(14,0.30f,0.32f),darkWood,Surface::Wood);
    box(Vec3(-6.70f,4.16f,0),Vec3(0.32f,0.30f,11),darkWood,Surface::Wood);
    r.SetSurface(Surface::Wood);
    r.Cylinder(Vec3(-3.5f,3.0f,-5.05f),Vec3(-2.2f,4.05f,-5.05f),0.09f,darkWood);

    // Cool village silhouette through the window, contained inside the timber frame.
    box(Vec3(2.7f,2.77f,-5.46f),Vec3(5.75f,2.40f,0.05f),Color(0.34f,0.43f,0.56f),Surface::Plain);
    for(int i=0;i<13;++i)
    {
        float x=0.03f+i*0.43f,h=0.33f+0.24f*(1+std::sin(float(i)*4.7f));
        Color distant(0.22f+0.012f*i,0.28f+0.009f*i,0.36f+0.007f*i);
        box(Vec3(x,1.65f+h/2,-5.39f),Vec3(0.42f,h,0.025f),distant,Surface::Plain);
        r.Roof(Vec3(x,1.65f+h,-5.39f),0.49f,0.03f,0.21f,distant);
    }
    box(Vec3(4.7f,2.55f,-5.38f),Vec3(0.25f,1.65f,0.04f),Color(0.24f,0.30f,0.39f),Surface::Plain);
    r.Roof(Vec3(4.7f,3.38f,-5.38f),0.45f,0.03f,0.53f,Color(0.23f,0.28f,0.36f));
    for(float x: {-0.18f,1.75f,3.67f,5.6f})
        box(Vec3(x,2.78f,-5.13f),Vec3(0.11f,2.50f,0.18f),darkWood,Surface::Wood);
    for(float y: {1.53f,2.55f,4.0f})
        box(Vec3(2.7f,y,-5.13f),Vec3(5.95f,0.12f,0.18f),darkWood,Surface::Wood);

    // Bed and bedside belongings behind a low partition on the left.
    box(WorkshopBed+Vec3(0,0.37f,0),Vec3(2.1f,0.70f,3.2f),darkWood,Surface::Wood);
    box(WorkshopBed+Vec3(0,0.84f,0),Vec3(1.94f,0.27f,3.0f),Color(0.65f,0.60f,0.48f),Surface::Cloth);
    box(WorkshopBed+Vec3(0,1.02f,0.43f),Vec3(1.92f,0.12f,2.0f),Color(0.29f,0.32f,0.33f),Surface::Cloth);
    r.SetSurface(Surface::Cloth);
    r.Ellipsoid(WorkshopBed+Vec3(0,1.05f,-1.02f),Vec3(0.78f,0.17f,0.38f),Color(0.75f,0.70f,0.58f));
    box(WorkshopBed+Vec3(0,1.03f,-1.63f),Vec3(2.20f,0.78f,0.16f),wood,Surface::Wood);
    box(WorkshopBed+Vec3(1.08f,0.66f,0),Vec3(0.10f,1.22f,3.3f),wood,Surface::Wood);
    box(Vec3(-6.25f,0.49f,1.4f),Vec3(0.65f,0.95f,0.72f),wood,Surface::Wood);
    lamp(Vec3(-6.25f,1.22f,1.4f));

    // Stove, kettle and a tall iron chimney, rather than a large magical reactor.
    box(WorkshopStove+Vec3(0,0.63f,0),Vec3(1.12f,1.16f,1.0f),iron,Surface::Metal);
    box(WorkshopStove+Vec3(0,0.65f,0.53f),Vec3(0.72f,0.65f,0.08f),Color(0.35f,0.21f,0.10f),Surface::Metal);
    r.SetSurface(Surface::Plain);
    r.Box(WorkshopStove+Vec3(0,0.65f,0.59f),Vec3(0.47f,0.40f,0.025f),Color(1,0.39f,0.08f),0.95f);
    r.SetSurface(Surface::Metal);
    for(int i=-1;i<=1;++i)
        r.Cylinder(WorkshopStove+Vec3(i*0.17f,0.43f,0.62f),WorkshopStove+Vec3(i*0.17f,0.89f,0.62f),0.025f,iron);
    r.Cylinder(WorkshopStove+Vec3(-0.22f,1.2f,-0.2f),WorkshopStove+Vec3(-0.22f,4.65f,-0.2f),0.17f,iron);
    r.Ellipsoid(WorkshopStove+Vec3(0.22f,1.40f,0.10f),Vec3(0.26f,0.22f,0.23f),Color(0.28f,0.25f,0.19f));
    r.Torus(WorkshopStove+Vec3(0.22f,1.64f,0.10f),Vec3(0,0,1),0.17f,0.025f,iron);
    for(int i=0;i<5;++i)
    {
        r.SetSurface(Surface::Wood);
        r.Cylinder(Vec3(-6.05f,0.17f+(i/3)*0.18f,-4.45f+(i%3)*0.18f),
            Vec3(-5.55f,0.17f+(i/3)*0.18f,-4.45f+(i%3)*0.18f),0.085f,wood);
    }

    // Cabinet of small drawers, books and salvaged mechanical parts along the back.
    box(WorkshopCabinet+Vec3(0,1.15f,0),Vec3(3.1f,2.3f,1.3f),wood,Surface::Wood);
    for(int row=0;row<5;++row)
        for(int col=0;col<3;++col)
        {
            Vec3 p=WorkshopCabinet+Vec3(-1.0f+col,0.28f+row*0.43f,0.69f);
            box(p,Vec3(0.91f,0.36f,0.06f),Color(0.37f,0.29f,0.20f),Surface::Wood);
            r.SetSurface(Surface::Metal);
            r.Cylinder(p+Vec3(-0.12f,0,0.05f),p+Vec3(0.12f,0,0.05f),0.025f,brass);
        }
    lamp(WorkshopCabinet+Vec3(0.2f,2.60f,0.2f));
    r.SetSurface(Surface::Metal);
    Cog(r,WorkshopCabinet+Vec3(0.95f,2.75f,0.05f),0.36f,0.4f,brass);
    for(int i=0;i<4;++i)
        box(WorkshopCabinet+Vec3(-0.7f,2.35f+i*0.08f,0),Vec3(0.72f,0.07f,0.48f),Color(0.43f,0.37f,0.26f),Surface::Cloth);

    // Continuous, well-used bench beneath the window: vise, hanging tools and tiny relay.
    box(WorkshopBench+Vec3(0,0.98f,0),Vec3(5.8f,0.22f,1.4f),wood,Surface::Wood);
    for(float x: {-2.45f,-0.85f,0.85f,2.45f})
        box(WorkshopBench+Vec3(x,0.48f,0),Vec3(0.20f,0.96f,1.15f),darkWood,Surface::Wood);
    for(int col=0;col<4;++col)
    {
        Vec3 p=WorkshopBench+Vec3(-2.15f+col*1.45f,0.44f,0);
        box(p,Vec3(1.24f,0.78f,1.18f),wood,Surface::Wood);
        box(p+Vec3(0,0.12f,0.62f),Vec3(1.1f,0.34f,0.06f),darkWood,Surface::Wood);
        r.SetSurface(Surface::Metal);
        r.Cylinder(p+Vec3(-0.13f,0.12f,0.68f),p+Vec3(0.13f,0.12f,0.68f),0.025f,brass);
    }
    box(WorkshopBench+Vec3(0.1f,1.105f,0.04f),Vec3(1.6f,0.025f,0.85f),Color(0.65f,0.61f,0.48f),Surface::Cloth);
    box(WorkshopBench+Vec3(-1.75f,1.30f,0.42f),Vec3(0.55f,0.46f,0.42f),iron,Surface::Metal);
    r.Cylinder(WorkshopBench+Vec3(-2.13f,1.29f,0.43f),WorkshopBench+Vec3(-1.35f,1.29f,0.43f),0.045f,iron);
    r.SetSurface(Surface::Wood);
    box(Vec3(0.0f,2.35f,-5.00f),Vec3(0.85f,1.5f,0.10f),darkWood,Surface::Wood);
    for(int i=0;i<5;++i)
    {
        float x=-0.30f+i*0.15f;
        r.SetSurface(Surface::Metal);
        r.Cylinder(Vec3(x,2.7f,-4.88f),Vec3(x,2.0f,-4.88f),0.026f,iron);
        r.Torus(Vec3(x,2.75f,-4.88f),Vec3(0,0,1),0.07f,0.021f,brass);
    }
    Vec3 relay=WorkshopBench+Vec3(0.85f,1.14f,0.04f);
    r.SetSurface(Surface::Metal);
    r.Cylinder(relay,relay+Vec3(0,0.09f,0),0.28f,iron);
    Cog(r,relay+Vec3(0,0.24f,0),0.20f,state.tutorialStage>=3 ? time*0.12f : 0,brass);
    r.Ellipsoid(relay+Vec3(0,0.23f,0),Vec3(0.07f,0.11f,0.07f),Color(0.32f,0.57f,0.53f),0.25f);
    for(int i=0;i<8;++i)
        r.Ellipsoid(WorkshopBench+Vec3(-0.65f+i*0.23f,1.13f,0.30f+0.10f*std::sin(float(i)*3)),
            Vec3(0.025f,0.025f,0.04f),iron);
    stool(WorkshopBench+Vec3(-1.0f,0,0.55f));
    lamp(WorkshopBench+Vec3(2.4f,1.42f,0.15f));
    box(Vec3(5.6f,0.65f,-1.9f),Vec3(1.1f,1.3f,1.6f),wood,Surface::Wood);

    // Storage loft and a short ladder, kept peripheral to the playable floor.
    float loftAlpha=state.player.x<-3.9f && state.player.z<1.2f ? 0.24f : 1;
    for(int i=0;i<7;++i)
        box(Vec3(-5.55f,3.25f,-4.5f+i*0.82f),Vec3(2.8f,0.16f,0.78f),WithAlpha(wood,loftAlpha),Surface::Wood);
    box(Vec3(-4.12f,3.18f,-2.1f),Vec3(0.18f,0.28f,6.0f),WithAlpha(darkWood,loftAlpha),Surface::Wood);
    for(int i=0;i<5;++i)
        box(Vec3(-5.7f,3.65f,-4.1f+i*0.94f),Vec3(0.9f,0.66f,0.74f),WithAlpha(wood,loftAlpha),Surface::Wood);
    r.SetSurface(Surface::Wood);
    for(float z: {-2.65f,-1.85f})
        r.Cylinder(Vec3(-6.35f,0,z),Vec3(-5.85f,3.25f,z),0.045f,wood);
    for(int i=0;i<10;++i)
    {
        float y=0.18f+i*0.31f,x=-6.35f+y/3.25f*0.5f;
        r.Cylinder(Vec3(x,y,-2.65f),Vec3(x,y,-1.85f),0.04f,wood);
    }

    // Foreground chest; clear route from bed past tools to the workbench and right-hand exit.
    box(WorkshopToolbox+Vec3(0,0.37f,0),Vec3(1.6f,0.70f,1.0f),darkWood,Surface::Wood);
    r.Ellipsoid(WorkshopToolbox+Vec3(0,0.72f,0),Vec3(0.80f,0.15f,0.49f),wood);
    for(int side=-1;side<=1;side+=2)
        box(WorkshopToolbox+Vec3(side*0.55f,0.42f,0),Vec3(0.10f,0.83f,1.02f),brass,Surface::Metal);
    box(WorkshopToolbox+Vec3(0,0.55f,0.53f),Vec3(0.14f,0.23f,0.05f),brass,Surface::Metal);
    box(WorkshopExit+Vec3(0,0.035f,0),Vec3(1.0f,0.05f,1.8f),Color(0.43f,0.45f,0.46f),Surface::Stone);
    for(float z: {1.25f,3.55f})
        box(Vec3(6.80f,1.38f,z),Vec3(0.24f,2.76f,0.24f),WithAlpha(darkWood,0.55f),Surface::Wood);
    box(Vec3(6.80f,2.85f,2.4f),Vec3(0.28f,0.22f,2.65f),WithAlpha(darkWood,0.55f),Surface::Wood);
    box(Vec3(6.1f,1.2f,3.55f),Vec3(1.30f,2.40f,0.12f),WithAlpha(wood,0.45f),Surface::Wood);
    lamp(Vec3(6.55f,2.0f,0.9f));

    r.SetSurface(Surface::Plain);
    Person(r,WorkshopKeeper,Color(0.49f,0.36f,0.25f),0,false,Normalize(state.player-WorkshopKeeper));
    if(!state.villageEntered && state.tutorialStage>=3 && (state.tutorialStage>=4 || clientArrivalTime>=1))
    {
        Vec3 client=ClientPosition();
        Person(r,client,villagers[0].coat,state.tutorialStage==3 ? time*4 : 0,false,
            state.tutorialStage==3 ? Normalize(WorkshopClient-WorkshopExit) : Normalize(state.player-client));
    }
    r.Ring(state.player+Vec3(0,0.08f,0),0.59f,0.035f,Color(0.45f,0.62f,0.57f),0.15f);
    Person(r,state.player,Color(0.24f,0.42f,0.41f),walkCycle,true,facing);
    int nearestId=NearestInteraction();
    if(nearestId>=0)
    {
        Vec3 p=InteractionPosition(nearestId); p.y=0.10f;
        r.Ring(p,0.62f,0.035f,Gold,0.15f);
    }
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
    Resonator(r,Vec3(0,0.76f,0),0.58f,time);
    r.Cylinder(Vec3(0,0.075f,0),Vec3(0,0.075f,2.8f),0.045f,Color(0.55f,0.37f,0.18f));
    r.Torus(Vec3(0,1.4f,0.94f),Vec3(0,0,1),0.35f,0.05f,Color(0.59f,0.42f,0.23f));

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
        Color timber=WithAlpha(Color(0.26f,0.18f,0.12f),alpha);
        Color brass=WithAlpha(Color(0.56f,0.39f,0.19f),alpha);
        Color masonry=WithAlpha(Color(0.42f,0.43f,0.37f),alpha);
        float front=h.size.z/2+0.10f;
        // Half-timber frame and diagonal braces on plaster/stone walls.
        for(int side=-1;side<=1;side+=2)
        {
            r.Box(h.center+Vec3(side*(h.size.x/2-0.12f),h.size.y/2,front),Vec3(0.18f,h.size.y,0.18f),timber);
            r.Cylinder(h.center+Vec3(side*0.7f,h.size.y-0.25f,front),h.center+Vec3(side*(h.size.x/2-0.2f),1.1f,front),0.07f,timber);
            r.Box(h.center+Vec3(h.size.x/2+0.04f,h.size.y/2,side*(h.size.z/2-0.12f)),Vec3(0.18f,h.size.y,0.18f),timber);
            Vec3 window=h.center+Vec3(side*h.size.x*0.29f,2.16f,front-0.04f);
            r.Ellipsoid(window,Vec3(0.44f,0.29f,0.055f),WithAlpha(Color(0.91f,0.60f,0.26f),alpha),0.7f);
        }
        for(float level: {0.7f,h.size.y-0.12f})
        {
            r.Box(h.center+Vec3(0,level,front),Vec3(h.size.x,0.16f,0.18f),timber);
            r.Box(h.center+Vec3(h.size.x/2+0.05f,level,0),Vec3(0.16f,0.16f,h.size.z),timber);
        }
        for(int brick=0;brick<6;++brick)
        {
            float x=-h.size.x/2+(brick+0.5f)*h.size.x/6;
            r.Box(h.center+Vec3(x,0.35f,front),Vec3(h.size.x/6-0.05f,0.45f,0.15f),masonry);
        }
        // Slate courses and ridge caps keep roofs from reading as single blocks.
        for(int row=1;row<=4;++row)
            for(int side=-1;side<=1;side+=2)
            {
                float z=side*(h.size.z+0.9f)*0.5f*row/4;
                float y=h.size.y+1.65f*(1-row/4.0f)+0.035f;
                r.Cylinder(h.center+Vec3(-(h.size.x+0.9f)/2,y,z),h.center+Vec3((h.size.x+0.9f)/2,y,z),0.035f,timber);
            }
        r.Cylinder(h.center+Vec3(-h.size.x/2-0.45f,h.size.y+1.68f,0),h.center+Vec3(h.size.x/2+0.45f,h.size.y+1.68f,0),0.09f,timber);
        // Brass transmission lines connect a small wall-mounted rune regulator.
        Vec3 regulator=h.center+Vec3(-h.size.x*0.36f,1.0f,front+0.16f);
        r.Cylinder(h.center+Vec3(-h.size.x/2,0.85f,front),h.center+Vec3(h.size.x/2,0.85f,front),0.065f,brass);
        r.Torus(regulator,Vec3(0,0,1),0.23f,0.05f,brass);
        r.Ellipsoid(regulator,Vec3(0.13f,0.13f,0.07f),WithAlpha(Teal,alpha),0.65f);
        Cog(r,h.center+Vec3(0,h.size.y-0.50f,front+0.06f),0.29f,time*0.22f,brass);
        if(h.center.x>12 && h.center.z>0)
        {
            Vec3 tower=h.center+Vec3(1.3f,0,-0.3f);
            r.Cylinder(tower+Vec3(0,2.8f,0),tower+Vec3(0,6.0f,0),0.8f,masonry);
            r.Torus(tower+Vec3(0,5.6f,0),Vec3(0,1,0),0.87f,0.085f,brass);
            r.Cone(tower+Vec3(0,6.0f,0),1.15f,1.9f,roof,12);
            Cog(r,tower+Vec3(0,5.1f,0.83f),0.46f,time*0.17f,brass);
            r.Ellipsoid(tower+Vec3(0,7.95f,0),Vec3(0.12f,0.27f,0.12f),WithAlpha(Teal,alpha),0.7f);
        }
    }
    r.Ring(WorkshopDoor+Vec3(0,0.09f,0),0.72f,0.045f,Gold,0.5f);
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
        Color brass(0.56f,0.39f,0.20f), iron(0.21f,0.26f,0.25f);
        r.Cylinder(Vec3(p.x,0,p.z),p,0.09f,iron);
        r.Cylinder(Vec3(p.x,0,p.z),Vec3(p.x,0.18f,p.z),0.27f,brass);
        r.Ellipsoid(p,Vec3(0.22f,0.35f,0.22f),lit ? Color(1,0.65f,0.27f) : Color(0.21f,0.27f,0.29f),lit ? 1.0f : 0);
        r.Torus(p+Vec3(0,0.25f,0),Vec3(0,1,0),0.28f,0.045f,brass);
        r.Torus(p-Vec3(0,0.25f,0),Vec3(0,1,0),0.24f,0.045f,brass);
        for(int rib=0;rib<4;++rib)
        {
            float a=rib*1.5707963f; Vec3 d(std::cos(a)*0.25f,0,std::sin(a)*0.25f);
            r.Cylinder(p+d-Vec3(0,0.25f,0),p+d+Vec3(0,0.25f,0),0.025f,brass);
        }
        r.Cone(p+Vec3(0,0.29f,0),0.40f,0.25f,iron,12);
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
    for(size_t i=0;i<villagers.size();++i)
    {
        if(i==1) continue;
        const auto& v=villagers[i];
        Person(r,v.position,v.coat,v.walks ? time*3+v.phase : 0,false,Vec3(0,0,1));
    }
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
    std::wstring area=state.inWorkshop ? L"정비소 내부" : state.player.z<-10 ? L"숲 가장자리" : state.player.x<-9 ? L"정비 골목" : L"에른하임 광장";
    r.Text(53,86,area+L"  /  새벽 · 튜토리얼",18,Gold);

    if(state.inWorkshop)
    {
        // Keep the reference composition visible; one current instruction, full checklist in TAB.
        if(dialogue.empty() && !journal && !paused)
        {
            r.Panel(315,700,970,60,Ink);
            r.Text(336,714,state.completed ? L"일을 마쳤습니다. 정비소에서 쉬거나 오른쪽 문으로 다시 나갈 수 있습니다."
                : state.introductionDone ? L"오른쪽 문에서 E로 마을에 나가세요. 리아는 광장에서 기다립니다." : TutorialObjective(),20,Gold,925);
        }
    }
    else
    {
        r.Panel(1130,28,440,235,Ink);
        r.Text(1153,44,L"꺼진 불빛, 남은 울림",24,Gold);
        r.Text(1153,84,state.completed ? L"의뢰 완료 · 자유 탐험"
            : Ready(state) ? L"조사 완료 · 광장 서쪽 리아에게 보고" : L"자유로운 순서로 조사 후 리아에게 보고",17,Paper,390);
        auto check=[&](int y,bool done,const wchar_t* text)
        { r.Text(1153,float(y),(done ? L"[완료] " : L"[   ] ")+std::wstring(text),18,done ? Teal : Paper,390); };
        check(129,state.lamps[0],L"서쪽 순찰등 복구");
        check(163,state.lamps[1],L"동쪽 순찰등 복구");
        check(197,state.clue,L"북쪽 폐종대의 공명 조사");
        r.Panel(1370,292,200,180,Ink); r.Text(1382,300,L"주변 지도 · N ↗",15,Gold);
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
    }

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
        std::wstring next=dialoguePage+1<dialoguePages.size() ? L"E / ENTER 다음" : acceptQuestAfterDialogue ? L"E / ENTER 의뢰 받기" : L"E / ENTER 닫기";
        if(!dialoguePages.empty()) next=L"["+std::to_wstring(dialoguePage+1)+L"/"+std::to_wstring(dialoguePages.size())+L"]  "+next;
        r.Text(980,795,next,17,Teal,345);
    }
    if(journal)
    {
        r.Panel(0,0,1600,900,Color(0.02f,0.04f,0.05f,0.7f)); r.Panel(300,150,1000,590,Ink);
        r.Text(338,180,state.introductionDone ? L"발견 기록 · 꺼진 불빛, 남은 울림" : L"생활 기록 · 정비소에서 맞는 아침",30,Gold,920);
        r.Text(338,240,state.introductionDone ? L"숲 가장자리의 순찰등을 복구하고, 북쪽 폐종대의 공명을 조사한다.\n조사 순서와 이동 경로는 자유다. 마치면 광장의 리아에게 보고한다."
            : L"익숙한 정비소에서 하루를 시작한다. 이동과 공구 사용을 익히고\n작은 조절기를 손보는 동안 마을의 손님이 찾아온다.",22,Paper,920);
        if(state.introductionDone)
        {
            r.Text(338,340,std::wstring(state.lamps[0] ? L"[완료]" : L"[미발견]")+L" 서쪽 순찰등  ·  숲 서쪽 길",22,state.lamps[0] ? Teal : Paper,920);
            r.Text(338,388,std::wstring(state.lamps[1] ? L"[완료]" : L"[미발견]")+L" 동쪽 순찰등  ·  숲 동쪽 길",22,state.lamps[1] ? Teal : Paper,920);
            r.Text(338,436,std::wstring(state.clue ? L"[완료]" : L"[미발견]")+L" 공명 흔적  ·  가장 북쪽의 폐종대",22,state.clue ? Teal : Paper,920);
        }
        else
        {
            r.Text(338,340,state.tutorialStage>=1 ? L"[완료] 이동 익히기" : L"[진행] WASD로 중앙 바닥 걸어 보기",22,Paper,920);
            r.Text(338,388,state.tutorialStage>=2 ? L"[완료] 공구 챙기기" : L"[미완료] 침대 앞 공구함에서 E",22,Paper,920);
            r.Text(338,436,state.tutorialStage>=3 ? L"[완료] 작업대 접점 조절" : L"[미완료] 창 아래 작업대에서 E",22,Paper,920);
        }
        std::wstring status=state.completed ? L"보고 완료. 기념 정비 표식을 받았다. 남은 마을을 자유롭게 탐험할 수 있다."
            : state.accepted ? (Ready(state) ? L"조사를 마쳤다. 광장 서쪽의 리아에게 보고하자." : L"정비소에서 의뢰를 받았다. 남은 장소를 원하는 순서로 살펴보자.")
            : TutorialObjective();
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
