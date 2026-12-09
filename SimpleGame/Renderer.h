#pragma once
#include "Dependencies/glew.h"
#include "Math3D.h"
#include "ModelCache.h"
#include <string>
#include <vector>
#include <cstdint>
#include <map>
#include <chrono>
#include <functional>
#include "SceneGraph.h"

class Renderer;

class ActorScope
{
public:
    ActorScope(Renderer& renderer, const std::string& name, Vec3 position = {}, bool group = false);
    ~ActorScope();
    ActorScope(const ActorScope&) = delete;
    ActorScope& operator=(const ActorScope&) = delete;

private:
    Renderer& renderer;
    bool opened;
};

// Geometry and UI only: quest/state/persistence belong to Game.
enum class Surface
{
    Plain,
    Stone,
    Wood,
    Plaster,
    Cloth,
    Metal,
    Grass,
    Dirt,
    Water,
    Foliage,
    Slate,
    Cobble,
    GrassBlade,
    Bark,
    FallingLeaf,
    FountainWater,
    Brick,
    Steam,
    DarkEcho
};

class Renderer
{
public:
    Renderer(int width, int height);
    ~Renderer();

    bool IsInitialized() const
    {
        return initialized;
    }

    void Resize(int width, int height);
    void BeginWorld(const Vec3& target,
        float halfHeight,
        const Vec3* lamps,
        const bool* lit,
        const Color* lightColors = nullptr,
        bool interior = false);

    void SetSurface(Surface surface)
    {
        currentSurface = static_cast<float>(surface);
    }

    void SetTime(float seconds)
    {
        frameTime = seconds;
    }

    void SetTownBoundary(float extent)
    {
        townBoundary = extent;
    }

    bool Visible(const Vec3& center, float radius = 2) const;
    std::wstring Diagnostics() const;

    void SetUpdateTime(double milliseconds)
    {
        updateMs = milliseconds;
    }

    void Box(const Vec3& center, const Vec3& size, Color color, float glow = 0);
    void Roof(const Vec3& center, float width, float depth, float height, Color color);
    void Cone(const Vec3& base,
        float radius,
        float height,
        Color color,
        int sides = 7,
        float glow = 0);
    void Ellipsoid(const Vec3& center, const Vec3& radii, Color color, float glow = 0);
    void Cylinder(const Vec3& start, const Vec3& end, float radius, Color color, float glow = 0);
    void Torus(const Vec3& center,
        const Vec3& normal,
        float radius,
        float tubeRadius,
        Color color,
        float glow = 0);
    void Disc(const Vec3& center, float radius, Color color, float glow = 0);
    void Ring(const Vec3& center, float radius, float thickness, Color color, float glow = 0);

    void Patch(Vec3 a, Vec3 b, Vec3 c, Vec3 d, Color color, float glow = 0)
    {
        ActorScope object(*this, "", a);
        Quad(a, b, c, d, color, glow);
    }

    void Face(Vec3 a, Vec3 b, Vec3 c, Color color)
    {
        ActorScope object(*this, "", a);
        Triangle(a, b, c, color);
    }

    void Crown(Vec3 center, Vec3 radii, Color color, bool conifer = false);
    void GrassTuft(Vec3 base, float height, Color color, float angle);
    void SubmitIndexedMesh(const std::vector<ModelVertex>& mesh,
        const std::vector<std::uint16_t>& indices);
    bool BeginModel(const std::string& key,
        Vec3 position,
        float scale = 1,
        float alpha = 1,
        float yaw = 0);
    void EndModel();
    void BeginPreparation(const std::function<void()>& refresh);
    void EndPreparation();
    void BeginScene(SceneGraph& graph, ActorId root);
    void EndScene();
    bool BeginActor(const std::string& name, Vec3 position = {}, bool group = false);
    void EndActor();

    bool IsPreparing() const
    {
        return preparingAssets;
    }

    void EndWorld();
    void BeginHud();
    Vec3 HudPoint(float x, float y) const;
    Vec3 ProjectToHud(const Vec3& point) const;
    void HudDisc(float x, float y, float radius, Color color);
    void Panel(float x, float y, float width, float height, Color color);
    void Text(float x,
        float y,
        const std::wstring& text,
        int fontSize,
        Color color,
        int wrapWidth = 1000);
    void EndHud();

private:
    using Vertex = ModelVertex;

    struct UiVertex
    {
        float x, y, u, v;
    };

    struct UiCommand
    {
        GLuint texture;
        Color color;
        size_t first, count;
    };

    std::vector<UiVertex> uiVertices;
    std::vector<UiCommand> uiCommands;

    struct TextTexture
    {
        GLuint texture = 0;
        int width = 0, height = 0;
        size_t lastUsed = 0;
    };

    void Triangle(Vec3 a, Vec3 b, Vec3 c, Color color, float glow = 0);
    void Quad(Vec3 a, Vec3 b, Vec3 c, Vec3 d, Color color, float glow = 0);
    void AppendUi(const UiVertex* mesh, size_t count, GLuint texture, Color color);
    void UiQuad(float x, float y, float w, float h, GLuint texture, Color color);
    GLuint Program(const char* vertexFile, const char* fragmentFile);
    TextTexture Rasterize(const std::wstring& text, int fontSize, int wrapWidth);
    bool CreateTargets();
    void DeleteTargets();
    bool CreateShadowTarget();
    void Composite();
    bool initialized = false;
    int width = 1, height = 1;
    GLuint worldProgram = 0, uiProgram = 0, worldVao = 0, worldVbo = 0, uiVao = 0, uiVbo = 0;
    GLint viewLocation = -1, lightLocation = -1, lightColorLocation = -1, targetLocation = -1;
    GLint interiorLocation = -1;
    float currentSurface = 0;
    float frameTime = 0, townBoundary = 148;
    Vec3 viewTarget;
    float viewHalfHeight = 12, viewAspect = 1;
    std::chrono::steady_clock::time_point frameStart;
    double geometryMs = 0, submitMs = 0, gpuMs = 0, updateMs = 0;
    GLuint timerQuery = 0;
    bool timerPending = false, timerActive = false;
    size_t vertexCount = 0;
    mutable std::chrono::steady_clock::time_point diagnosticsTime;
    mutable std::wstring diagnosticsText;
    Mat4 viewProjection, lightViewProjection;
    GLuint shadowProgram = 0, postProgram = 0, blurProgram = 0, fullscreenVao = 0;
    GLuint shadowFbo = 0, shadowDepth = 0;
    GLuint sceneFbo = 0, sceneColor = 0, sceneDepth = 0;
    GLuint bloomFbo[2] = {}, bloomColor[2] = {};
    bool targetsReady = false;
    static const int ShadowSize = 1024;
    GLint uiColorLocation = -1, uiTexturedLocation = -1;
    std::vector<Vertex> vertices;
    ModelCache modelCache;
    bool recordingModel = false;
    bool preparingAssets = false;
    std::function<void()> preparationRefresh;
    size_t modelStart = 0;
    std::string modelKey;
    Vec3 modelPosition;
    float modelScale = 1, modelAlpha = 1, modelYaw = 0;
    std::map<std::wstring, TextTexture> textCache;
    size_t textUseCounter = 0;

    struct ActorCapture
    {
        ActorId id;
        size_t start, serial = 0;
        bool group;
    };

    SceneGraph* scene = nullptr;
    std::vector<ActorCapture> actorStack;
    bool modelOwnsActor = false;
    bool hudPass = false;
};
