#pragma once
#include "Dependencies/glew.h"
#include "Math3D.h"
#include <string>
#include <vector>
#include <map>

// Geometry and UI only: quest/state/persistence belong to Game.
enum class Surface { Plain, Stone, Wood, Plaster, Cloth, Metal };
class Renderer
{
public:
    Renderer(int width, int height);
    ~Renderer();
    bool IsInitialized() const { return initialized; }
    void Resize(int width, int height);
    void BeginWorld(const Vec3& target, float halfHeight, const Vec3* lamps, const bool* lit, const Color* lightColors = nullptr, bool interior = false);
    void SetSurface(Surface surface) { currentSurface = static_cast<float>(surface); }
    void Box(const Vec3& center, const Vec3& size, Color color, float glow = 0);
    void Roof(const Vec3& center, float width, float depth, float height, Color color);
    void Cone(const Vec3& base, float radius, float height, Color color, int sides = 7, float glow = 0);
    void Ellipsoid(const Vec3& center, const Vec3& radii, Color color, float glow = 0);
    void Cylinder(const Vec3& start, const Vec3& end, float radius, Color color, float glow = 0);
    void Torus(const Vec3& center, const Vec3& normal, float radius, float tubeRadius, Color color, float glow = 0);
    void Disc(const Vec3& center, float radius, Color color, float glow = 0);
    void Ring(const Vec3& center, float radius, float thickness, Color color, float glow = 0);
    void EndWorld();
    void BeginHud();
    void Panel(float x, float y, float width, float height, Color color);
    void Text(float x, float y, const std::wstring& text, int fontSize, Color color, int wrapWidth = 1000);
    void EndHud();
private:
    struct Vertex { Vec3 position, normal; Color color; float glow, surface; };
    struct UiVertex { float x, y, u, v; };
    struct TextTexture { GLuint texture = 0; int width = 0, height = 0; };
    void Triangle(Vec3 a, Vec3 b, Vec3 c, Color color, float glow = 0);
    void Quad(Vec3 a, Vec3 b, Vec3 c, Vec3 d, Color color, float glow = 0);
    void UiQuad(float x, float y, float w, float h, GLuint texture, Color color);
    GLuint Program(const char* vertexFile, const char* fragmentFile);
    TextTexture Rasterize(const std::wstring& text, int fontSize, int wrapWidth);
    bool initialized = false;
    int width = 1, height = 1;
    GLuint worldProgram = 0, uiProgram = 0, worldVao = 0, worldVbo = 0, uiVao = 0, uiVbo = 0;
    GLint viewLocation = -1, lightLocation = -1, lightColorLocation = -1, targetLocation = -1;
    GLint interiorLocation = -1;
    float currentSurface = 0;
    GLint uiColorLocation = -1, uiTexturedLocation = -1;
    std::vector<Vertex> vertices;
    std::map<std::wstring, TextTexture> textCache;
};
